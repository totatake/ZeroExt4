# 詳細設計ドキュメント

本ディレクトリは **ZeroExt4** の内部モジュール設計・データ構造・WinFsp インターフェースおよびサブシステム設計パックを集約します。

## 設計ドキュメント一覧

| ドキュメント | 対象・概要 |
| :--- | :--- |
| [詳細設計書](detailed-design.md) | 全体コンポーネント設計、CMake 構成、互換レイヤー (`compat/`)、`win32_io`、ディスク検査、VFS (`op_*`)、Direct Extent / Overlay、WinFsp インターフェース |
| [Phase 4 配布パッケージング設計パック](phase4-packaging/README.md) | winget マニフェスト（`zip` + `portable`、WinFsp 依存宣言）、決定的 ZIP 生成、.NET 配布形態評価（`SelfContained` / `PublishAot`）、停止済み WSL2 `ext4.vhdx` の衝突事前検査 |

> 大規模な新サブシステムや機能追加を行う際は、`docs/design/<feature>/` 配下に設計パック（`README.md`, `00-background.md`..`04-*.md`。結果記録なら `04-results.md`、実施計画なら `04-rollout-and-acceptance.md`）を追加して本ファイルからリンクしてください。
