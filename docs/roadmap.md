# ロードマップ

本書は **ZeroExt4**（`v0.13.0` 時点：`zeroext4.exe` ユーザー空間ドライバ／CLI ＆ `ZeroExt4Gui.exe` デスクトップアプリ）の完了済みマイルストーンと、今後の安全強化・運用性向上・ext4 互換性拡充のロードマップを管理するものである。詳細な変更履歴は [CHANGELOG.md](../CHANGELOG.md) を参照されたい。

---

## 1. 完了済みマイルストーン

| バージョン | 完了日 | 主な達成事項 |
| :--- | :--- | :--- |
| `v0.1.0` | 2026-11-19 | `ZeroExt4`（`zeroext4.exe`）初回リリース。`libext2fs` + WinFsp 基盤、RO / Overlay 既定 Direct Extent I/O、NTFS `--overlay`（`.wh.__ext4_lower_id`）、Dirty Journal 保護、`UmFileContextIsUserContext2 = 1`、同一 SSD ベンチマーク |
| `v0.2.0` | 2026-11-19 | デスクトップ GUI マウントマネージャー `ZeroExt4Gui.exe`（.NET 10 WPF・疎結合 JSON / Named Event IPC）および `ZeroExt4.Gui.Tests` |
| `v0.3.0` | 2026-11-21 | `--trace` Perfetto 出力、Step 1〜4 性能最適化（`OVERLAPPED` + `INFINITE` Timeout + シャード化キャッシュ + Dentry キャッシュ + `FspGetDirInfoByName`）、ASan / Debug CRT リーク / `/analyze` 検証基盤 |
| `v0.4.0` | 2026-11-21 | GitHub Actions CI & タグ自動リリース、VS ツールチェーン自動検出、`LICENSE` (GPLv2) / `THIRD_PARTY_NOTICES.md`、日英バイリンガル `README` |
| `v0.5.0` | 2026-11-21 | 同梱 `e2fsprogs` `1.47.4` 追従（`fs_lock` 導入）・ベンチマーク再評価、`ZeroExt4Gui.exe` 英語／日本語ライブ切替 (i18n)、Phase 1〜4 ロードマップ拡充 |
| `v0.6.0` | 2026-11-21 | CLI `unmount` および GUI 残留ドライブ解除における `QueryDosDeviceW` / `GetVolumeInformationW` ターゲット安全性検証と単体／GUI テスト追加 |
| `v0.7.0` | 2026-11-22 | OSS リポジトリ構造標準化（`CHANGELOG.md` / `CONTRIBUTING.md` / `SECURITY.md` / `AGENTS.md`）、`docs/` の kebab-case 再編、`ADR-0001`〜`ADR-0013` 抽出、CI / Release ワークフロー分離 |
| `v0.8.0` | 2026-11-23 | `--case-sensitive` モード実装（NTFS Upperdir `FileCaseSensitiveInfo`・`:cs` マーカーガード・事前検証／エラー翻訳・`_cs` 推奨パス）、`L:` 優先統一、Dark モード `ComboBox` 修正・GUI ヘッダー見切れ解消 |
| `v0.8.1` | 2026-11-25 | ドキュメント体系整理（H1 タイトル・章番号・リンク名統一、`docs/guides/development.md`・`guides/README.md` 分離、要件 ID の `REQ-F-*`/`REQ-NF-*` 移行、`README`/`overview.md` 実測値同期・重複整理） |
| `v0.9.0` | 2026-11-26 | プロジェクト名・バイナリ・CMake ターゲット／オプション・WPF GUI・設定パスを `ZeroExt4` へ全面リネーム（破壊的変更）、[Ext4Windows との技術比較分析](reports/ext4windows-comparison.md) 追加 |
| `v0.10.0` | 2026-11-27 | `--rw` / 標準経路のバッチ連続エクステント書込・`fs_lock` 外並列読込・整列ゼロコピー書込最適化、`--rw-bench` ＆一貫性テスト追加、同一 SSD / WinFsp 実マウント / VFS ベンチマーク再評価 |
| `v0.10.1` | 2026-11-27 | 独自バッチ連続エクステント読込／書込を新オプトイン **`--rw-fast-io`** へ分離し、既定 `--rw` / `--no-direct-io` を `e2fsprogs` 準拠へ復元（GUI / `--rw-bench` 比較含む）、多段エクステント境界ホール修正、`FspRename` 既存ディレクトリ上書拒否修正、`fsx` 型ファザー・10 スレッド並列 RW ストレス・WSL2 Linux カーネル双方向検証・WinFsp 公式 `winfsp-tests`（45/45 PASS）整備およびドキュメント整合 |
| `v0.10.2` | 2026-11-28 | `--rw-fast-io` のデータ先行書込＆部分失敗ロールバック・R/W ガード対称化・`win32_io` 書込エラー時キャッシュ無条件破棄、`ZEROEXT4_FSX_SEED`/`ZEROEXT4_FSX_OPS` 可変ファザー・4 GiB スパース境界テスト（計 40 関数）・WinFsp 実マウント乱数 I/O + WSL2 検証拡充 |
| `v0.11.0` | 2026-11-28 | **Phase 1〜3 完了**: Overlay v2 識別子・非空未識別フォルダ拒否・`inspect` 拡張診断／`doctor`（GUI Dirty 時 RW 自動抑止含む）、`overlay status/diff/validate/export/reset`・O(1) 双方向ハッシュマップ＆決定論的 inode・WinFsp Reparse Point symlink・Windows 予約名／大小文字衝突ガード・ケースのみリネーム修正、未対応 ext4 機能明示検出＆`--ignore-csum-errors`・非破壊 4 パス診断 `fsck-lite`・既定 `--rw` ステートレス方針明確化・POSIX UID/GID/パーミッション設定（CLI/GUI・ブラウザ `UID:GID` 表示含む、CTest 54 関数・GUI 12 テスト）・性能評価レポート `v0.11.0` 全項目再計測 |
| `v0.11.1` | 2026-11-28 | ケース非区別環境での実ディレクトリ／自己参照 symlink 共存時のオープン不具合修正（`dentry_cache` 衝突ガード・Overlay `lower_ino` 分離・Copy-up 後実表記解決）、リリースアーカイブへ [利用ガイド](guides/usage.md) 同梱（CTest 57 関数・GUI 12 テスト） |
| `v0.11.2` | 2026-11-29 | CI `--overlay` における祖先ディレクトリ・既存 leaf の 3 段優先順位ケース正規化（[ADR-0014](adr/0014-overlay-ancestor-case-normalization.md)：`Upper NTFS > Lower ext4 > 要求表記`、`rename` 宛先 leaf 保持・`test_overlay_ancestor_case_normalization` 追加・CTest 58 関数／GUI 12 テスト）、Phase 4〜5 ロードマップ具体化 |
| `v0.12.0` | 2026-12-01 | エクステント配置解決の単一レイヤー化（[ADR-0015](adr/0015-extent-resolution-single-layer-and-fast-io-options.md)：`src/extent/extent_walk.{h,c}` 集約、`--rw --rw-fast-io` の範囲限定＋スタック優先抽出 `ext4_extent_extract_range()` ＆ `ext4_extent_pread_cached()` 統合）、マウントオプション体系の対称化（`--ro` / `--ro-fast-io` / `--no-ro-fast-io` 正規化、旧 `--direct-io` / `--no-direct-io` 削除、JSON `ro_fast_io` 併記、GUI RW モード時の `RO Fast I/O` 非表示化）、`cli_options` スイート追加（CTest 7 スイート 60 関数・GUI 12 テスト）、[性能評価レポート](reports/performance-evaluation.md) `v0.12.0` 全項目再計測 |
| `v0.13.0` | 2026-12-02 | `mount` オプションを完全排他の 6 択（`--ro-fast` [既定] / `--ro-std` / `--rw-std` / `--rw-fast` / `--overlay-fast` / `--overlay-std`）へ統一し、旧マウントフラグ（`--ro` / `--rw` / `--overlay` / `--ro-fast-io` / `--no-ro-fast-io` / `--rw-fast-io`）を完全廃止（`-EINVAL` 明示拒否）、GUI・テスト・ベンチスクリプト・ドキュメント一式を更新 |

---

## 2. 基本方針と安全境界

`ZeroExt4` の中核価値は、以下の 4 点にある。

1. **BSOD リスクゼロのユーザー空間実装**: Windows カーネル空間へ独自の ext4 コードを入れず、`WinFsp` + 上流 `e2fsprogs` (`libext2fs`) により安全性を担保する。
2. **Native NTFS 並みの高速読取**: 2-Tier I/O バイパス（`FileInfoTimeout=INFINITE` による NT Cache Manager 協調＋`O(log N)` Direct Extent I/O＋`FILE_FLAG_OVERLAPPED` 並列非同期 I/O）により、WSL2 9P を大きく上回る性能を実現する。
3. **非破壊の NTFS Overlay 運用 (`--overlay-fast` / `--overlay-std`)**: Linux 側 ext4 ボリュームを厳密に Read-Only に保ったまま、変更・新規作成・Whiteout 削除だけを Windows NTFS 上の Upperdir へ逃がせる。
4. **診断・検証基盤の内蔵**: リアルタイム統計 IPC、Perfetto トレース (`--trace`)、ベンチマーク (`zeroext4_bench.exe`)、ASan / CRT リーク検出 / `/analyze` が既に整備されている。

したがって今後の拡張は、単なる機能追加よりも以下の**設計上の安全境界**を守りながら段階的に進める。

- **Direct Extent I/O（RO Fast I/O）は Lower Read-Only 限定を維持する**:
  - 現行どおり **`--ro-fast`（既定）** および **`--overlay-fast` の Lower 側（既定 ON）** に限定し、**`--rw-std` / `--rw-fast` では RO Fast I/O（Direct Extent I/O）を無効**とするポリシーを維持する（`v0.13.0` 以降の 6 択マウントオプション体系、[ADR-0015](adr/0015-extent-resolution-single-layer-and-fast-io-options.md)）。
  - **拒否は 2 段構え**: CLI 側では 6 択フラグが相互排他（複数指定は `-EINVAL`）で、`--ro` / `--rw` / `--overlay` / `--ro-fast-io` / `--no-ro-fast-io` / `--direct-io` / `--no-direct-io` / `--rw-fast-io` など削除済み旧フラグも移行案内付き `-EINVAL` で拒否するため、「RW モードで RO Fast I/O を要求する組み合わせ」はオプション指定としては成立しない。VFS 側にも `enable_direct_io && !lower_read_only` および `enable_rw_fast_io && lower_read_only` のガード（`-EINVAL`）を防御線として残す。`libext2fs` の内部 dirty buffer・journal・inode cache が関与する直接書き込みモードでの物理セクタバイパスは、わずかな無効化遅延やキャッシュ不整合が重大なデータ破損・Read-After-Write 不整合に直結するため解禁しない。
- **Windows 上での破壊的 FS 自動修復（`e2fsck -y` 相当）は非目標とする**:
  - ext4 の修復は Linux 本家の `e2fsck` が最も安全かつ正確である。`ZeroExt4` は未再生ジャーナル／エラーフラグ／不整合の確実な検出と非破壊の事前診断（`inspect` / `fsck-lite`）に徹し、危険なボリュームに対する不用意な RW マウントを確実に阻止する。

---

## 3. 今後のフェーズ全体像

| Phase | テーマ | 主な対象・成果物 | 状況 / 優先度 |
| :--- | :--- | :--- | :---: |
| **Phase 1**<br>（短期） | **安全性・診断の強化** | 非空未識別 Upperdir の拒否＆v2 `.wh.__ext4_lower_id` 強化、GUI Dirty/エラー時 RW 抑止、`inspect` 診断拡充・`zeroext4 doctor`（GUI i18n は `v0.5.0`、安全 `unmount` 検証は `v0.6.0`、`--case-sensitive` は `v0.8.0` で完了） | **完了** |
| **Phase 2**<br>（中期） | **Overlay 運用性・スケーラビリティ・名前空間の強化** | `overlay status/diff/validate/export/reset`、ハッシュ化による inode/path マップ O(1) 高速化、WinFsp Reparse Point 経由の symlink 透過対応、Windows 予約名／大小文字衝突の整理 | **完了** |
| **Phase 3**<br>（中長期） | **ext4 互換性・読み取り専用診断・RW 標準経路の改善** | `fscrypt` / 外部ジャーナル等の明示検出＆`--ignore-csum-errors`、非破壊診断 `zeroext4 fsck-lite`、多段 extent / sparse / inline / csum 破損境界テスト、既定 `--rw` のステートレス `libext2fs` 経路維持＆`inline_data` 境界修正 | **完了** |
| **Phase 3.5**<br>（次版 `v0.13.1`） | **正確性・安全性の是正（[詳細 §9](#9-phase-35正確性安全性の是正v0131最優先)）** | 空き容量（Linux `df` 整合 & Overlay 一貫性）、`ro_compat`/`incompat` 機能ガード強化、`zeroext4 version`／版数一元化、文書・テスト整合、`/analyze` 警告整理 | **最優先** |
| **Phase 4**<br>（長期） | **配布パッケージング・エコシステム拡充** | `winget` マニフェスト、`.NET` 自己完結／AOT 配布評価、WSL2／複数マウント競合プリチェック、`overlay export` Linux 側適用スクリプト（[§7](#7-phase-4配布パッケージングエコシステム拡充)） | **中**（残課題は §7.3） |
| **Phase 5A**<br>（高） | **RW 整合性・検証基準の明確化** | `--rw-std` / `--rw-fast` の `s_state` クリーン／ダーティ管理・JBD2 方針 ADR 化、`--rw-fast` 昇格基準定義、Overlay 実マウント `winfsp-tests` 拡張（[§8.1](#81-phase-5a--rw-整合性検証基準の明確化高)） | **高** |
| **Phase 5B**<br>（中期） | **POSIX 互換境界の明確化** | ハードリンク・`xattr` / EA・`PersistentAcls`・`casefold` 等の未対応機能を `docs/requirements.md` 非目標明記または `ADR-0017` 以降で境界定義（`ADR-0016` は GUI 配布モデルに充当） | **中** |
| **Phase 5C**<br>（中期） | **WinFsp 拡張コールバック・変更通知** | アクティブ変更通知 (`FspFileSystemNotify*`) 検討、`GetStreamInfo` / `Control` / `CreateEx` / `GetEa` 等未登録コールバックおよび `reparse*` 再評価の整理 | **中** |

> [!NOTE]
> **章立ての順序について**: 既存の設計文書・ADR からの章番号参照（`§7` = Phase 4、`§8.2` = Phase 5B 等）を維持するため、直近のホットフィックス群 **Phase 3.5（`v0.13.1`・最優先）は末尾の [§9](#9-phase-35正確性安全性の是正v0131最優先) に配置** している（着手順位は上記の通り **Phase 3.5 → Phase 5A / Phase 4**）。

---

## 4. Phase 1：安全性・診断の強化（完了）

### 4.1 Overlay Upperdir 安全性・Lower 識別子ガードの強化（完了）

`src/overlay/overlay_vfs.c` および WPF GUI（`DriveLetterService` / `MainViewModel`）で以下を実装済み：

- **非空かつマーカー無し Upperdir の拒否**:
  - `.wh.__ext4_lower_id` が存在しない非空 Upperdir は CLI・GUI とも安全のため拒否（`-ENOTEMPTY` / 事前バリデーションエラー）し、新しいフォルダまたは空フォルダの指定を促す。
- **Lower 識別子の v2 拡張（複製 `.img` / VHDX・破損対策）**:
  - `v2;uuid=<lower_uuid>;blocks=<blocks>;bsize=<bsize>;part_uuid=<part_uuid>;part_off=<part_off>;part_size=<part_size>;cs=<0|1>` 形式へ拡張し、GPT Partition UUID やパーティション配置を含めて照合する（既存の v1 形式も後方互換維持）。
  - 破損した `.wh.__ext4_lower_id` (`-EINVAL`) および未知の将来バージョン (`-ENOTSUP`) は安全のため Overlay RW を拒否する。
- **GUI 事前診断との連携**:
  - `NEEDS_RECOVERY` / `HAS_ERRORS` 等で `MountAdvice.ReadWriteAllowed == false` のボリュームでは、GUI 上で Read-Write カードを自動抑止し、保存済み RW プリセットも自動で Read-Only へフォールバックする。

### 4.2 `inspect` 診断出力の拡充と `zeroext4 doctor` コマンド（完了）

- **`zeroext4 inspect --json` / `list --json` の拡張**:
  - `partition_uuid`、可読な機能フラグ配列（`feature_compat_names` / `feature_incompat_names` / `feature_ro_compat_names`）、`last_mount_time` / `last_fsck_time` / `fsck_error_count`、`metadata_csum_enabled` / `sb_checksum_valid`、および `mount_advice`（`read_only_allowed` / `overlay_allowed` / `read_write_allowed` / `recommended_mode` / 理由）を出力する。
- **`zeroext4 doctor` サブコマンドの追加**:
  - WinFsp ランタイム導入状態（DLL パス・バージョン）、プロセス管理者権限状態、指定ソースの健全性、および指定 `--overlay` Upperdir 整合性を 1 コマンドで診断・JSON 出力できる自己診断コマンドを追加し、GUI「詳細 & ログ」タブからも呼び出し可能とした。

---

## 5. Phase 2：Overlay 運用性・スケーラビリティ・名前空間の強化（完了）

### 5.1 Overlay 差分管理コマンド & GUI 支援 (`overlay status / diff / validate / export / reset`)（完了）

- **`zeroext4 overlay status / diff / validate / export / reset --upper <dir> [--lower <src>] [--json]`**:
  - `status` / `diff`: Upperdir 内の変更済み（`modified`）・新規（`added`）・削除（`.wh.*` Whiteout）・不透過ディレクトリ（`.wh.__dir_opaque`）の件数・一覧・Upper 消費容量を集計し JSON / テキスト出力する。
  - `validate`: v2/v1 マーカー整合性、孤立 Whiteout、残留一時ファイル (`.ext4tmp_*`)、NTFS Reparse Point、Windows 非互換名・パス長を事前検査する。
  - `export`: `manifest.json`（差分メタデータ・Lower ID 情報）と変更ファイル群 (`files/...`) を POSIX USTAR/PAX `.tar` アーカイブとして書き出す。
  - `reset --yes`: `.wh.__ext4_lower_id` を保持したまま差分内容を安全に初期化する（マーカー無し非空フォルダは無条件拒否）。
- **GUI 上での差分プレビューと安全なリセット**:
  - `ZeroExt4Gui.exe` の Overlay カードに **「差分を確認」「エクスポート (.tar)」「差分をリセット」**（稼働中マウント時は抑止＋確認ダイアログ付き）と差分エントリプレビューを追加した。

### 5.2 Overlay 内部構造のスケーラビリティと inode 安定性（完了）

- **双方向ハッシュテーブルによる O(1) ルックアップ**:
  - `src/overlay/overlay_vfs.c` の inode ⇔ path マッピングを単方向リスト (`O(N)`) から動的リサイズ可能な `ino_buckets` + `path_buckets`（Shared ロック高速パス付き `O(1)`）へ置換し、`overlay_vfs_readdir()` 内の `ov_name_list_t` もハッシュ索引化した。
- **合成 inode 番号（`0x80000000U+`）の決定論的割り当て**:
  - パスハッシュ由来の決定論的合成 inode と Linear Probing により再マウント後も同一パスの合成 inode を維持し、`rename` 時も `ino` を不変に保つようにした。
- **Lower 大規模ディレクトリ `rename` 時の事前検証＆安全制御**:
  - 事前ツリー容量・件数走査 (`measure_lower_tree_copyup`)、NTFS 空き容量事前チェック (`-ENOSPC` 早期拒否)、大容量 Copy-up 警告、および失敗時の部分コピーロールバックを実装した（GUI / ドキュメントでも仕様を明記）。

### 5.3 WinFsp シンボリックリンク透過対応（Reparse Point）および名前空間エッジケース（完了）

- **Windows Reparse Point (`IO_REPARSE_TAG_SYMLINK`) 連携**:
  - `VolumeParams.ReparsePoints = 1` および `ResolveReparsePoints` / `GetReparsePoint` / `SetReparsePoint` / `DeleteReparsePoint` を実装し、ボリューム内相対・POSIX 絶対（ボリューム相対への変換）およびディレクトリ symlink（`ReadDirectory` ロック外後処理による `FILE_ATTRIBUTE_DIRECTORY` 付与・循環参照上限 16 段）に対応した。ホスト側脱出パス（ドライブ文字 / UNC / `..` 越境）は安全のため遮断する。
  - Overlay 時は Lower symlink 参照 (`readlink`) と削除 (`.wh.*`) を許可しつつ、Copy-up / 新規 symlink 作成 / リネームは `-ENOTSUP` として明確に禁止した。
- **Windows 固有の名前空間ガード & 大文字小文字衝突解決**:
  - `src/common/win_namespace.c` で予約デバイス名（`CON`, `NUL`, `AUX`, `PRN`, `COM1..9`, `LPT1..9` 拡張子付き含む）、禁止文字 (`< > : " | ? * \`)、末尾ドット／空白を検出し、WinFsp 作成／リネーム・Overlay Copy-up・Lower 無条件スキップ（Lower RO 閲覧は安全維持）を実装した。
  - 既定 Case-Insensitive モードにおける `Foo.txt` / `foo.txt` 衝突時は「厳密一致優先 → 辞書順最小名 → 最小 inode」の決定論的ルールと警告ログ＋`stat_ci_collisions` カウンタを導入した。

---

## 6. Phase 3：ext4 互換性・読み取り専用診断 (`fsck-lite`)・RW 標準経路の改善（完了）

### 6.1 未対応 ext4 機能の明示検出と境界テスト拡充（完了）

- **未対応／制限付き ext4 機能の明示検出とガード**:
  - `src/disk/superblock_probe.c` で `s_journal_dev`（外部ジャーナル参照 `ext4_probe_has_external_journal`）、`unsupported_incompat`、`unsupported_ro_compat` を検出し、`ext4_evaluate_mount_advice`・`ext4_vfs_mount`・`zeroext4 inspect` に理由と対処方法付きの詳細診断を実装した。
  - `EXT3_FEATURE_INCOMPAT_JOURNAL_DEV` および未知 `incompat` ビットは `-ENOTSUP` でマウントを拒否し、`fscrypt` (`encrypt`) / `fs-verity` (`verity`) / 外部ジャーナル (`s_journal_dev`) / 未知 `ro_compat` は直接 `--rw` を `-ENOTSUP` で遮断したうえで RO／Overlay 時に明示警告を出力する。
  - CLI `mount` に `--ignore-csum-errors` オプションを実装し、`--rw` との併用は `-EINVAL` で拒否して RO／Overlay の診断・救出用途に限定した。
- **ext4 フォーマット境界の回帰テスト拡充**:
  - `test_ext4_format_boundaries_phase3` 等により、1KB ブロック 380 断片による `eh_depth >= 2` 多段エクステント木、実ブロック非ゼロ汚染済みの未初期化エクステント (`EXT2_EXTENT_FLAGS_UNINIT`) の RO/RW 双方でのゼロ埋め読取、`inline_data` の RO Direct I/O フォールバック読取および `--rw` 書き込み時の透過的エクステント展開、スパース／`truncate`／`huge_file`（4 GiB 超境界）・`metadata_csum` 不正検出と `--ignore-csum-errors` を網羅した。

### 6.2 読み取り専用整合性診断 (`zeroext4 fsck-lite`)（完了）

- **非破壊診断エンジン & CLI／GUI 連携**:
  - [fsck_lite.h](../src/disk/fsck_lite.h)・[fsck_lite.c](../src/disk/fsck_lite.c) を新設し、常に `read_only = 1` ＋ `EXT2_FLAG_IGNORE_CSUM_ERRORS`（書き込みゼロ）で 4 パスの整合性検査を行う `zeroext4 fsck-lite <image_or_disk> [--partition <N>] [--json]` および `ZeroExt4CoreClient.RunFsckLiteAsync` を実装した。
- **主な検査項目**:
  - **Pass 1**: スーパーブロック magic・パーティション境界超過・CRC32C チェックサム、各ブロックグループ記述子 (BGD) のチェックサム・ビットマップ/inode table 境界・空き数上限検査
  - **Pass 2**: ブロック／inode ビットマップ読込およびメタデータチェックサム検証、重複ブロック追跡（64 GB 以下は厳密ビットセット、超大容量時は有界ハッシュテーブル）
  - **Pass 3**: 割り当て済み inode の CRC32C チェックサム、`EXT4_EXTENTS_FL` ツリーの論理オフセット単調性／重複／物理ブロック境界・ビットマップ整合・複数ファイル間の物理ブロック重複検出 (`EXTENT_DUPLICATE_BLOCK`)
  - **Pass 4**: 全ディレクトリのブロックチェックサム・`rec_len`/`name_len`/inode 範囲・`.`/`..`・htree/inline_data 整合、孤立 inode チェーン (`s_last_orphan`) の循環・範囲検査、JBD2 ジャーナルヘッダ (`magic`, `s_start`, `s_errno`) 検査

### 6.3 標準 `--rw` の `libext2fs` ステートレス経路の整合性維持・ポリシー明確化（完了）

- **標準 `--rw` は完全ステートレス経路を維持（設計決定）**:
  - 4 モードの役割と安全性境界を明確化するため、既定の `--rw` は RO Fast I/O（Direct Extent I/O）を無効としたまま **I/O ごとに `ext2fs_file_open` / `ext2fs_file_close` を行う完全ステートレスな上流 `libext2fs` リファレンス経路** を維持する方針を決定した（キャッシュ性能は `win32_io` 32 シャードブロックキャッシュおよび `libext2fs` inode キャッシュで確保し、高速化パスは実験的オプトイン `--rw --rw-fast-io` に明確分離）。この方針は [`ADR-0012`](adr/0012-lockless-direct-extent-io-ro-overlay-default.md) と [`ADR-0015`](adr/0015-extent-resolution-single-layer-and-fast-io-options.md) で明文化した。
  - また `ext4_vfs_standard_read_fallback_locked()` における `inline_data` 読み取り時の `EXT2_I_SIZE` 上限クランプ修正（上流 `ext2fs_file_read_inline_data` の余剰ゼロ埋め回避）と、標準 `--rw` 連続書込／別ハンドル間即時可視性／`truncate` 後 `fsck-lite` 整合性検証（`test_rw_standard_stateless_coherence`）を追加した。

---

## 7. Phase 4：配布・パッケージング・エコシステム拡充

### 7.1 パッケージ配布 (`winget` / ポータブル ZIP / 自己完結ビルド)

- GitHub Actions の `v*.*.*` リリース自動公開ワークフロー（[.github/workflows/release.yml](../.github/workflows/release.yml)）が生成する ZIP + SHA256 を基盤に、決定論的 ZIP 生成スクリプトの整備、`release.yml` におけるタグ名とバイナリ内蔵バージョン（§9.3）の一致検証、および `winget-pkgs` 用マニフェストテンプレート・WinFsp 依存宣言 (`Dependencies`) を整備する。
- 現在 `ZeroExt4Gui.exe` はフレームワーク依存の `.NET 10 Desktop Runtime` 前提となっているため、ランタイム未導入環境でもそのまま起動できる `SelfContained` / `PublishAot` 配布版のバイナリサイズ・起動時間トレードオフを実測評価し、配布方針を `ADR-0016` として確定する。

### 7.2 WSL2 `ext4.vhdx`・Overlay 運用ワークフロー強化

- **停止済みソース／多重マウント競合プリチェックの拡充**: WSL2 仮想ディスク（`ext4.vhdx`）やイメージファイル／物理ディスクに対する二重アクセスを防ぐため、`zeroext4 doctor` およびマウント前検証に WSL2 稼働中プリチェック（`wsl --list --running` やディストリ設定照合）、Hyper-V / VHD ロック検出、既存 `zeroext4.exe` マウントとの競合検出を統合する。
- **Overlay 差分の Linux 側書き戻し補助**: `zeroext4 overlay export` が生成する `.tar` アーカイブ（`manifest.json` + `files/`）に対し、Linux 側で Whiteout・`.wh.__dir_opaque` 削除・パーミッション／所有者復元を含めて安全に適用または差分検査（`--dry-run`）できる検証済みシェルスクリプト（`apply-overlay.sh` 等）の同梱を検討する。

### 7.3 Phase 4 の残課題と進め方

`main` には §4.2 の `zeroext4 doctor`（CLI 実行＋GUI「詳細 & ログ」タブでの要約テキスト表示 `DoctorSummary`）が既に入っている。未達項目は以下の順序で進める（バージョン表示の一元化および `zeroext4 version` / `--version` は §9.3 として `v0.13.1` へ前倒しする）。

| # | 残課題 | 依存・備考 |
| :--- | :--- | :--- |
| 1 | GUI 診断 UI の構造化表示（`doctor` / `fsck-lite` JSON の詳細構造化ビューア・i18n 強化） | 現在は `DoctorSummary` のテキスト表示のみ。`MainWindow.xaml` / `MainViewModel.cs` を更新 |
| 2 | 決定論的 ZIP 生成のスクリプト化＋署名／検証手順＋インストール／アンインストール手順の文書化 | 現行 [release.yml](../.github/workflows/release.yml) は `Compress-Archive` インライン生成で決定論的でない（§7.1 の前提整備）。§9.3 のタグ＝バージョン一致検証もここで統合 |
| 3 | `.NET` `SelfContained` / `PublishAot` の実測評価と配布モデルの ADR 化 | `ADR-0016` を充当予定（§8.2 の POSIX 境界 ADR は `ADR-0017` 以降へ繰り下げ） |
| 4 | WSL2／VHD／他マウントとの多重アクセス競合プリチェックの `doctor`・`mount` 統合 | §7.2 の項目（WSL2 稼働状態・ソースロック検査） |
| 5 | `overlay export` 向け Linux 側差分適用スクリプト（`.wh.*` / opaque 対応、`--dry-run` 付き）の検証・同梱 | §7.2 の項目 |
| 6 | `winget-pkgs` 用マニフェストと WinFsp 依存宣言 | 2 の配布物整備が前提 |

---

## 8. Phase 5：RW 整合性・POSIX 境界・WinFsp 拡張

### 8.1 Phase 5A — RW 整合性・検証基準の明確化（高）

- **`s_state` (`EXT2_VALID_FS`) クリーン／ダーティ管理と JBD2 ジャーナル方針の ADR 化**:
  - 現行の直接 RW（`--rw-std` / `--rw-fast`）は `libext2fs` の非ジャーナル更新（`non-journaled updates`）であり、クラッシュ後に `s_state` が `VALID` のまま残ると次回 Linux マウント時に `e2fsck` が自動起動しない危険がある。JBD2 トランザクション実装の採否に先立ち、**実効的な安全強化として「RW マウント開始時に `EXT2_VALID_FS` を落としてフラッシュし、正常アンマウント時のみ復元する（異常終了時は Dirty 扱い＋`EXT2_ERROR_FS` 保護方針を明文化）」設計** を優先検討し、`ADR-0017` 以降として決定する。
- **`--rw-fast` の既定昇格基準と Overlay 実マウント検証の拡張**:
  - `fsx` 型ファザー・4 GiB スパース境界・10 スレッド並列 RW ストレス・WinFsp 公式 `winfsp-tests`（exclusions 7 件は [testing.md](testing.md) に文書化済み）・`scripts/verify_e2fsck_wsl.ps1 -RandOps`・`scripts/run_winfsp_tests.ps1` を**リリース前に手動でフル実行**し、その合否を昇格条件とする（本リポジトリはコミット／CI の頻度が高くないため、Nightly 等の常時 CI ジョブは新設しない。実行手順と記録は [testing.md](testing.md) にチェックリストとして残す）。
  - あわせて `scripts/run_winfsp_tests.ps1` の対象を `--overlay-fast` モードにも拡張し、Overlay の Win32 セマンティクス互換（リネーム・属性・削除／再作成）を実マウントで継続検証できるようにする。昇格後も `--rw-fast` は **extent 配置解決の読み取り専用シーケンスキャッシュにとどめ、書き込み経路では extent キャッシュを登録・参照しない**（`ADR-0015` の extent キャッシュ境界）。
- **`ro_compat` / `incompat` ゲート厳格化（§9.2）との連携**: `--rw-std` / `--rw-fast` で安全に扱える feature 集合（`bigalloc`・`quota`・`project`・`orphan_present`・`casefold` 等）の恒久方針を上記 ADR と同じ文脈で確定する。

### 8.2 Phase 5B — POSIX 互換境界の明確化

> **ADR 番号の充当状況**: `ADR-0016` は Phase 4 の GUI 配布モデル（§7.3 #3）に充当予定のため、本 Phase の POSIX 互換境界 ADR は **`ADR-0017` 以降**とする（[ADR-0015](adr/0015-extent-resolution-single-layer-and-fast-io-options.md) が `ADR-0016` 以降への繰り下げを記録済み）。

| 機能 | 現状 | 今後の方針 |
| :--- | :--- | :--- |
| ハードリンク | `i_links_count` の参照・デクリメントのみ実装（新規リンク作成経路なし） | [要件定義書](requirements.md) で非目標と明記するか、対応する場合は `ADR-0017` 以降で境界を定義 |
| `xattr` / EA | `libext2fs` の `ext_attr.c` はリンク済みだが WinFsp `GetEa`/`SetEa` および `user.*` 読取 API 未実装 | コンテナイメージ・SELinux/ACL 付きボリューム閲覧以外の対応要否を整理 |
| UID/GID・ACL | `PersistentAcls = 0`・既定 SD 返却（`v0.11.0` で `--uid`/`--gid`/`--inherit-owner`/`--fmode`/`--dmode` を追加済み） | Windows 側からの動的 `chown`/`chmod`/ACL 変更をスコープ外とするか検討 |
| `bigalloc` / `casefold` / `quota` / `project` / `ea_inode` / `largedir` | 上流 `EXT2_LIB_FEATURE_*_SUPP` マスクに含まれるため `unsupported_*` に現れず、**個別検証なしでマウント通過**（§9.2 で安全ゲートを厳格化） | 「明示拒否 / RO のみ制限付き許可（診断表示）/ 完全対応」の 3 段階方針をテストで固定し、`mkfs.ext4 -O` fixture で回帰化 |

### 8.3 Phase 5C — WinFsp 拡張コールバック・変更通知・検証カバレッジ

`src/driver/winfsp_driver.c` の `FSP_FILE_SYSTEM_INTERFACE` テーブル（[winfsp.h](../third_party/winfsp/include/winfsp/winfsp.h)）で**未登録のコールバック**は `GetStreamInfo` / `Control` / `CreateEx` / `OverwriteEx` / `GetEa` / `SetEa` / `DispatcherStopped` である（`GetSecurity` / `SetSecurity` は登録済み・`PersistentAcls = 0` で既定 SD 返却）。

- **ディレクトリ変更通知（`FspFileSystemNotifyBegin` / `FspFileSystemNotify` / `FspFileSystemNotifyEnd`）の検討**: WinFsp における変更通知は `FSP_FILE_SYSTEM_INTERFACE` のコールバックではなく能動通知 API で駆動する仕組みであり、未接続のため Explorer の自動更新（F5 不要化）やビルドツールのファイル監視に影響する。RO / Overlay / RW 各モードでの実装コスト・通知精度と `dirnotify_test` 有効化の可否を評価する。
- **未登録 WinFsp コールバック（`GetStreamInfo` / `Control` / `CreateEx` / `GetEa`・`SetEa`）の整理**: `GetStreamInfo` 未実装は ADS 列挙やバックアップ／インデクサ系 API の挙動に影響し、`Control` / `CreateEx` は拡張 IOCTL や作成時 EA／リパース処理に関わるため、各コールバックの対応／非対応（`STATUS_NOT_SUPPORTED` 維持）を Phase 5C で整理する。
- **バイトレンジロックと共有 `mmap` の注意点文書化**: WinFsp のバイトレンジロック（`IRP_MJ_LOCK_CONTROL`）は主にカーネルドライバ側で処理され、ユーザー空間インターフェースの明示ロックテスト（`winfsp-tests` の `-lock*` 除外）や Linux 側との同時ロック協調はサポート対象外である。RW モード（`--rw-std` / `--rw-fast`）と共有 `mmap` を併用する際の排他制約を [SECURITY.md](../SECURITY.md) や [利用ガイド](guides/usage.md) に明記する。
- **`winfsp-tests` 除外 7 項目の再整理（`reparse*` の再評価と `namelen` 上限の明確化）**:
  - [scripts/run_winfsp_tests.ps1](../scripts/run_winfsp_tests.ps1) で現在除外されている 7 項目の内訳は `reparse*` / `dirnotify_test` / `lock*` / `create_fileattr_test` / `setfileinfo_test` / `create_namelen_test` / `querydir_namelen_test` である。
  - このうち **`reparse*`** は `v0.11.0` で `ReparsePoints = 1`・`ResolveReparsePoints` 等が実装済みになったため、現実装で通過・再有効化できるか再評価する。
  - 一方 **`create_namelen_test` / `querydir_namelen_test`**（254 UTF-16 文字＝762 UTF-8 バイト長テスト）が除外されている理由は、`VolumeParams.MaxComponentLength = EXT2_NAME_LEN`（255）と Win32 の UTF-16 文字数単位との違いではなく、**ext4 オンディスク仕様そのものがファイル名上限 255 UTF-8 バイトであるため**（3 バイト日本語文字は物理的に約 85 文字までしか格納不可）。これは変換では解消できない恒久仕様差として [testing.md](testing.md) に明確化する。

---

## 9. Phase 3.5：正確性・安全性の是正（`v0.13.1`、最優先）

Phase 4（配布チャネル拡大）より前に、容量表示・機能マウントガード・バージョン管理・検証ドキュメントの正確性を固めるためのホットフィックス群。**CLI / VFS の破壊的変更は含めない**。

### 9.1 空き容量レポートの正確化（Linux `df` 整合 & Overlay 一貫性）

Windows Explorer の容量表示は `src/driver/winfsp_driver.c` の `FspGetVolumeInfo` が `ext4_vfs_statfs()` の結果をそのまま渡すため、`statfs` 層の計算がそのまま UI に現れる。

| 箇所 | 問題 |
| :--- | :--- |
| [src/vfs/op_statfs.c](../src/vfs/op_statfs.c) | `ext2fs_free_blocks_count(sb)` をそのまま返し、Linux `ext4_statfs`（非 root 向け `f_bavail`）のように `s_r_blocks_count`（root 予約ブロック）を控除しない。また `total_bytes` もメタデータオーバーヘッド（`s_overhead_clusters`）を含んだ生ブロック総数を返している |
| [src/disk/superblock_probe.c](../src/disk/superblock_probe.c) | 同様の `total_bytes` / `free_bytes` 計算が重複している（`inspect` と `statfs` で二重定義） |
| [src/overlay/overlay_vfs.c](../src/overlay/overlay_vfs.c) | `overlay_vfs_statfs()` が `free_bytes` だけを NTFS Upperdir の `GetDiskFreeSpaceExW` 空き容量で上書きし、`total_bytes` を Lower ext4 のまま残しているため、Upperdir 側の空きが大きい環境では **`free_bytes > total_bytes`** となる不整合（Windows Explorer での使用量・棒グラフ破綻）が起きる |

- **重要な設計上の注意（二重控除の禁止）**:
  - ext4 の内部ジャーナル（`EXT2_JOURNAL_INO`）はブロックビットマップ上で既に「使用済み」として割り当て済みであり、`ext2fs_free_blocks_count(sb)` には含まれていない。したがって **空きブロック数からジャーナルブロック数を差し引いてはならない**（差し引くと二重控除になる。Linux `df` で使用量に差異が出る主因は、主に `f_bavail = free - r_blocks` の root 予約控除と `s_overhead_clusters` による `f_blocks` 補正である）。
- **対応方針**:
  1. **Lower ext4 の単一統計ヘルパ化**: `ext4_vfs_lower_statfs()` と `superblock_probe.c` が共有する単一の計算ヘルパを用意し、RO / RW の `free_bytes` は root 予約ブロックを差し引いた利用可能容量（`free_blocks_count > r_blocks_count ? free_blocks_count - r_blocks_count : 0`、Linux `df` の `Available` 相当）とし、Linux `df` との仕様比較（`s_overhead_clusters` の扱い・Explorer が `Used = Total - Free` を表示する仕様との整合）を整理したうえで統一する。
  2. **Overlay `statfs` の `free <= total` 整合（Upper 空き容量の正確な維持）**: Overlay は実際には NTFS Upperdir へ書き込むため、Lower ext4 が満杯（空き 0）でも Upper に空きがあれば書込可能であり、逆に Lower に空きがあっても Upper が満杯なら `-ENOSPC` になる。そのため Lower の空きを返すのではなく、**`total_bytes` と `free_bytes` の整合（`0 <= free_bytes <= total_bytes`）を保つ計算式** へ是正する（例：Linux `overlayfs` に倣い Upper NTFS ボリュームの `total_upper` / `avail` を返す方式、または「Lower 使用量相当 ＋ Upper 空き容量」を `total_bytes` として `free_bytes = avail` を返す方式を比較決定し、`overlay status` でも内訳を確認可能にする）。
  3. **テスト**: `mkfs` 済みイメージおよび空き容量の少ない／大きい仮想フォルダを用いた `statfs` / `inspect --json` / Overlay `free_bytes <= total_bytes` の回帰テストを追加する。

### 9.2 `ro_compat` / `incompat` 機能ゲートの厳格化（無検証 RW マウントの解消）

[src/vfs/op_init.c](../src/vfs/op_init.c) のマウントゲートは、RO 側が `unsupported_incompat` のみ、RW 側が `encrypt` / `verity` / 外部ジャーナル / `unsupported_ro_compat` / `RO_COMPAT_READONLY` / `shared_blocks` のみを遮断している。一方 [ext2fs.h](../third_party/e2fsprogs/lib/ext2fs/ext2fs.h) の `EXT2_LIB_FEATURE_INCOMPAT_SUPP` / `EXT2_LIB_FEATURE_RO_COMPAT_SUPP` には **`bigalloc` / `quota` / `project` / `orphan_present` / `casefold` / `ea_inode` / `largedir`** 等も含まれるため、ZeroExt4 側で動作検証していない機能が **`unsupported_* == 0` のまま無検証で RW マウントを通過** している。

- **RW で通過する実害**: `--rw-std` / `--rw-fast` は非ジャーナル直接更新のため、`quota` / `project` 有効ボリュームでは quota 情報と実ブロック／inode 数が不整合になり、`orphan_present` では未回収 orphan により領域リークが生じ、`bigalloc`（`EXT2_CLUSTER_RATIO > 1`）ではクラスター単位アロケーションや `src/extent/`・`fsck-lite` のブロック前提が崩れる。また `incompat` の `casefold` / `ea_inode` も独自ルールを考慮せず RW 変更する危険がある。
- **対応方針（`v0.13.1`・安全側既定）**:
  1. **ZeroExt4 独自の検証済み feature マスクを導入**: 上流 `EXT2_LIB_FEATURE_*_SUPP` への丸投げをやめ、`AGENTS.md` §3 #4（安全ガードを既定で回避不可にする）に沿って、RW（`--rw-std` / `--rw-fast`）は検証済み feature のみ許可し、**未検証の `quota` / `project` / `orphan_present` / `bigalloc` / `casefold` / `ea_inode` 等は RW で `-ENOTSUP` 明示拒否する**（`--force-dirty` のような安易なバイパスフラグで未対応機能 RW を解禁しない。また `bigalloc` は RO Fast I/O / `fsck-lite` 側でもクラスター単位の整合検証が終わるまで RO 側の扱いも明示警告または制限対象とする）。恒久的な対応範囲は Phase 5A / 5B で決定する。
  2. **マスク二重定義の解消**: [src/disk/superblock_probe.c](../src/disk/superblock_probe.c) の ext4 判定（手書き `ro_compat` マスク `~(SPARSE_SUPER | LARGE_FILE | 0x0004)`）と各所の feature ビット検査を共通定数へ整理する。
  3. **MMP (`EXT4_FEATURE_INCOMPAT_MMP`) の診断品質改善**: [compat/include/config.h](../compat/include/config.h) に `CONFIG_MMP` が未定義のため `EXT4_LIB_INCOMPAT_MMP == 0` となり、現状は `unsupported_incompat` (`0x00000100`) として RO / RW とも `-ENOTSUP` 拒否される（挙動自体は安全側だが、メッセージがビット値表記のみで原因が分かりにくい）。`inspect` / `fsck-lite` / マウント拒否メッセージで「MMP (Multi-Mount Protection) が有効なため、Linux 側でアンマウントしてから開いてください」と個別理由を出す。
  4. **`mkfs.ext4 -O` 実 fixture 回帰テスト**: 現在の `zeroext4 mkfs`（[src/vfs/op_init.c](../src/vfs/op_init.c)）は `has_journal` / `bigalloc` / `quota` / `casefold` / `mmp` 等を生成しないため上記ガードがテストを通過していない。最小限のテスト用機能フラグ入りイメージ生成または fixture による回帰テストを CTest に追加する。

### 9.3 `zeroext4 version` / `--version` と版数情報の一元化

- [CMakeLists.txt](../CMakeLists.txt) の `project(ZeroExt4 C ...)` に `VERSION` を宣言し、生成ヘッダ（および Win32 `.rc` バージョンリソース）から単一のバージョン定数を供給する。
- [gui/ZeroExt4.Gui/ZeroExt4.Gui.csproj](../gui/ZeroExt4.Gui/ZeroExt4.Gui.csproj) の `<Version>`／アセンブリバージョンも同期対象に含め、[.github/workflows/release.yml](../.github/workflows/release.yml) でリリースタグ（`v*.*.*`）との不一致を検出できるようにする（§7.1 連携）。
- `zeroext4 version` / `--version` サブコマンド（`--json` 対応）を追加し、ZeroExt4 本体・同梱 `libext2fs`・WinFsp ランタイムのバージョンを表示できるようにする。

### 9.4 文書・版数・静的解析の陳腐化解消

- **[SECURITY.md](../SECURITY.md) の更新**: サポート対象バージョン表が `v0.12.x` / `<= v0.11.x` のままになっているため `v0.13.x` へ追従し、旧フラグ表記（`--overlay` 等）を現行 6 択体系へ合わせる。
- **[docs/testing.md](testing.md) の最新化**: GUI 自動テスト件数が `12 件` のまま（`70f809f` で `ActiveMountTelemetry_DeduplicationAndIcon` を追加し実体は **13 件**）、また §5 の手動検証手順に旧フラグ（`--rw` / `--rw --rw-fast-io` / `--overlay`）が残っているため現行仕様へ同期する（CTest は 7 スイート 60 関数で現状と一致済み）。
- **既知 `/analyze` 警告の整理**: [src/cli/main.c](../src/cli/main.c) やテストファイルに残っている既存の MSVC `/analyze` 警告（`C6262` 大容量スタックバッファ、`tests/` の `C6001` / `C6054` / `C28112` 等）の棚卸し・削減を進める。

---

## 10. 進捗管理の方針

roadmap はマイルストーンと設計上の安全境界を管理し、個別タスクの詳細管理・優先順位追跡は GitHub Issues を正として運用する。Phase 3.5（§9）および Phase 4（§7.3）の残課題は実装着手単位で Issue 化して追跡する。

