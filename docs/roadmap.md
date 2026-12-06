# ロードマップ

本書は **ZeroExt4**（`v0.14.0` 時点：`zeroext4.exe` ユーザー空間ドライバ／CLI ＆ `ZeroExt4Gui.exe` デスクトップアプリ）の完了済みマイルストーンと、今後の安全強化・運用性向上・ext4 互換性拡充のロードマップを管理するものである。詳細な変更履歴は [CHANGELOG.md](../CHANGELOG.md) を参照されたい。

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
| `v0.13.1` | 2026-12-05 | **Phase 3.5 完了**＋GUI／ボリュームラベル改善：GUI ライブ読取／書込時系列スパークライン・累計書込表示・重複アンマウントボタン整理・マルチ解像度 `ZE` タスクバーアイコン、空ボリュームラベル既定 `ZeroExt4`、`ext4_compute_space_from_counts()` 統一＆Overlay `statfs` 修正、RW 検証済み Feature マスク厳格化＆MMP 個別診断、`zeroext4 version`／CMake・RC・csproj 版数一元化＆`release.yml` タグ検証、`cmd_cat` `C6262` 解消（CTest 7 スイート 62 関数・GUI 13 テスト） |
| `v0.13.2` | 2026-12-06 | リリース整合メンテナンス：`v0.13.1` 変更を含む `CHANGELOG.md`・ロードマップ・利用／開発／詳細設計ガイド・`README`・Issue テンプレートの全面同期、統一版数 `0.13.2` への更新および `test_cli_version_command` の `ZEROEXT4_VERSION_STRING` 動的参照化 |
| `v0.13.3` | 2026-12-06 | バグ修正＆内部整理：`bigalloc` ボリューム時の `mount_advice.rw_reason` 未設定バグ修正＆回帰テスト強化、`src/overlay/overlay_internal.h` 新設による Overlay 共通ヘルパ統合とヒープ／深度上限／NTFS Reparse Point 非再帰ガード付き `overlay_delete_tree_w()` 強化、`overlay_build_lower_identity_from_ctx()` 共通化、およびマーカー・CLI・`op_write.c` の局所クリーンアップ |
| `v0.14.0` | 2026-12-06 | **Phase 4 コア完了**：WSL2 / ソース排他ロック事前診断（`source_lock_probe` / `wsl_probe` / `doctor --wsl-precheck` / GUI `.vhd`・`.vhdx` マウント前確認ダイアログ）、決定的 ZIP 生成（`scripts/package_release.ps1`）＋CI 再現性チェック、`.NET` 配布形態実測評価（`scripts/evaluate_dotnet_distribution.ps1` / [評価レポート](reports/dotnet-distribution-evaluation.md) / [ADR-0016](adr/0016-gui-distribution-model.md)）と Self-Contained 標準 ZIP + `-fd` 軽量 ZIP の併存リリース（CTest 7 スイート 66 関数・GUI 14 テスト） |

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
| **Phase 3.5**<br>（`v0.13.1`） | **正確性・安全性の是正（[詳細 §9](#9-phase-35正確性安全性の是正v0131完了)）** | 空き容量（Linux `df` 整合 & Overlay 一貫性）、`ro_compat`/`incompat` 機能ガード強化、`zeroext4 version`／版数一元化、文書・テスト整合、`cmd_cat` `/analyze` 警告解消 | **完了** |
| **Phase 4**<br>（一部完了） | **配布パッケージング・エコシステム拡充** | 決定的 ZIP スクリプト、`.NET` Self-Contained 実測評価＆`ADR-0016`、WSL2／排他ロックプリチェック（CLI＋GUI）（[§7](#7-phase-4配布パッケージングエコシステム拡充)） | **完了（方針確定・主実装済）**<br>残課題は §7.3 |
| **Phase 5A**<br>（高） | **RW 整合性・検証基準の明確化** | `--rw-std` / `--rw-fast` の `s_state` クリーン／ダーティ管理・JBD2 方針 ADR 化、`--rw-fast` 昇格基準定義、Overlay 実マウント `winfsp-tests` 拡張（[§8.1](#81-phase-5a--rw-整合性検証基準の明確化高)） | **高** |
| **Phase 5B**<br>（中期） | **POSIX 互換境界の明確化** | ハードリンク・`xattr` / EA・`PersistentAcls`・`casefold` 等の未対応機能を `docs/requirements.md` 非目標明記または `ADR-0017` 以降で境界定義（`ADR-0016` は GUI 配布モデルに充当） | **中** |
| **Phase 5C**<br>（中期） | **WinFsp 拡張コールバック・変更通知** | アクティブ変更通知 (`FspFileSystemNotify*`) 検討、`GetStreamInfo` / `Control` / `CreateEx` / `GetEa` 等未登録コールバックおよび `reparse*` 再評価の整理 | **中** |

> [!NOTE]
> **章立ての順序について**: 既存の設計文書・ADR からの章番号参照（`§7` = Phase 4、`§8.2` = Phase 5B 等）を維持するため、完了済みのホットフィックス群 **Phase 3.5（`v0.13.1`・完了）は末尾の [§9](#9-phase-35正確性安全性の是正v0131完了) に配置** している（次の優先課題は **Phase 5A / Phase 4**）。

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

> 対応案（設計パック）を [docs/design/phase4-packaging/](design/phase4-packaging/README.md) に作成した（`v0.14.0` でコア項目を完了・`main` へ統合済み）。以下は本フェーズの実施項目と進捗である。

### 7.1 パッケージ配布 (`winget` / ポータブル ZIP / 自己完結ビルド)

- [x] 設計: [01-winget-manifest.md](design/phase4-packaging/01-winget-manifest.md) — winget manifest schema 1.12.0 を実スキーマから検証し、`InstallerType: zip` + `NestedInstallerType: portable` + `PortableCommandAlias: zeroext4` と `PackageDependencies: WinFsp.WinFsp` の方針を確認（実際の `winget-pkgs` PR 提出は将来フェーズで実施）
- [x] 設計: [02-dotnet-distribution.md](design/phase4-packaging/02-dotnet-distribution.md) — `PublishAot` は WPF と非互換のため**不採用**（`Microsoft.DotNet.ILCompiler` が WPF プロジェクトで解決不可）
- [x] `scripts/package_release.ps1` — 決定的 ZIP（固定タイムスタンプ `1980-01-01T00:00:00Z`・Ordinal ソート・DEFLATE Optimal・`.pdb`/テスト成果物除外）+ `<zip>.sha256` へ [.github/workflows/release.yml](../.github/workflows/release.yml) の `Compress-Archive` を置き換え、再現性チェックを CI に追加
- [x] `scripts/evaluate_dotnet_distribution.ps1` + `build_gui.ps1 -SelfContained` + [`.NET` GUI 配布形態評価レポート](reports/dotnet-distribution-evaluation.md)（FD `0.70 MiB` / FD-R2R `0.84 MiB` / SC `70.95 MiB` / SC-R2R `71.09 MiB`、実起動 `SC 781 ms` vs `FD 889 ms` = `0.88x` でゲート通過）
- [x] 配布形態の決定を [ADR-0016](adr/0016-gui-distribution-model.md)「GUI 配布形態（`SelfContained` 標準同梱 + Framework-Dependent 軽量版 `-fd` 併存、`PublishAot` 不採用）」として確定し、`release.yml` / ガイド / `README` へ反映

### 7.2 WSL2 `ext4.vhdx`・Overlay 運用ワークフロー強化

- [x] 設計: [03-wsl2-precheck.md](design/phase4-packaging/03-wsl2-precheck.md) — 主検出は共有違反を伴う非破壊オープンテスト（`src/disk/source_lock_probe.c`、`FREE` / `BUSY` / `DENIED` / `UNKNOWN`）、`wsl --list --running --quiet`（`src/disk/wsl_probe.c`、`CreateProcessW` + 3 s タイムアウト）を補助情報として `doctor` JSON の `wsl` オブジェクトに集約
- [x] `src/disk/source_lock_probe.c` / `src/disk/wsl_probe.c` 実装と `cmd_doctor()` 統合（`--wsl-precheck` / `--no-wsl-precheck`、`BUSY` は `overall_status: error` / `can_mount_drive: false`）
- [x] CTest 4 関数追加（`tests/test_partition_and_probe.c`、7 スイート 62 → 66 関数）
- [x] GUI 統合（`DoctorResponse.Wsl`、`MainViewModel.FormatDoctorSummary`、`.vhd`/`.vhdx` マウント前の衝突確認ダイアログ、`Str_DoctorWsl*` en/ja、GUI テスト `Phase4_DoctorWslParsingAndSummary` 含む 14 件）
- [x] `docs/guides/usage.md` §3.5「停止済み WSL2 `ext4.vhdx` の安全な参照（`doctor` プリチェック）」を追加（[overview.md](overview.md) §3.6 と接続）、`docs/requirements.md`（`REQ-F-012`）/ `docs/testing.md` / `docs/README.md` の件数同期

### 7.3 Phase 4 の残課題と進め方

`main` には §4.2 の `zeroext4 doctor` および §9.3 のバージョン管理一元化・`zeroext4 version`・`release.yml` タグ一致検証が実装済みである。設計 pack（[04-rollout-and-acceptance.md](design/phase4-packaging/04-rollout-and-acceptance.md)）の未達・後回し項目は以下の通り整理する：

| # | 残課題 | 依存・備考 |
| :--- | :--- | :--- |
| 1 | GUI 診断 UI の構造化表示（`doctor` / `fsck-lite` JSON の詳細構造化ビューア・i18n 強化） | 現在は `DoctorSummary` のテキスト表示のみ。`MainWindow.xaml` / `MainViewModel.cs` を更新 |
| 2 | `overlay export` 向け Linux 側差分適用スクリプト（`.wh.*` / opaque 対応、`--dry-run` 付き）の検証・同梱 | §7.2 の Overlay 運用拡張 |
| 3 | `winget-pkgs` 向けマニフェスト生成（`scripts/render_winget_manifest.ps1`）と公式リポジトリへの PR 提出 | 一般配布開始時に実施（設計は `01-winget-manifest.md` で確定済み） |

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

> **ADR 番号の充当状況**: `ADR-0016` は Phase 4 の GUI 配布モデル（[ADR-0016](adr/0016-gui-distribution-model.md)）に充当済みのため、本 Phase の POSIX 互換境界 ADR は **`ADR-0017` 以降**とする（[ADR-0015](adr/0015-extent-resolution-single-layer-and-fast-io-options.md) が `ADR-0016` 以降への繰り下げを記録済み）。

| 機能 | 現状 | 今後の方針 |
| :--- | :--- | :--- |
| ハードリンク | `i_links_count` の参照・デクリメントのみ実装（新規リンク作成経路なし） | [要件定義書](requirements.md) で非目標と明記するか、対応する場合は `ADR-0017` 以降で境界を定義 |
| `xattr` / EA | `libext2fs` の `ext_attr.c` はリンク済みだが WinFsp `GetEa`/`SetEa` および `user.*` 読取 API 未実装 | コンテナイメージ・SELinux/ACL 付きボリューム閲覧以外の対応要否を整理 |
| UID/GID・ACL | `PersistentAcls = 0`・既定 SD 返却（`v0.11.0` で `--uid`/`--gid`/`--inherit-owner`/`--fmode`/`--dmode` を追加済み） | Windows 側からの動的 `chown`/`chmod`/ACL 変更をスコープ外とするか検討 |
| `bigalloc` / `casefold` / `quota` / `project` / `ea_inode` / `largedir` | **`v0.13.1`（§9.2）で安全側是正を実装済み**: ZeroExt4 検証済み RW マスクにより直接 RW（`--rw-std` / `--rw-fast`）は `-ENOTSUP` で明示拒否、`bigalloc` は RO/Overlay 時も明示警告、MMP は RO/RW 双方で個別診断付き `-ENOTSUP` を返却 | 恒久方針（「明示拒否 / RO のみ制限付き許可 / 完全対応」の 3 段階区分）を `ADR-0017` 以降で確定し、必要に応じて実 `mkfs.ext4 -O` fixture で継続検証 |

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

## 9. Phase 3.5：正確性・安全性の是正（`v0.13.1`、完了）

Phase 4（配布チャネル拡大）より前に、容量表示・機能マウントガード・バージョン管理・検証ドキュメントの正確性を固めるためのホットフィックス群として `v0.13.1` で実装完了（**CLI / VFS の破壊的変更なし**）。

### 9.1 空き容量レポートの正確化（Linux `df` 整合 & Overlay 一貫性）（完了）

Windows Explorer の容量表示は `src/driver/winfsp_driver.c` の `FspGetVolumeInfo` が `ext4_vfs_statfs()` の結果をそのまま渡すため、`statfs` 層の計算不整合がそのまま UI に現れていた問題を是正した：

- **単一計算ヘルパ `ext4_compute_space_from_counts()` の導入**: [src/disk/superblock_probe.h](../src/disk/superblock_probe.h) / [src/disk/superblock_probe.c](../src/disk/superblock_probe.c) と [src/vfs/op_statfs.c](../src/vfs/op_statfs.c) で共有し、`s_overhead_clusters` を控除した総ブロック数と `s_r_blocks_count`（root 予約ブロック）を差し引いた利用可能容量を算出するように統一した（ジャーナルブロックはビットマップ上すでに使用済みのため二重控除しない）。
- **Overlay `statfs` の `0 <= free_bytes <= total_bytes` 整合**: [src/overlay/overlay_vfs.c](../src/overlay/overlay_vfs.c) の `overlay_vfs_statfs()` で、Lower ext4 の使用量（`lower_used`）に NTFS Upperdir の利用可能容量 `avail` を加えて `total_bytes = lower_used + avail`、`free_bytes = avail` を返す方式へ是正し、`free_bytes > total_bytes` の破綻を解消した。
- **回帰テスト**: [tests/test_partition_and_probe.c](../tests/test_partition_and_probe.c)（`test_space_calculation_and_rw_feature_gates`）および [tests/test_extent_and_overlay.c](../tests/test_extent_and_overlay.c) に `statfs`/`probe` 一致と `free_bytes <= total_bytes` の検証を追加した。

### 9.2 `ro_compat` / `incompat` 機能ゲートの厳格化（完了）

上流 `EXT2_LIB_FEATURE_INCOMPAT_SUPP` / `EXT2_LIB_FEATURE_RO_COMPAT_SUPP` への全面依存を解消し、[src/disk/superblock_probe.c](../src/disk/superblock_probe.c) と [src/vfs/op_init.c](../src/vfs/op_init.c) に ZeroExt4 独自の安全ゲートを実装した：

- **ZeroExt4 検証済み RW マスクの導入**: `ext4_probe_rw_unsupported_incompat()` / `ext4_probe_rw_unsupported_ro_compat()` により、`bigalloc` / `quota` / `project` / `orphan_present` / `casefold` / `ea_inode` / `largedir` など未検証機能を含むボリュームの直接 RW マウント（`--rw-std` / `--rw-fast`）を `-ENOTSUP` でブロックする（`EXT3_FEATURE_INCOMPAT_RECOVER` は既存の Dirty Journal ガード `-EROFS` / `--ro-fallback` / `--force-dirty` で制御し、`bigalloc` は RO / Overlay 時にも明示警告を出す）。恒久対応区分は Phase 5A / 5B で確定する。
- **定数整理と MMP 個別診断**: `superblock_probe.c` のマジックナンバー `0x0004U` を `EXT4_FEATURE_RO_COMPAT_BTREE_DIR_LEGACY` 定数へ置き換え、`EXT4_FEATURE_INCOMPAT_MMP` 検出時は RO / RW とも `-ENOTSUP` のうえで明示的な MMP 案内メッセージを返すよう改善した。
- **回帰テスト**: `test_space_calculation_and_rw_feature_gates` に `bigalloc`/`quota`/`project`/`orphan_present`/`casefold`/`ea_inode`/`largedir` の RW 拒否および MMP の RO/RW 個別診断テストを追加した。

### 9.3 `zeroext4 version` / `--version` と版数情報の一元化（完了）

- [CMakeLists.txt](../CMakeLists.txt) の `project(ZeroExt4 VERSION ... LANGUAGES C)` から [zeroext4_version.h.in](../src/common/zeroext4_version.h.in) および Win32 リソース [zeroext4.rc.in](../src/cli/zeroext4.rc.in) を自動生成し、CLI と [ZeroExt4.Gui.csproj](../gui/ZeroExt4.Gui/ZeroExt4.Gui.csproj) の版数定義を統一した。
- `zeroext4 version [--json]` / `--version` / `-v` および `doctor` 出力でのバージョン表示（`test_cli_version_command` で検証）、ならびに [.github/workflows/release.yml](../.github/workflows/release.yml) のタグ名と CMake / `.csproj` バージョン一致検証を実装した。

### 9.4 文書・版数・静的解析の整理（完了）

- [SECURITY.md](../SECURITY.md)・[docs/testing.md](testing.md)・[docs/README.md](README.md)・[AGENTS.md](../AGENTS.md) および関連ドキュメントを `v0.13.x` 準拠（CTest 7 スイート 62 関数・GUI 13 テスト）へ更新した（`v0.13.2` で `CHANGELOG.md`・`README`・利用/開発/詳細設計ガイド等も全面同期）。
- [src/cli/main.c](../src/cli/main.c) の `cmd_cat` 64 KB スタックバッファをヒープ確保へ変更し、MSVC `/analyze` における `src/` 配下の警告（`C6262`）を 0 件にした（`tests/` 側の既存テストコード警告は引き続き段階的に整理対象）。

---

## 10. 進捗管理の方針

roadmap はマイルストーンと設計上の安全境界を管理し、個別タスクの詳細管理・優先順位追跡は GitHub Issues を正として運用する。Phase 4（§7.3）および Phase 5（§8）の残課題は実装着手単位で Issue 化して追跡する。

