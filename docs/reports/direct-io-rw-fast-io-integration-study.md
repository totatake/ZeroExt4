# `--direct-io` と `--rw-fast-io` 実装統合検討レポート

`--direct-io` / `--rw-fast-io` の実装統合に関する調査・検討結果をまとめたものである。

1. `--direct-io` / `--rw-fast-io` の実装状況とコアロジックの所在
2. 共有すべきコードが共用されているかの判定（共有済み・重複・未共有）
3. 最終的なオプション体系案および統合案

を整理し、推奨案を提示するものである。**本レポートは調査・検討のみであり、コード変更は行っていない。**

対象コードベース: `v0.11.2`（`main` ブランチ、2026-11-29 時点）

---

## 1. 結論（要約）

| 論点 | 判定 |
| :--- | :--- |
| 低層 I/O（Win32 実读写）は共用されているか | **共用済み（問題なし）**。両経路とも最終的に `win32_aligned_read()` / `win32_aligned_write()` に収束し、パーティション範囲クランプも共通 |
| エクステント配置解決（extent tree 走査）は共用されているか | **共用されていない**。同一ロジックが **3 箇所**に重複実装されている |
| バッチ連続エクステント読み取りは共用されているか | **共用されていない**。`ext4_extent_pread()`（RO 既定）と `ext4_vfs_standard_read_extents()`（`--rw-fast-io`）が**独立実装**（最大の統合対象） |
| `extent_cache` / `ext4_extent_map_t` は RW で使われるか | **使われない**。RO Lower 限定。`ext4_extent_cache_invalidate()` は**定義済みだが一度も呼ばれていない**未使用 API |
| 推奨統合案 | **共有 extent 解決レイヤー（`extent_map`）へ両経路を集約**し、`--rw-fast-io` は「物理セクタバイパスなしの `extent_map` 経由バッチ I/O」として再定義。CLI は `--ro`/`--rw` × `--ro-fast-io`/`--rw-fast-io` の 2 軸へ整理（`--no-direct-io` は互換エイリアス化） |

---

## 2. 現状の実装マップ

### 2.1 CLI フラグ定義と検証

| 箇所 | 内容 |
| :--- | :--- |
| [src/cli/main.c:115-116](../../src/cli/main.c) | usage 表記 `[--no-direct-io \| --direct-io]`、`[--rw-fast-io]` |
| [src/cli/main.c:1148-1153](../../src/cli/main.c) | `--rw` / `--rw-fast-io` / `--direct-io` / `--no-direct-io` のフラグ収集 |
| [src/cli/main.c:1198-1213](../../src/cli/main.c) | CLI 段階の排他検証（`--direct-io` + `--no-direct-io` 併用不可、`--direct-io` + `--rw` は `-EINVAL`、`--rw-fast-io` は `--rw` 必須） |
| [src/cli/main.c:1296-1298](../../src/cli/main.c) | `cfg.enable_direct_io` / `cfg.disable_direct_io` / `cfg.enable_rw_fast_io` へ伝播 |
| [src/cli/main.c:1357-1367](../../src/cli/main.c) | `--json` / バナーへ `direct_io` / `rw_fast_io` を出力 |
| [src/vfs/op_init.c:603-617](../../src/vfs/op_init.c) | VFS 段階の再検証（同上 3 規則を `ext4_vfs_mount()` でも `-EINVAL` で担保） |
| [src/vfs/op_init.c:713-714](../../src/vfs/op_init.c) | 既定値決定。`ctx->enable_direct_io = (lower_ro && !disable_direct_io)`、`ctx->enable_rw_fast_io = (!lower_ro && cfg->enable_rw_fast_io)` |
| [src/vfs/op_init.c:766-767](../../src/vfs/op_init.c) | `extent_cache` は **`enable_direct_io && lower_read_only` のときのみ**生成（4096 エントリ） |

> **観察 1**: `--direct-io`（明示 ON）は RO / Overlay 以外では常に拒否されるため、実質「RO 専用の既定機能」であり、`--direct-io` を明示指定する運用価値はほぼない（既定 ON と同一挙動）。対して `--no-direct-io` は実際に経路を切り替える唯一の手段である。フラグ体系が「既定 ON の機能を明示 ON するフラグ」と「無効化するフラグ」の非対称になっている。

### 2.2 4 モードとディスパッチ経路

[src/vfs/op_read.c:378-417](../../src/vfs/op_read.c) の `ext4_vfs_lower_read()` が 3 経路をディスパッチする。

| # | モード（CLI） | 内部条件 | 読み取り実装 | `fs_lock` | WinFsp `FileInfoTimeout` |
| :---: | :--- | :--- | :--- | :--- | :--- |
| 1 | **RO 既定**（Direct Extent I/O ON）/ `--overlay` 既定 | `enable_direct_io && lower_read_only && extent_cache` | `ext4_extent_extract()` → `ext4_extent_cache_put()` → `ext4_extent_pread()` | 解決時のみ共有取得、**I/O では非保持** | `INFINITE` |
| 2 | RO `--no-direct-io` | 上記不成立 | `ext4_vfs_e2fsprogs_read()`（上流 `ext2fs_file_open/read/close`） | 全 I/O で保持 | `INFINITE` |
| 3 | `--rw` 既定 | `enable_rw_fast_io == 0` | モード 2 と同一（完全ステートレス） | 全 I/O で保持 | `1000 ms` |
| 4 | `--rw --rw-fast-io` | `enable_rw_fast_io && !lower_read_only` | `ext4_vfs_standard_read_extents()`（バッチ run 収集 → `fs_lock` 解放 → 並列 I/O） | run 収集時のみ、**I/O では非保持** | `1000 ms` |

[src/vfs/op_read.c:427-473](../../src/vfs/op_read.c) の `ext4_vfs_read_handle()`（WinFsp `FspRead` → [src/driver/winfsp_driver.c](../../src/driver/winfsp_driver.c) の `FspRead_impl`）は、モード 1 において **ハンドル単位 `handle->cached_extents`**（`InterlockedCompareExchangePointer` / `ReadPointerAcquire` によるロックフリーストア）へキャッシュし、`extent_cache` 参照すら省略する。条件は `!ctx->overlay && enable_direct_io && lower_read_only && extent_cache && !handle->is_dir` であり、**RW ではハンドルキャッシュが構造的に利用不能**である。

### 2.3 `--direct-io` のコアロジック

| 層 | 実装 | 位置 |
| :--- | :--- | :--- |
| 配置解決（マッピング抽出） | `ext4_extent_extract()` / `extract_from_extent_tree()` / `extract_from_indirect()` / inline データ取り込み | [src/extent/extent_map.c:80-249](../../src/extent/extent_map.c) |
| 論理→物理解決 | `ext4_extent_resolve()`（`runs[]` に対する **O(log N) 二分探索**、sparse hole / UNINIT を `is_sparse` として区別） | [src/extent/extent_map.c:265-319](../../src/extent/extent_map.c) |
| ロックレス一括読み | `ext4_extent_pread()` → `win32_io_pread_direct()`（**ブロックキャッシュを一切経由しない**） | [src/extent/extent_map.c:321-390](../../src/extent/extent_map.c) |
| inode 単位キャッシュ | 16 シャード CLOCK/LRU（`ext_shard_idx` / `ext_shard_bkt`、シャード内ロックは葉ロック） | [src/extent/extent_map.c:391-640](../../src/extent/extent_map.c) |
| 実 I/O | `win32_io_pread_direct()` → `win32_aligned_read()`（`FILE_FLAG_NO_BUFFERING` 時は 512/4096 バイト整列、非整列はバウンスバッファ RMW） | [src/io/win32_io.c:1016-1035](../../src/io/win32_io.c), [src/io/win32_io.c:561-619](../../src/io/win32_io.c) |
| VFS ディスパッチ / ハンドルキャッシュ | `ext4_vfs_lower_read()` / `ext4_vfs_read_handle()` | [src/vfs/op_read.c:378-473](../../src/vfs/op_read.c) |

`ext4_extent_pread()` は**いかなるロックも保持しない**（ADR-0012 の葉ロック規則に適合）。

### 2.4 `--rw-fast-io` のコアロジック

**読み取り**（[src/vfs/op_read.c:116-376](../../src/vfs/op_read.c) `ext4_vfs_standard_read_extents()`）:

- 定数: `STD_READ_BATCH_RUNS = 64`、`STD_READ_MAX_RUN_SIZE = 4 MiB`、`STD_READ_MAX_IO_BLKS = 1024`（[op_read.c:10-12](../../src/vfs/op_read.c)）
- `rwlock` 共有 + `fs_lock` 下で `ext2fs_extent_open2()` / `ext2fs_extent_goto()` / `EXT2_EXTENT_NEXT_LEAF` により **最大 64 run** を `std_read_run_t`（`pblk` / `dst_off` / `blk_off` / `byte_len` / `is_hole`）へ収集
- `ext2fs_extent_free()` → **`LeaveCriticalSection(&ctx->fs_lock)`**（[op_read.c:303-306](../../src/vfs/op_read.c)）
- `fs_lock` 非保持のまま `rwlock` 共有下で `io_channel_read_blk64()` を実行（部分ブロックは 4 KiB スタックバッファ経由、連続部分は最大 1024 blk = 4 MiB の一括読み、hole は `memset`）
- 先頭/末尾の部分ブロックは `win32_read_blk64()` の `count == 1` 条件で **32 シャード LRU ブロックキャッシュを経由**（[src/io/win32_io.c:851-878](../../src/io/win32_io.c)）

**書き込み**（[src/vfs/op_write.c:105-336](../../src/vfs/op_write.c) `ext4_vfs_write_extents()` + `write_data_blocks()` [op_write.c:53-103](../../src/vfs/op_write.c)）:

- 定数: `WRITE_MAX_IO_BLKS = 1024`（[op_write.c:9](../../src/vfs/op_write.c)）
- `ext2fs_extent_goto()` → 既存 extent 内は `write_data_blocks()` で一括書き、`EXT2_ET_EXTENT_NOT_FOUND` 時は左 extent 拡張（`EXT2_NEWRANGE_FIXED_GOAL` による連続割当）または `ext2fs_new_range()` で新規割当、`ext2fs_block_alloc_stats_range()` + extent tree 更新
- UNINIT extent に当たった場合、左 extent が UNINIT の場合は **`out_need_fallback = 1` として上流 `ext2fs_file_open2/write` へ部分フォールバック**（[op_write.c:379-397](../../src/vfs/op_write.c)）
- **データ先行書込 → メタデータ更新**の順序（v0.10.2 のロールバック設計）
- 呼び出し側 `ext4_vfs_write_stat()` は **`rwlock` 排他**で全体を直列化（[op_write.c:367](../../src/vfs/op_write.c)）

**機能ガード**（読み: [op_read.c:149-155](../../src/vfs/op_read.c) / 書き: [op_write.c:379-386](../../src/vfs/op_write.c)）:

```c
LINUX_S_ISREG(...) && (i_flags & EXT4_EXTENTS_FL) && !(i_flags & EXT4_INLINE_DATA_FL)
  && !ext2fs_has_feature_bigalloc(fs->super) && !(fs->flags & EXT2_FLAG_SHARE_DUP)
```

両者で**同一条件が別々に書かれている**（v0.10.2 で「R/W ガード対称化」として揃えられた経緯。関数化されていない）。

---

## 3. 共有 / 重複 / 未共有の分析

### 3.1 共用済み（問題なし）

| 項目 | 説明 |
| :--- | :--- |
| 実 I/O 層 | 両経路とも `win32_aligned_read()` / `win32_aligned_write()` に収束。パーティション範囲クランプ（`logical_off > partition_size` 等で `EXT2_ET_LLSEEK_FAILED`）、64 MiB チャンク分割、`FILE_FLAG_OVERLAPPED` + FLS イベント、`InterlockedAdd64` 統計が共通 |
| 書き込みバッチ | `--rw-fast-io` の `write_data_blocks()` は `io_channel_write_blk64()` を経由し、`win32_io` 側の整列処理・**書込エラー時の無条件 `cache_invalidate_range()`**（[win32_io.c:880-905](../../src/io/win32_io.c)）を共用 |
| ロック階層 | `mut_cs`(Overlay) → `ctx->rwlock` → `ctx->fs_lock` → `win32_io` シャード `cache_lock` の階層を両経路が遵守。`ext4_extent_pread()` はロック非保持、`ext4_vfs_standard_read_extents()` は I/O 中に `fs_lock` を解放 |
| 機能ガード条件 | 内容（extents / inline / bigalloc / share_dup）は一致（ただし重複実装 → 3.2） |
| 上流フォールバック | 両経路とも非対応形式時に `ext2fs_file_open`/`read`/`write`/`close` のステートレス経路へ退避する構造が共通 |

### 3.2 重複実装（コード整理対象）

| # | 重複内容 | 箇所 | 影響 |
| :---: | :--- | :--- | :--- |
| D1 | `is_extent_end_err()` | [src/extent/extent_map.c:72-78](../../src/extent/extent_map.c) / [src/vfs/op_read.c:22-28](../../src/vfs/op_read.c) / [src/vfs/op_write.c:11-17](../../src/vfs/op_write.c)（`_w` 接尾で**3 重**） | `EXT2_ET_EXTENT_NO_NEXT` 等の終端判定が 3 箇所で独立。エラー分類の修正が 3 箇所に必要 |
| D2 | `find_next_leaf_after()`（葉の次 leaf 探索、`NEXT_SIB` → `UP`/`NEXT_SIB` → `DOWN` ループ） | [src/vfs/op_read.c:30-62](../../src/vfs/op_read.c) / [src/vfs/op_write.c:19-51](../../src/vfs/op_write.c)（**ほぼ逐語一致**） | 多段 extent 境界のホール判定ロジックが 2 重。v0.10.1 の「多段エクステント境界ホール修正」が 2 箇所に適用された |
| D3 | extent tree の全 leaf 走査 | `extract_from_extent_tree()`（[extent_map.c:80-125](../../src/extent/extent_map.c)、`EXT2_EXTENT_NEXT_LEAF`）と `ext4_vfs_standard_read_extents()` の収集ループ（[op_read.c:200-301](../../src/vfs/op_read.c)、`goto` + `NEXT_LEAF`） | 「leaf → `(lblk, pblk, len, uninit)` run 列」の生成ロジックが 3 系統（`EXT2_EXTENT_NEXT_LEAF` 系 2 つ + `goto`/`find_next_leaf_after` 系 1 つ） |
| D4 | 機能ガード（extents / inline / bigalloc / share_dup） | [op_read.c:149-155](../../src/vfs/op_read.c) / [op_write.c:379-386](../../src/vfs/op_write.c) | 新機能（例: bigalloc 対応、encrypted inode）追加時に両方を変更する必要。片方だけ緩めると R/W 非対称の破損リスク |
| D5 | 部分ブロック（ブロック先頭/末尾）の RMW バッファ処理 | `blk_buf` スタック 4 KiB + ヒープ fallback（[op_read.c:176-190, 307-360](../../src/vfs/op_read.c)）と `write_data_blocks()`（[op_write.c:53-103](../../src/vfs/op_write.c)） | 同一の「先頭部分 → 一括 → 末尾部分」3 段分割が読み書きで別実装 |

### 3.3 共有されていない（統合の主対象）

| # | 未共有点 | 現状 | 帰結 |
| :---: | :--- | :--- | :--- |
| G1 | **バッチ連続エクステント読み取り**が 2 系統 | RO 既定: `ext4_extent_resolve()`（O(log N) 二分探索）+ `win32_io_pread_direct()`（キャッシュ非経由）<br>`--rw-fast-io`: extent tree 再オープン + `std_read_run_t` 収集 + `io_channel_read_blk64()`（部分ブロックは LRU 経由） | 同一の「連続 run 一括読み + hole ゼロ埋め」を 2 箇所で別実装。性能特性もキャッシュ整合性も異なる。バグ修正・挙動統一が二重コスト |
| G2 | **`ext4_extent_map_t` / `extent_cache` が RW で不使用** | `extent_cache` は RO Lower のみ生成（[op_init.c:766-767](../../src/vfs/op_init.c)）。`--rw-fast-io` は**読み取りごとに `ext2fs_extent_open2()` + `ext2fs_extent_goto()` で extent tree を再走査**（[op_read.c:196-207](../../src/vfs/op_read.c)） | RW の配置解決コストが O(tree) × 呼び出し回数。64 run 上限のため断片化ファイルでは往復が増加（`run_count == 0` まで外側ループ）。RO 既定の O(log N) を RW は得られない |
| G3 | **ハンドル単位 `cached_extents` が RW で利用不能** | `ext4_vfs_read_handle()` の条件に `lower_read_only` が含まれる（[op_read.c:434-436](../../src/vfs/op_read.c)） | WinFsp の連続読み（同一ハンドル）で RW は毎回再走査 |
| G4 | **`ext4_extent_cache_invalidate()` が未使用** | [extent_map.c:610-630](../../src/extent/extent_map.c) に実装済みだが `src/`・`tests/` のどこからも呼ばれない（`ext4_extent_cache_clear()` も unmount 経由のみ） | RO 限定設計のため現状不要。**RW へ extent キャッシュを拡張する際に必須のフックが既に存在**し、invalidate 呼び出し側（write / truncate / rename / extent 変更）が未設計 |
| G5 | `--rw-fast-io` の読み取りは `rwlock` **共有**、書き込みは `rwlock` **排他** | 読みは並列、書きは直列（[op_write.c:367](../../src/vfs/op_write.c)） | RW 書き込みの並列度は 1。統合時に「extent 解決のみ共有ロック + I/O はロックレス」へ寄せられる余地 |
| G6 | `win32_io` の 32 シャードブロックキャッシュと `extent_cache` の関係が未定義 | RO 既定はブロックキャッシュを完全バイパス、`--rw-fast-io` は部分ブロックのみキャッシュ利用 | 同一ファイルへの RO 既定読みと RW 書き込みが併存する構成（Overlay は Lower RO だが Upper は NTFS）がないため現状矛盾しないが、RW で extent キャッシュを導入する場合は**ブロックキャッシュとの整合規則**（write 時の invalidate 範囲）を明文化する必要がある |

---

## 4. 性能根拠（[docs/reports/performance-evaluation.md](performance-evaluation.md) `v0.11.0` 実測）

| ワークロード | RO 既定 (Direct I/O ON) | `--rw` 既定 | `--rw --rw-fast-io` |
| :--- | :--- | :--- | :--- |
| WinFsp `UNBUF SEQ 1024KB` | **2,698.7 MB/s**（RO Std 比 4.03x） | 681.9 MB/s | **2,636.5 MB/s**（RW 既定比 3.87x） |
| VFS 8T Seq 64KB（2048 MB） | **30,573.7 MB/s**（Std 比 35.86x） | 882.5 MB/s | **29,597.4 MB/s**（33.54x） |
| VFS 1T Seq 1MB | 7,018.4 MB/s | 923.2 MB/s | 7,712.1 MB/s（8.35x） |
| VFS 1T Write Seq 1MB（新規割当） | — | 233.9 MB/s | **3,714.0 MB/s**（15.88x） |
| VFS 8T Rnd 4KB（65K ops） | 1,142.5〜1,189.3 MB/s（Std 比 2.57〜3.23x） | 513.4 MB/s | **1,942.0 MB/s**（3.78x） |
| 実デバイス Cold/Unbuf Rnd 4KB | **33.5 MB/s**（Std 31.3 MB/s の 1.07x） | — | — |

**示唆**:

1. RO 既定と `--rw-fast-io` の連続読み性能差は **3.3%**（30,573.7 vs 29,597.4 MB/s）であり、両者は**本質的に同一最適化の 2 実装**であることが数値でも裏付けられる。統合による性能劣化リスクは小さい。
2. 差の要因は G2（extent tree 再走査 vs O(log N) 二分探索）とハンドルキャッシュ（G3）の有無である。統合により RW も O(log N) 解決を得られる。
3. 実ブロックデバイス Cold/Unbuf では Direct Extent I/O が `--no-direct-io` 比 **20.00x**（1,386.2 vs 69.3 MB/s）。物理セクタ一括読み（NO_BUFFERING）の効果が支配的であり、** extent 解決の共有化は「解決コスト」側、一括読みは「I/O 粒度」側**の独立した改善である。
4. ランダム 4 KB は層によって結論が異なる。VFS インプロセスでは `8T Rnd 4KB` が RO 既定 2.57〜3.23x、`--rw --rw-fast-io` 3.78x と高速化経路の優位が大きい一方、**実ブロックデバイスの Cold/Unbuf ランダム 4 KB では Direct Extent I/O の優位は 1.07x（33.5 vs 31.3 MB/s）と小さい**。統合時の回帰検証は連続系だけでなくランダム系・実デバイス Cold を含む 4 モード A/B（`zeroext4_bench.exe` / `--rw-bench`）が必須である。

---

## 5. 統合案の検討

### Option A: 現状維持（コード整理のみ）

重複 D1〜D5 を共通ヘルパーへ集約し、バッチ読み（G1）は 2 実装のまま維持。

- 長所: 変更範囲が小さく、ADR-0012 / roadmap §6.3 の方針（既定 `--rw` ステートレス維持、`--rw-fast-io` は実験的オプトイン）と完全整合。リスクほぼゼロ。
- 短所: 2 系統のバッチ読みが残り、RW は O(tree) 解決のまま。オプション体系の非対称（`--direct-io` / `--no-direct-io`）も残る。
- 評価: **必須の前提作業ではあるが、統合の目的は達成しない。**

### Option B: 共有 extent 解決レイヤーへの集約（推奨中核）

`ext4_extent_map_t`（`runs[]`）を**両経路共通の単一の配置解決表現**とし、`--rw-fast-io` の読み取りを `extent_map` 経由へ切り替え、I/O 実行のみモード別に分離する。

```mermaid
flowchart LR
  A["ext4_extent_extract()<br/>(fs_lock 下・extent tree 1 回)"] --> B["ext4_extent_map_t runs[]<br/>O(log N) resolve"]
  B --> C1["RO / Overlay 既定<br/>win32_io_pread_direct()<br/>(キャッシュ非経由)"]
  B --> C2["--rw-fast-io<br/>io_channel_read_blk64()<br/>(ブロックキャッシュ整合維持)"]
  B --> C3["inspect / fsck-lite<br/>(診断・表示)"]
```

- 変更内容:
  1. `ext4_vfs_standard_read_extents()` の run 収集を `ext4_extent_extract()` 呼び出しへ置換（`std_read_run_t` は `ext4_extent_run_t` へ寄せて `is_uninit` / `is_sparse` を統一表現にする）
  2. I/O 実行を `ext4_extent_io_read()` のような共通関数へ抽出し、`use_block_cache`（RO 既定 = 0、RW fast-io = 1）を引数で分離。`win32_io_pread_direct()` と `io_channel_read_blk64()` の両方を同一の run ループから呼ぶ
  3. D1〜D4 を `src/extent/extent_map.{h,c}`（または新 `src/extent/extent_walk.{h,c}`）へ集約し、`op_read.c` / `op_write.c` の重複を削除
  4. 機能ガードを `ext4_extent_fast_io_supported(ext2_filsys, struct ext2_inode *)` の 1 関数へ集約（読み書き共通）
- 長所: 性能差 2% の 2 実装が 1 実装になり、RW も O(log N) 解決。RO 既定の優位（4.03x / 35.86x）を維持しつつ RW 側の解決コストを削減。`inspect`（`ext4_vfs_get_extents()`、[op_read.c:475+](../../src/vfs/op_read.c)）と CLI `inspect`（[main.c:1119](../../src/cli/main.c)）も同一表現を共用済みであり、統合により「診断表示 = 実 I/O 使用マップ」の一致が保証される。
- 短所: `--rw-fast-io` の読み取り挙動が変わる（extent 抽出が 1 回の全走査になる）ため、巨大 extent tree の初回コストとメモリ（`runs[]`）評価が必要。
- 評価: **統合の中核として推奨。Option C' の前提。**

### Option C: Option B + RW extent マップキャッシュ（**不採用**）

Option B に加え、RW でも `extent_cache` / `handle->cached_extents` を有効化し、**未使用の `ext4_extent_cache_invalidate()` を配線**する案。以下のコスト便益分析により **採用しない**（代替として Option C' を採用）。

- invalidate 呼び出し箇所（候補）: `ext4_vfs_write_stat()`（extent 割当・UNINIT 変換後）、`truncate` / `SetEndOfFile`、`rename`（inode 差し替え）、`unlink`、`chmod`/`fallocate` 系で extent 構造が変わる全操作、Overlay Copy-up（Lower 側は変更しないため対象外）。
- 整合規則（要明文化）: extent 構造変更時は**必ず** `ext4_extent_cache_invalidate(cache, ino)` + `handle->cached_extents` の無効化（`InterlockedExchangePointer` で NULL 化し release）。`win32_io` ブロックキャッシュの `cache_invalidate_range()` とは独立層であり、両方が無効化されることをテストで担保。

**コスト便益分析（不採用の根拠）**:

| 論点 | 実測・実装根拠 | 帰結 |
| :--- | :--- | :--- |
| 書き込み経路は extent マップを読まない | `ext4_vfs_write_extents()` は `ext2fs_extent_goto()` 逐次走査 + `ext2fs_new_range()` / `ext2fs_block_alloc_stats_range()` という**割当 API**で構成（[op_write.c:105-336](../../src/vfs/op_write.c)）。`ext4_extent_map_t` は論理→物理の**検索**専用で割当を表現できない | 書き込み速度への寄与は**ゼロ**。利得は読みのみ |
| 利得の上限 | RO 既定（キャッシュあり）30,573.7 MB/s vs `--rw --rw-fast-io`（キャッシュなし）29,597.4 MB/s = **3.3%**（[performance-evaluation.md:86,101](performance-evaluation.md)）。この差には `win32_io_pread_direct()` の寄与も含まれるため、**extent マップキャッシュ由来の純利益は 3.3% 以下** | 上限が小さい |
| invalidate は「更新」ではなく「削除」 | [extent_map.c:610-631](../../src/extent/extent_map.c) はノードを unlink → `free()`。`ext4_extent_extract()` の `runs[]` は realloc 倍増で**上限なし**（[extent_map.c:55-61](../../src/extent/extent_map.c)） | 「書き込み → map 消滅 → 次読みで extent tree **全再抽出**（O(tree)）」。断片化ファイルほど再抽出が高く、**書き込むファイルほど高い**という逆選択になる |
| `win32_io` ブロックキャッシュは救済にならない | 既定 1024 blk（4 MiB）/ 32 シャード（[win32_io.c:15-16](../../src/io/win32_io.c)）。`win32_read_blk64()` は **`count == 1` のときのみ**キャッシュ経由（[win32_io.c:862](../../src/io/win32_io.c)）。`cache_invalidate_range()` は 32 blk 超で**全 32 シャード排他ロック**（[win32_io.c:433](../../src/io/win32_io.c)） | fast-io の一括読み（最大 1024 blk）はそもそもキャッシュ非経由。欠落を埋める層が存在しない |
| リスクは無界 | invalidate 漏れは**誤ブロック読み＝データ破損**。対象は write / truncate / SetEndOfFile / rename / unlink / fallocate / UNINIT→INIT 変換。加えて同一イメージを `e2fsck` 等の外部プロセスが変更した場合は無検出。`handle->cached_extents` はロックレス取得（`ReadPointerAcquire`）のため無効化と in-flight reader の lifetime 規則（retain/release または epoch 解放）という新複雑さが増える | 上限 3.3% に対し代償が無界。v0.10.1 の「独自バッチを既定から外す」方針と緊張 |

- 評価: **採用しない。** 書き込みモードで extent マップキャッシュを跨書き込み有効にしないことを設計方針とする（§9-1 はこれで解決）。

### Option C': RW 読みシーケンス内限定の短命 extent マップ（Option C の代替・**推奨**）

extent マップの**有効期間を 1 回の読みシーケンス（同一 `rwlock` 共有区間）内に限定**する。`extent_cache` への永続登録も `handle->cached_extents` への保存も行わない。

- 実装形: `ext4_vfs_standard_read_extents()` 内で `ext4_extent_extract()` を 1 回呼んで `ext4_extent_map_t` を生成し、run 収集と I/O を終えたら即 release（スタック寿命のローカル map）。`ext4_extent_cache_get/put/invalidate` は一切使わない。
- 長所: **invalidate 配線が原理的に不要**（map が書き込みをまたいで生存しないため stale 参照が構造的に起こらない）。G1（バッチ読みの 2 系統）と D1〜D4 を解消し、RO 既定と RW fast-io が**同一の抽出・解決・run 表現**を共有する。性能は現状の 33.54x を維持（抽出回数は現状の「読みごとの tree 走査」と同一回数、走査実装が 1 系統に減る）。
- 短所: G2 / G3（inode 単位・ハンドル単位の跨読みキャッシュ）は解消しない。RW の連続読みは現状どおり毎回抽出。ただし §4 の数値が示すとおり、その差は連続読みで 3.3%、ランダム 4 KB で RO 既定 1,142.5〜1,189.3 vs RW fast 1,942.0 MB/s（RW fast の方が優位）であり、実デバイス Cold/Unbuf Rnd 4KB は 1.07x（33.5 vs 31.3 MB/s）と層差が支配的。
- 副次効果: 全抽出 map のメモリは読み 1 回に限定され、跨読み保持による上限問題（§9-5）が軽減する。範囲限定抽出（`ext4_extent_extract_range()`）を追加すればさらに削減可能。
- 評価: **採用。** roadmap Phase 5A の「`--rw-fast-io` 既定昇格」は、跨書き込みキャッシュなしで性能基準を満たせるか否かで判断する。

### Option D: 単一 `--fast-io` フラグへの完全統合（不採用）

`--direct-io` / `--no-direct-io` / `--rw-fast-io` を 1 つの `--fast-io`（モード依存で意味が変わる）へ集約。

- 短所: RO 既定 ON / RW 既定 OFF という**モード依存の既定値**を 1 フラグで表現できず、`--fast-io` の意味がモードごとに異なる（RO = 物理バイパス、RW = バッチのみ）という誤解を招く。ADR-0012 の安全境界（RW で物理バイパス禁止）を CLI 上で明示できなくなる。GUI の既存チェックボックス 2 項目（`EnableDirectIo` / `EnableRwFastIo`）と `DirectIoEditable` の表現も崩れる。
- 評価: **採用しない。** 2 軸分離（Option E）が望ましい。

### Option E: オプション体系（ユーザー提案の評価と推奨）

ユーザー提案:

```
--ro (default), --rw (non-default)
--ro-fast-io (default), --rw-fast-io (experimental)
  - バッチ連続エクステントアクセス
  - fs_lock 外並列読み込み
  - RO mount/open 時のエクステント区間キャッシュ
```

**提案の評価**:

| 提案要素 | 判定 | 備考 |
| :--- | :---: | :--- |
| `--ro`(既定) / `--rw`(非既定) | **賛成（現状と一致）** | 現行も `--ro` は既定であり `--rw` のみ明示。`--ro` を明示フラグとして追加するかは、`--ro` と `--ro-fallback` の語の近さ（[op_init.c](../../src/vfs/op_init.c) の dirty journal フォールバック）に注意。`--ro` は「意図的な RO 指定」として追加価値あり（`--rw` との排他検証も明確化） |
| `--ro-fast-io`(既定 ON) | **賛成（`--direct-io`/`--no-direct-io` の後継として推奨）** | 現行の非対称（既定 ON の明示 ON フラグ + 無効化フラグ）を解消し、`--no-ro-fast-io` で無効化という一貫した対称形にできる。`--rw-fast-io` と語・意味が対称になり、docs/GUI の説明が「fast-io = バッチ連続エクステント I/O の ON/OFF」で統一できる |
| `--rw-fast-io`(experimental) | **賛成（現状維持）** | roadmap Phase 5A の昇格基準定義まで experimental を維持 |
| バッチ連続エクステントアクセス | **両経路で共有済み（実装は 2 系統）** → Option B で 1 系統へ | 3.3 G1 |
| `fs_lock` 外並列読み込み | **両経路で実装済み** | RO 既定はロックレス（ハンドル/extent キャッシュ）、`--rw-fast-io` は run 収集後に解放。統合後も維持 |
| RO mount/open 時のエクステント区間キャッシュ | **実装済み（open 時ではなく read 時の遅延生成）** | `extent_cache` は mount 時生成・read 時 `ext4_extent_cache_get()` miss 時に `ext4_extent_extract()`（[op_read.c:386-400](../../src/vfs/op_read.c)）。ハンドルキャッシュは `ext4_vfs_read_handle()` 初回 read 時。mount/open 時の事前生成は、open ごとに extent tree 走査を追加するため**大容量ファイル少ファイル構成では有利、多数ファイル構成では不利**（遅延生成が妥当）。**現状の遅延生成を維持**し、RW 側には跨読みキャッシュを適用しない（Option C' の 1 読み限定 map。§5 不採用分析）ことを推奨 |

**推奨する最終オプション体系**:

| フラグ | 既定 | 意味 | 互換 |
| :--- | :---: | :--- | :--- |
| `--ro` | 既定 | Read-Only マウントを明示（`--rw` と排他） | 新規（省略時は従来どおり RO 既定） |
| `--rw` | — | Read-Write マウント（既定は完全ステートレス上流経路） | 変更なし |
| `--ro-fast-io` | **既定 ON**（RO / Overlay） | RO Lower のバッチ連続エクステント I/O（物理セクタ一括読み込みを含む）を明示 ON | `--direct-io` の後継（`--direct-io` は受理継続） |
| `--no-ro-fast-io` | — | 上記を無効化し上流 `ext2fs_file_read` 準拠へ | `--no-direct-io` の後継（`--no-direct-io` は受理継続・非推奨表示） |
| `--rw-fast-io` | 既定 OFF（experimental） | RW のバッチ連続エクステント読込／書込（**物理セクタバイパスは含まない**） | 変更なし |

- 検証規則（変更なし・現状維持）: `--ro-fast-io` と `--no-ro-fast-io` 併用不可、`--ro-fast-io` + `--rw` は `-EINVAL`、`--rw-fast-io` は `--rw` 必須。
- 内部表現: `cfg.enable_direct_io` / `cfg.disable_direct_io` は段階的に `cfg.enable_ro_fast_io` / `cfg.disable_ro_fast_io` へリネーム（`ctx->enable_direct_io` は JSON 出力の `direct_io` キーとの互換があり、JSON キーは当面維持して `ro_fast_io` を追加する）。
- 破壊性: 低。既存スクリプト・GUI 設定（`GuiSettings.EnableDirectIo`）はエイリアスで動作継続。`--no-direct-io` は 1 リリース周期で非推奨警告 → 次メジャーで削除。

---

## 6. 推奨実施計画

| Phase | 内容 | 対象 | 検証 | 備考 |
| :---: | :--- | :--- | :--- | :--- |
| **P0** | 重複集約（D1〜D5）: `is_extent_end_err()` / `find_next_leaf_after()` / 機能ガード / 部分ブロック RMW ヘルパーを `src/extent/` へ移動 | `op_read.c`, `op_write.c`, `extent_map.c` | 既存 CTest 58 関数 + `/analyze` + ASan（回帰なし） | 挙動不変のリファクタリング。単独リリース可 |
| **P1** | Option B: `--rw-fast-io` 読み取りを `extent_map` 経由へ。I/O 実行を `use_block_cache` 付き共通関数へ集約（G1 解消） | `op_read.c`, `extent_map.{h,c}`, `win32_io.c`（`win32_io_read_runs()` 相当の追加有無検討） | `zeroext4_bench.exe`（RO A/B）+ `--rw-bench`（fast=0/1）で 4 モード再計測、fsx 型ファザー、`test_rw_standard_stateless_coherence` | 性能は RO 既定 30,573.7 / RW fast 29,597.4 MB/s を下回らないことを合否基準 |
| **P2** | Option E: CLI 体系整理（`--ro` / `--ro-fast-io` / `--no-ro-fast-io`、旧フラグ互換エイリアス + 非推奨警告）、docs / GUI 文言・テスト更新 | `src/cli/main.c`, `src/vfs/ext4_vfs.h`, `gui/`（`ZeroExt4ArgBuilder.cs`, `MountOptions.cs`, `MainViewModel.cs`, `Strings.ja/en.xaml`）, `docs/guides/usage.md` | `ZeroExt4.Gui.Tests`（既存 12 テスト + エイリアス検証追加）、`test_extent_and_overlay.c` のフラグ検証拡張 | P1 と独立に進められる。JSON `direct_io` キーは互換維持 |
| **P3** | ~~Option C: RW extent マップキャッシュ + `ext4_extent_cache_invalidate()` 配線~~ → **Option C'（読みシーケンス内限定 map）として実施**。跨書き込みキャッシュと invalidate 配線は**行わない** | `op_read.c`, `extent_map.{h,c}` | `--rw-bench`（fast=0/1）で 4 モード再計測、`test_rw_standard_stateless_coherence`、交互読み書き（write→read）正しさテスト | **Option C は不採用**（§5 コスト便益分析: 利得 ≤3.3% / stale 破損リスク無界）。跨書き込み extent キャッシュを RW で導入しないことを方針として明文化 |
| **ADR** | 上記を [ADR-0015](../adr/README.md)「エクステント配置解決の単一レイヤー化と fast-io オプション体系」として起案（ADR-0012 を **Supersedes ではなく Amends** として相互リンク） | `docs/adr/0015-*.md`, `docs/adr/README.md`, `docs/architecture.md`, `docs/design/detailed-design.md` §6.1 | — | roadmap §8.2 は `ADR-0015` を POSIX 境界に充てる予定のため、番号は起案時に調整（`ADR-0015` = fast-io 統合、`ADR-0016` = POSIX 境界等） |

### 6.1 フェーズ別の extent_map キャッシュ適用マトリクス

「fast-io = extent_map キャッシュ」「既定モード = ステートレス」という対応関係は**正確ではない**。ステートレスなのは `--no-ro-fast-io` と **既定 `--rw`** であり、**既定 `--ro` は現行から extent_map キャッシュを使用する**（Direct Extent I/O の既定 ON）。

| モード | `extent_map` 使用 | `extent_cache`（inode 単位） | `handle->cached_extents`（ハンドル単位） | 現状 |
| :--- | :---: | :---: | :---: | :--- |
| `--ro` 既定（= `--ro-fast-io` ON） | ○ | ○ | ○ | 現行どおり |
| `--ro --no-ro-fast-io`（現 `--no-direct-io`） | ×（ステートレス） | × | × | 現行どおり |
| `--overlay` 既定 | ○ | ○ | ×（条件が `!ctx->overlay`、[op_read.c:434](../../src/vfs/op_read.c)） | 現行どおり |
| `--rw` 既定 | ×（ステートレス） | × | × | 現行どおり（roadmap §6.3） |
| `--rw --rw-fast-io`（**P1 後**） | ○（読みごとに抽出） | × | × | P1 は「解決表現の共有」でありキャッシュ導入ではない |
| `--rw --rw-fast-io`（**P1 / P3 後**） | ○（読み 1 回ごとに抽出） | × | × | どの Phase でも**跨書き込みキャッシュは導入しない**（Option C 不採用）。map の寿命は読みシーケンス内（Option C'） |

### 6.2 extent_map のロードタイミング（重要）

- **mount 時には一切ロードしない**。`extent_cache` は [op_init.c:766-767](../../src/vfs/op_init.c) で**空の 4096 エントリ枠**（16 シャード）として生成されるだけで、extent tree は走査しない。
- **open 時にもロードしない**。ハンドル単位 `cached_extents` は**初回 `FspRead`** で構築される（[op_read.c:434-460](../../src/vfs/op_read.c)）。
- **初回読み（cache miss）時に、その inode の extent tree を 1 回全走査**して `runs[]` へ展開する（[op_read.c:386-400](../../src/vfs/op_read.c)、[op_read.c:444-460](../../src/vfs/op_read.c) → `ext4_extent_extract()`）。
  - したがって「全 extent_map を読み出す」は**ファイル単位では Yes**（その inode の全 run を展開。`add_run()` は 16 個から realloc 倍増で**上限なし**、[extent_map.c:55-61](../../src/extent/extent_map.c)）、**ボリューム単位では No**（実際に読まれたファイルのみ）。
  - 以後の読みは `ext4_extent_resolve()` の O(log N) 二分探索（[extent_map.c:265-319](../../src/extent/extent_map.c)）。
- **退避**: 4096 エントリ超過時は CLOCK の `referenced` ビット + LRU で退避（[extent_map.c:540-608](../../src/extent/extent_map.c)）。多数ファイル構成では退避後の再読みで再抽出が発生する。
- **書き込み時は全 extent_map を読まない（現状）**。`ext4_vfs_write_extents()` は `ext2fs_extent_goto()` / `find_next_leaf_after()` による**逐次走査**で、1 I/O 1024 blk（4 MiB）単位のみ扱う（[op_write.c:105-336](../../src/vfs/op_write.c)）。
- **書き込み側で invalidate 配線は導入しない（決定）**。`ext4_extent_cache_invalidate()` はノードを**削除**する（更新しない、[extent_map.c:610-631](../../src/extent/extent_map.c)）ため、配線すれば「書き込み → map 消滅 → 次読みで extent tree **全再抽出**（O(tree)）」となり、交互読み書きで全走査コストが反復する。利得上限が 3.3% 以下であることから RW では跨書き込みキャッシュを不採用とし、`ext4_extent_cache_get/put/invalidate` は RO / Overlay 専用としたまま維持する（§5 Option C 不採用、Option C' 採用）。
- **メモリ**: `ext4_extent_run_t` は 32 バイト/run（`uint64`×3 + `int`、[extent_map.h:22-27](../../src/extent/extent_map.h)）。100 万 run の断片化ファイルで約 32 MB / inode。P1 で RW 読みが全抽出へ移行するため、**範囲限定抽出**（`ext4_extent_extract_range()` 相当）または RW の逐次走査維持を検討する（§9-5）。

---

## 7. 安全境界との整合（AGENTS.md §3 / ADR-0012）

| 制約 | 統合案の整合 |
| :--- | :--- |
| Direct Extent I/O（物理セクタバイパス）は Lower RO 限定、`--rw --direct-io` は `-EINVAL` | **維持**。Option B / C' は RW で `io_channel_read_blk64()`（ブロックキャッシュ整合層）を維持し、`win32_io_pread_direct()` を RW に開放しない。ADR-0012 の「将来の RW 性能改善で物理バイパスを持ち上げない」を厳守 |
| 既定 `--rw` は完全ステートレス上流 `libext2fs` | **維持**。`--rw-fast-io` 未指定時は `ext4_vfs_e2fsprogs_read()` / `ext2fs_file_open2/write` のまま（roadmap §6.3） |
| ロック階層 `mut_cs` → `rwlock` → `fs_lock` → `win32_io` シャード | **維持**。extent 抽出は `fs_lock`（共有ロック下）で 1 回、I/O は `fs_lock` 非保持。`extent_cache` / `map_lock` は葉ロックとして上方へ呼び込まない。Option C' の map は呼び出し側の `rwlock` 共有区間内でのみ生存し、`extent_cache` へ登録しないため、書き込み側（`rwlock` 排他区間）から invalidate を呼び出す必要がない |
| `win32_io` のパーティション範囲クランプ | **維持**。統合後も全 I/O は `win32_aligned_read/write()` 経由（[win32_io.c:566-570, 620+](../../src/io/win32_io.c)） |
| Dirty journal / `EXT2_ERROR_FS` の RW 拒否 | 変更なし（ADR-0008） |
| `third_party/e2fsprogs` ゼロパッチ | 変更なし。extent tree 走査は `ext2fs_extent_*` 公開 API のみを使用（`ext2fs_extent_open2` / `goto` / `get` / `NEXT_LEAF`） |
| GUI は CLI/JSON 経由のみ | 変更なし。Option E の GUI 変更は `ZeroExt4ArgBuilder` の引数生成と表示文言のみ |
| Sanitizer / `/analyze` 回帰ゼロ | P0〜P3 各 Phase で `scripts/run_sanitizers.ps1` を実行 |

---

## 8. テスト・ドキュメント影響一覧

**テスト（既存）**:

- [tests/test_extent_and_overlay.c](../../tests/test_extent_and_overlay.c) — `extent_map` 抽出／解決／キャッシュ、CLI フラグ検証
- [tests/test_vfs_operations.c](../../tests/test_vfs_operations.c) — 44 箇所で `fast_io` / `direct_io` 参照（RO/RW 経路、`test_rw_standard_stateless_coherence`、多段 extent / sparse / inline 境界）
- [tests/test_winfsp_callbacks.c](../../tests/test_winfsp_callbacks.c) — WinFsp 経由の読み書き（`FileInfoTimeout` 差分）
- [tests/bench_direct_io.c](../../tests/bench_direct_io.c) — RO A/B（`enable_direct_io=0/1`、[570-601](../../tests/bench_direct_io.c)）と `--rw-bench`（`enable_rw_fast_io=0/1`、[408-442](../../tests/bench_direct_io.c)）
- [ZeroExt4.Gui.Tests/Program.cs](../../gui/ZeroExt4.Gui.Tests/Program.cs) — 引数生成（`--no-direct-io` / `--rw-fast-io` の送出条件、[237-293](../../gui/ZeroExt4.Gui.Tests/Program.cs)）と ViewModel の `DirectIoEditable` / `EffectiveDirectIo`（[710-745](../../gui/ZeroExt4.Gui.Tests/Program.cs)）

**テスト（統合で追加すべき）**:

1. `--rw-fast-io` の extent 断片化ファイル（`runs=65` の `/frag.bin` 相当）で統合前後の速度・正しさを A/B
2. RW での hole / UNINIT extent 読み（統合後の `is_sparse` / `is_uninit` 統一表現の等価性）
3. Option C' 導入時: 同一読みシーケンス内で `ext4_extent_extract()` 由来の run 表現が既存の逐次走査と等価であること（hole / UNINIT 含む）、map が読み終了時に解放され `extent_cache` へ登録されないこと、書き込み後の再読みが常に現在の extent tree から解決されること
4. Option E 導入時: 旧 `--no-direct-io` 指定で新体系と同一経路になること、非推奨警告出力、`--ro-fast-io` + `--rw` の `-EINVAL`

**ドキュメント**:

- [docs/guides/usage.md](../guides/usage.md)（106-143 行のオプション説明）— フラグ体系と 4 モード表を更新
- [docs/design/detailed-design.md](../design/detailed-design.md) §5.1（ロック階層）/ §6.1（extent モジュール）— 共有レイヤーの説明へ更新
- [docs/reports/performance-evaluation.md](performance-evaluation.md) — モード定義表（10-20 行）と再計測
- [docs/adr/0012-...md](../adr/0012-lockless-direct-extent-io-ro-overlay-default.md) — 新 ADR への相互リンク追記
- [docs/roadmap.md](../roadmap.md) §8.1 — Phase 5A の「`--rw-fast-io` 昇格基準」と統合計画の対応
- [CHANGELOG.md](../../CHANGELOG.md), [README.md](../../README.md) / [README.ja.md](../../README.ja.md)（1:1 対応）、[docs/adr/README.md](../adr/README.md) 索引

---

## 9. 未決事項（要判断）

1. ~~**Option C（RW extent マップキャッシュ）を許容するか**~~ → **解決済み（不採用）**。書き込みモードで跨書き込み extent マップキャッシュを導入しないことを設計方針とする（§5 Option C コスト便益分析: 書き込みは map を読まないため寄与ゼロ、利得上限 3.3% 以下、invalidate は削除意味のため交互読み書きで全再抽出が反復、stale 参照は誤ブロック読み＝破損でリスク無界）。代替として Option C'（読みシーケンス内限定 map）を採用する。将来この方針を変える場合は、stale 検出専用テストと Nightly CI（roadmap Phase 5A）を前提条件として ADR で再決定する。
2. **`--direct-io` / `--no-direct-io` の扱い**: 互換エイリアスとして維持する周期（1 リリースか 2 リリースか）、非推奨警告を stderr に出すか `--json` の `warnings` フィールドにするか（GUI の `--json-events` 消費に影響）。
3. **JSON / バナーのキー互換**: `direct_io` / `rw_fast_io` キーは GUI（`DiskModels.DirectIo`、`MountSessionManager`）が消費しているため、当面追加・非削除とし、`ro_fast_io` を併記する方針でよいか。
4. **ADR 番号**: roadmap §8.2 が `ADR-0015` を POSIX 境界に予定している。本検討の ADR を `0015` にするか、roadmap 側を `0016` へ繰り下げるか。
5. **`extent_map` のメモリ上限**: RW で全 extent を 1 回の抽出で保持する場合の `runs[]` 上限（現状 `ext4_extent_extract()` は無制限動的拡張）。大断片化ファイルでの上限ポリシー（部分抽出 + 範囲解決）が必要か。

---

## 10. 次のアクション（提案）

1. 本レポートの Option B（P0 + P1）を承認範囲として確定
2. [ADR-0015 起案](../adr/README.md)（Option B + Option C' + Option E を決定事項として記載し、Option C（跨書き込み RW extent マップキャッシュ）は**不採用方針**として明記）
3. P0（重複集約）を独立コミットで実施し、CTest 58 関数 + `scripts/run_sanitizers.ps1` で回帰ゼロを確認
4. P1 実施前に `zeroext4_bench.exe` / `--rw-bench` のベースラインを保存（統合後の比較基準）
