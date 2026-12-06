# Phase 4 対応案：配布パッケージング・エコシステム拡充

- **ステータス**: 設計完了 / 部分実装（7.2 の CLI 側 `src/disk/source_lock_probe.c`・`src/disk/wsl_probe.c` と `doctor` 統合、winget マニフェストテンプレートは実装済み。7.1 の配布パイプラインと GUI 統合は未実施）
- **対象ブランチ**: `feat/phase4-packaging-ecosystem`
- **対象ロードマップ**: [Phase 4（roadmap.md §7）](../../roadmap.md#7-phase-4配布パッケージングエコシステム拡充)
- **優先度**: 低〜中（ファイルシステム意味論・安全境界を変えない、配布と診断利便性のみのフェーズ）

本パックは [docs/roadmap.md](../../roadmap.md) §7 の Phase 4（7.1 パッケージ配布、7.2 WSL2 `ext4.vhdx` 連携）を、そのまま実装着手できる粒度の作業項目・設計・受け入れ条件に分解したものである。

## 構成

| 文書 | 内容 |
| :--- | :--- |
| [00-background.md](00-background.md) | 現行の配布形態・制約・Phase 4 で扱う範囲／扱わない範囲の棚卸し |
| [01-winget-manifest.md](01-winget-manifest.md) | `winget` マニフェスト設計案（ZIP 直接公開、WinFsp 依存宣言）とリリース成果物の再現性課題 |
| [02-dotnet-distribution.md](02-dotnet-distribution.md) | `SelfContained` / `PublishAot` / `ReadyToRun` 配布評価の測定プロトコルと判定基準 |
| [03-wsl2-precheck.md](03-wsl2-precheck.md) | `zeroext4 doctor` の WSL2 稼働中プリチェック（`ext4.vhdx` 二重アクセス衝突検出）の CLI / JSON / GUI 設計 |
| [04-rollout-and-acceptance.md](04-rollout-and-acceptance.md) | 実装順序、作業項目チェックリスト、受け入れ条件、検証コマンド、リスク |

設計で整理した winget マニフェスト 3 枚のテンプレート（`packaging/winget/`、`{{VERSION}}` / `{{SHA256}}` / `{{RELEASE_DATE}}`）は winget-pkgs 提出を見送り中のため未配置としている。02 には設計確定前の**事前実測値**（FD 1.0 MiB / SC 約 155 MiB・ZIP 約 70 MiB / FD-R2R）を記録している（確定版の実測値・判断は `../../reports/dotnet-distribution-evaluation.md` および ADR-0016 を参照）。

## 結論（要旨）

1. **winget は既存リリース ZIP をそのまま公開できる**（`InstallerType: zip` + `NestedInstallerType: portable` + `NestedInstallerFiles`）。Inno Setup / WiX によるインストーラ新規作成は必須ではない。ただし **ZIP のバイト列再現性**（`Compress-Archive` はファイルタイムスタンプを保存するため再ビルドで SHA256 が変わる）を解決しないと `InstallerSha256` と GitHub Asset が食い違い、winget の審査と更新が壊れる。こちらが 7.1 の本命作業となる。
2. **WinFsp 依存は `Dependencies.PackageDependencies`（`WinFsp.WinFsp` + `MinimumVersion`）で宣言できる**（winget manifest schema 1.12.0 で確認済み）。
3. **`PublishAot` は WPF と非互換**のため `ZeroExt4Gui.exe` には適用できない。現実的な選択肢は **`SelfContained`（RID `win-x64`）± `PublishReadyToRun`** であり、サイズ・起動時間の実測トレードオフをレポート化して方針を確定する。
4. **WSL2 プリチェックは「稼働中ディストロ列挙」だけでなく「VHDX の共有オープンテスト」を主検出にする**。`wsl --list --running` だけでは「WSL2 は稼働しているが対象 VHDX は無関係」という誤検知を防げない。共有違反（`ERROR_SHARING_VIOLATION`）は非破壊・読み取り専用で二重アクセスを確定検出できる。
5. Phase 4 は [AGENTS.md の安全不変条件](../../../AGENTS.md)（Direct Extent I/O の RO Lower 限定、パーティション範囲クランプ、dirty journal の RW 阻止、GPLv2 分離境界）に**一切触れない**。変更してよいのは配布パイプライン、CLI 診断出力（後方互換な追加キー）、GUI 表示、ドキュメントのみ。
