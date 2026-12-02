# ADR-0015: エクステント配置解決の単一レイヤー化と fast-io オプション体系

- **ステータス**: Accepted
- **日付**: 2026-12-01
- **関連文書**: [ADR-0012](0012-lockless-direct-extent-io-ro-overlay-default.md)（本 ADR は **Amends**）, [`--direct-io` / `--rw-fast-io` 実装統合検討](../reports/direct-io-rw-fast-io-integration-study.md), [詳細設計書 §6.1](../design/detailed-design.md#61-srcextentextent_maph--c), [利用ガイド §3.2](../guides/usage.md)

> [!NOTE]
> **v0.13.0 での CLI フラグ整理について**: 本 ADR の案 E で採用した `--ro` / `--rw` / `--overlay` / `--ro-fast-io` / `--no-ro-fast-io` / `--rw-fast-io` は、`v0.13.0` において組み合わせ誤解を完全排除するため **排他 6 択（`--ro-fast` [既定] / `--ro-std` / `--rw-std` / `--rw-fast` / `--overlay-fast` / `--overlay-std`）** へ置き換えられ、旧フラグはすべて削除されました（指定時は `-EINVAL` で移行案内を返して拒否）。エクステント配置解決の単一レイヤー化および RO Lower 限定の物理セクタバイパス境界はそのまま維持されています。

## 1. 背景と課題 (Context)

RO / `--overlay` 既定の Direct Extent I/O（[ADR-0012](0012-lockless-direct-extent-io-ro-overlay-default.md)）と、`v0.10.1` で分離した実験的オプトイン `--rw --rw-fast-io` は、**同一の「連続 run 一括読み＋hole / UNINIT ゼロ埋め」最適化を 2 系統で別実装**していた。

- RO 既定: `ext4_extent_resolve()`（`ext4_extent_map_t.runs[]` の O(log N) 二分探索）＋ `win32_io_pread_direct()`（ブロックキャッシュ非経由）
- `--rw-fast-io`: 読みごとに `ext2fs_extent_open2()` + `ext2fs_extent_goto()` で extent tree を再走査（O(tree)）＋ `io_channel_read_blk64()`（部分ブロックは LRU 経由）

さらに `is_extent_end_err()` / `find_next_leaf_after()` / 機能ガード / 部分ブロック RMW ヘルパーが [op_read.c](../../src/vfs/op_read.c)・[op_write.c](../../src/vfs/op_write.c)・[extent_map.c](../../src/extent/extent_map.c) に重複実装されていた。実測では RO 既定 `30,573.7 MB/s` と `--rw --rw-fast-io` `29,597.4 MB/s`（VFS 8T Seq 64KB）の差は **3.3%** であり、両者が本質的に同一最適化の 2 実装であることが数値でも確認された（[性能評価レポート §2.2](../reports/performance-evaluation.md)）。

オプション体系側も非対称だった。既定 ON の RO 経路は `--direct-io`（明示 ON）／`--no-direct-io`（無効化）という語で表現され、RW のバッチ経路 `--rw-fast-io` と語・意味が対称でないため、docs・GUI・JSON の説明が「fast-io = バッチ連続エクステント I/O の ON/OFF」で統一できなかった。

## 2. 検討した選択肢 (Alternatives Considered)

### 案 A: 現状維持（コード整理のみ）
- **メリット**: 変更範囲が小さく、ADR-0012 / roadmap §6.3 の方針（既定 `--rw` ステートレス維持、`--rw-fast-io` は実験的オプトイン）と完全整合。リスクほぼゼロ。
- **デメリット**: バッチ読み 2 系統と extent tree 再走査（O(tree)）が残る。オプション体系の非対称も残る。
- **評価**: 前提作業としては必須だが、統合の目的は達成しない。

### 案 B: 共有 extent 解決レイヤーへの集約（採用）
`ext4_extent_map_t`（`runs[]`）を両経路共通の単一の配置解決表現とし、`--rw-fast-io` の読み取りを `extent_map` 経由へ切り替え、I/O 実行のみモード別に分離する。

- 重複ヘルパーは新 [src/extent/extent_walk.{h,c}](../../src/extent/extent_walk.c) へ集約。
- I/O 実行は `ext4_extent_pread_impl()` の `use_block_cache` 引数で分離し、RO / Overlay 既定は `win32_io_pread_direct()`（キャッシュ非経由）、`--rw-fast-io` は `io_channel_read_blk64()`（ブロックキャッシュ整合維持）を同一の run ループから呼ぶ。
- **メリット**: 2 実装が 1 実装になり RW も O(log N) 解決。RO 既定の優位を維持しつつ RW の解決コストを削減。`inspect`（VFS / CLI）も同一表現を共用済みのため「診断表示 = 実 I/O 使用マップ」が保証される。
- **デメリット**: RW 読みは extent tree 抽出が 1 回の全走査になる（`runs[]` は動的拡張で上限なし）。断片化ファイルでのメモリと初回コストの評価が必要。

### 案 C: RW への跨書き込み extent マップキャッシュ（**不採用**）
`--rw-fast-io` でも `extent_cache` / `handle->cached_extents` を有効化し、未使用だった `ext4_extent_cache_invalidate()` を write / truncate / rename / unlink 経路へ配線する案。以下のコスト便益分析により採用しない。

| 論点 | 根拠 | 帰結 |
| :--- | :--- | :--- |
| 書き込み経路は extent マップを読まない | [op_write.c](../../src/vfs/op_write.c) の `ext4_vfs_write_extents()` は `ext2fs_new_range()` / `ext2fs_block_alloc_stats_range()` という**割当 API**で構成。`ext4_extent_map_t` は論理→物理の**検索**専用 | 書き込み速度への寄与はゼロ、利得は読みのみ |
| 利得の上限 | RO 既定（キャッシュあり）vs `--rw-fast-io`（キャッシュなし）の差 3.3% に `win32_io_pread_direct()` の寄与も含まれる | extent マップキャッシュ由来の純利益は 3.3% 以下 |
| invalidate は「更新」ではなく「削除」 | [extent_map.c](../../src/extent/extent_map.c) の `ext4_extent_cache_invalidate()` はノードを unlink → `free()` | 「書き込み → map 消滅 → 次読みで extent tree 全再抽出」が交互読み書きで反復し、**断片化ファイルほど・書き込むファイルほど高い**逆選択になる |
| `win32_io` ブロックキャッシュは救済にならない | `win32_read_blk64()` は `count == 1` のときのみキャッシュ経由。`cache_invalidate_range()` は 32 blk 超で全 32 シャード排他ロック | fast-io の一括読み（最大 1024 blk）はそもそもキャッシュ非経由。欠落を埋める層が存在しない |
| リスクは無界 | invalidate 漏れは誤ブロック読み＝データ破損。対象は write / truncate / SetEndOfFile / rename / unlink / fallocate / UNINIT→INIT 変換。外部プロセス（`e2fsck` 等）による変更は無検出 | 上限 3.3% に対し代償が無界 |

### 案 C': RW は「読みシーケンス内限定」の短命 extent マップ（採用）
extent マップの有効期間を 1 回の読みシーケンス（同一 `ctx->rwlock` 共有区間）内に限定し、`extent_cache` への永続登録も `handle->cached_extents` への保存も行わない。

- **メリット**: invalidate 配線が原理的に不要（map が書き込みをまたいで生存しないため stale 参照が構造的に起こらない）。案 B と同一の抽出・解決・run 表現を共有。跨書き込みキャッシュの上限問題（メモリ・退避）も発生しない。
- **デメリット**: inode 単位・ハンドル単位の跨読みキャッシュ（RO 既定が得ている O(log N) 再利用）は RW では得られない。ただし実測差は連続読み 3.3%、ランダム 4 KB は RW fast の方が優位であり、層差（実デバイス Cold/Unbuf 1.07x）が支配的。

### 案 D: 単一 `--fast-io` フラグへの完全統合（不採用）
RO 既定 ON / RW 既定 OFF という**モード依存の既定値**を 1 フラグで表現できず、「fast-io」の意味がモードごとに変わる（RO = 物理セクタバイパスを含む、RW = バッチのみ）ため誤解を招く。ADR-0012 の安全境界（RW で物理バイパス禁止）を CLI 上で明示できなくなり、GUI の既存 2 チェックボックス（`EnableDirectIo` / `EnableRwFastIo`）と `DirectIoEditable` の表現も崩れる。

### 案 E: `--ro` / `--ro-fast-io` / `--no-ro-fast-io` / `--rw-fast-io` の 2 軸体系（採用）
「マウントモード（`--ro` / `--rw`）」と「fast-io の ON/OFF」を分離し、RO 側の後継名を対称形にする。

| フラグ | 既定 | 意味 | 互換 |
| :--- | :---: | :--- | :--- |
| `--ro` | 既定 | Read-Only マウントを明示（`--rw` と排他） | 新規（省略時は従来どおり RO 既定） |
| `--rw` | — | Read-Write マウント（既定は完全ステートレス上流経路） | 変更なし |
| `--ro-fast-io` | **既定 ON**（RO / Overlay） | RO Lower のバッチ連続エクステント I/O（物理セクタ一括読み込みを含む）を明示 ON | `--direct-io` の後継 |
| `--no-ro-fast-io` | — | 上記を無効化し上流 `ext2fs_file_read` 準拠へ | `--no-direct-io` の後継 |
| `--rw-fast-io` | 既定 OFF（experimental） | RW のバッチ連続エクステント読込／書込（**物理セクタバイパスは含まない**） | 変更なし |

- 検証規則: `--ro` + `--rw`、`--ro-fast-io` + `--no-ro-fast-io`、RO 限定の fast-io フラグと `--rw` の併用、`--rw-fast-io` の `--rw` 以外での指定はすべて `-EINVAL`。
- 破壊性: `--direct-io` / `--no-direct-io` は当初非推奨エイリアスと位置付けた後、`v0.12.0` の正式リリース前に削除し、指定時は `-EINVAL` と新フラグ（`--ro-fast-io` / `--no-ro-fast-io`）への移行エラーメッセージを返す形とした（GUI は既に `--no-ro-fast-io` へ切替済み、GUI 設定ファイル上の `GuiSettings.EnableDirectIo` キーのみ後方互換を維持）。

## 3. 決定 (Decision)

1. **案 B（共有 extent 解決レイヤー）を採用する**。配置解決は `ext4_extent_extract()` → `ext4_extent_map_t.runs[]` → `ext4_extent_resolve()` の単一経路とし、extent tree 走査・機能ガード・部分ブロック RMW は [src/extent/extent_walk.{h,c}](../../src/extent/extent_walk.c) と [src/extent/extent_map.{h,c}](../../src/extent/extent_map.c) に集約する。I/O 実行層のみ `use_block_cache` でモードを分離する（RO / Overlay 既定 = 物理セクタ直読、`--rw-fast-io` = `io_channel_read_blk64()`）。
2. **案 C は採用しない**。書き込みモードで跨書き込み extent マップキャッシュを導入せず、`ext4_extent_cache_get/put/invalidate` は RO / Overlay 専用としたまま維持する。`ext4_extent_cache_invalidate()` への配線も行わない。将来この方針を変える場合は、stale 検出専用テストと Nightly CI（roadmap Phase 5A）を前提条件として ADR で再決定する。
3. **案 C' を採用する**。`--rw-fast-io` の extent マップの寿命は 1 回の読みシーケンス内に限定し、`extent_cache` にもハンドルにも登録しない。
4. **案 E を採用する**。`--ro` / `--ro-fast-io` / `--no-ro-fast-io` を正規名とし、旧 `--direct-io` / `--no-direct-io` は `v0.12.0` で削除（誤って無視されないよう明示 `-EINVAL` で拒否）する。JSON 出力は互換のため既存 `direct_io` キーを維持し `ro_fast_io` を併記する。内部 C フィールド（`cfg.enable_direct_io` / `cfg.disable_direct_io` / `ctx->enable_direct_io`）の改名は段階的とし、本 Phase では行わない。
5. **ADR 番号の割り当てを確定する**。本 ADR を `ADR-0015`（fast-io 統合）とし、[roadmap §8.2](../roadmap.md#82-phase-5b--posix-互換境界の明確化) が予定していた POSIX 互換境界の ADR は `ADR-0016` 以降へ繰り下げる。

## 4. 結果と影響 (Consequences)

- **良い影響**:
  - 重複ヘルパー 3 系統が削除され、extent 関連のバグ修正・挙動統一が 1 箇所で済む。
  - `--rw-fast-io` の配置解決が O(tree) 反復から O(log N) へ改善。再計測では `RW 8T Read Seq 64KB` が `21,148.0` → **`25,578.8 MB/s`**、`RW 1T Read Seq 1MB` が `7,657.2` → **`7,123.6 MB/s`**（同一マシンの計測変動域内）、RO 既定 `8T Seq 64KB` は `9,356.7` → **`24,680.4 MB/s`**、断片化 `/frag.bin`（`runs=65`）は `929.9` → `906.2 MB/s` で回帰なし（[性能評価レポート §2.2](../reports/performance-evaluation.md)）。
  - CLI / GUI / docs / JSON の「fast-io」語が対称になり、`--rw` で物理セクタバイパスが禁止であることがオプション名から読み取れる。
- **受け入れるトレードオフ / 今後の制約**:
  - `--rw-fast-io` の読みは、その後の改善として範囲限定・スタックバッファ優先抽出（`ext4_extent_extract_range()` / `inline_runs[8]`）を導入し、木探索コストを `O(木の深さ + 範囲内 run)` に抑えつつ通常読取（8 run 以下）のヒープ確保をゼロ化している（8 run 超の場合のみヒープへ昇格して読取終了時に即解放）。
  - RW では跨読み extent キャッシュを得られない。`--rw-fast-io` の既定昇格は roadmap Phase 5A の Nightly 検証基準を満たすか否かで判断する。
  - 内部フィールド名（`enable_direct_io` 等）と JSON `direct_io` キーは当面残る。GUI は `direct_io` を読み続け、未知の JSON プロパティは無視されるため `ro_fast_io` の追加は互換性を壊さない。
  - `--direct-io` / `--no-direct-io` を指定する既存スクリプトは `--ro-fast-io` / `--no-ro-fast-io` への書換えが必要（GUI 設定ファイル内の `EnableDirectIo` プロパティは継続動作）。
- **安全境界への影響**: なし。物理セクタバイパス（`win32_io_pread_direct()`）は Lower Read-Only 限定のまま（ADR-0012）、既定 `--rw` は完全ステートレス上流経路のまま、Dirty journal / `EXT2_ERROR_FS` の RW 拒否（ADR-0008）も変更なし。ロック階層（`mut_cs` → `rwlock` → `fs_lock` → `win32_io` シャード）と葉ロック規則も維持。
- **関連する変更箇所**: [src/extent/extent_walk.h](../../src/extent/extent_walk.h), [src/extent/extent_walk.c](../../src/extent/extent_walk.c), [src/extent/extent_map.h](../../src/extent/extent_map.h), [src/extent/extent_map.c](../../src/extent/extent_map.c), [src/vfs/op_read.c](../../src/vfs/op_read.c), [src/vfs/op_write.c](../../src/vfs/op_write.c), [src/vfs/op_init.c](../../src/vfs/op_init.c), [src/cli/main.c](../../src/cli/main.c), [tests/test_cli_options.c](../../tests/test_cli_options.c), [gui/ZeroExt4.Gui/Services/ZeroExt4ArgBuilder.cs](../../gui/ZeroExt4.Gui/Services/ZeroExt4ArgBuilder.cs)
