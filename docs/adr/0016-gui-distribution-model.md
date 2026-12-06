# ADR-0016: GUI 配布形態（Self-Contained 標準同梱 + FD 軽量版併存）の選択

- **ステータス**: Accepted
- **日付**: 2026-12-06
- **関連文書**: [.NET GUI 配布形態評価レポート](../reports/dotnet-distribution-evaluation.md), [02-dotnet-distribution.md](../design/phase4-packaging/02-dotnet-distribution.md), [ADR-0002](0002-standalone-project-boundary.md), [開発・ビルド・保守ガイド §1.3](../guides/development.md#13-バージョン管理とリリースタグ整合)

## 1. 背景と課題 (Context)

`ZeroExt4Gui.exe`（[ZeroExt4.Gui.csproj](../../gui/ZeroExt4.Gui/ZeroExt4.Gui.csproj)）は `.NET 10` WPF アプリであり、従来はフレームワーク依存（Framework-Dependent: `FD`）としてのみリリース ZIP（`ZeroExt4-<tag>-win-x64.zip`）を生成していた。そのため ZIP サイズは約 `0.70 MiB` と非常に軽量な反面、**`.NET 10 Desktop Runtime` が未導入の Windows 環境では起動自体に失敗する** という課題があった。

一方、`ZeroExt4` のリポジトリ開発時ビルド（`scripts/build_and_test.ps1`）では、ローカル開発ループの高速性・オフライン復元性を保つため、既定ビルド設定は軽量なまま維持したい。

## 2. 検討した選択肢 (Alternatives Considered)

1. **案 A: フレームワーク依存 (`FD`) のみ継続**
   - メリット: ZIP 約 `0.70 MiB`、ビルド高速。
   - デメリット: `.NET 10 Desktop Runtime` 未導入のエンドユーザー環境で `ZeroExt4Gui.exe` が即起動できない。
2. **案 B: `PublishAot` (Native AOT) 化**
   - **不採用**: WPF は XAML / COM 相互運用 / 動的 JIT に依存しており、`.NET` Native AOT と非互換（`Microsoft.DotNet.ILCompiler` が WPF プロジェクトで解決不可）。CLI 本体（`zeroext4.exe`）はすでに C11 ネイティブバイナリである。
3. **案 C: `SelfContained` (`win-x64`) を標準リリース ZIP とし、`FD` を `-fd` 軽量版として併存させる（採用）**
   - 実測評価（[評価レポート](../reports/dotnet-distribution-evaluation.md)）にて、`SC` は ZIP **`70.95 MiB`**（上限 `120 MiB` ゲート合格）、実ウィンドウ起動 **`781 ms`**（FD `889 ms` 比 `0.88x`）、`--self-test` exit `0`・WinFsp 解決 OK を達成。
   - `SC-R2R`（`71.09 MiB` / `814 ms`）との差は軽微かつ `SC` の方が Crossgen2 依存なしでシンプルに構成できるため、`SC`（`PublishReadyToRun=false`）を採用する。

## 3. 決定 (Decision)

1. **`ZeroExt4.Gui.csproj` の既定ビルド設定**: `<SelfContained>` および `<PublishReadyToRun>` の既定値は `false` とし、開発時ビルド（`scripts/build_and_test.ps1` / `scripts/build_gui.ps1`）の高速性・既存テスト挙動を不変に保つ。
2. **`PublishAot` は不採用**: WPF 継続を前提に AOT 化は行わない（GUI フレームワーク刷新を行わない限り再検討しない）。
3. **リリース成果物の標準構成（[.github/workflows/release.yml](../../.github/workflows/release.yml)）**:
   - 標準 ZIP **`ZeroExt4-<tag>-win-x64.zip`**: `scripts/build_gui.ps1 -SelfContained` で生成した **Self-Contained (`win-x64`) 版** を格納する（`.NET 10 Desktop Runtime` 未導入の Windows 10/11 環境でも展開即起動可能）。
   - 軽量 ZIP **`ZeroExt4-<tag>-win-x64-fd.zip`**: 既に `.NET 10 Desktop Runtime` を導入済みの環境・CI 利用者向けに **Framework-Dependent (`FD`) 版**（約 `0.7 MiB`）を併せて公開する。
4. **決定論的パッケージング（[scripts/package_release.ps1](../../scripts/package_release.ps1)）**: タイムスタンプ固定 (`1980-01-01T00:00:00Z`)・Ordinal パス順・`.pdb`/テスト成果物除外・SHA-256 出力を標準化し、CI 上で再現性チェックを行う。

## 4. 結果と影響 (Consequences)

- エンドユーザーは **WinFsp ランタイム** さえ導入すれば、`.NET 10` の事前インストールなしにリリース ZIP からそのまま `ZeroExt4Gui.exe` を起動できるようになる。
- GPLv2 の分離境界（`ADR-0002`：GUI は `zeroext4.exe` を CLI サブプロセス＋JSON/Named Event IPC 経由で起動しネイティブリンクしない）には影響しない。
- 標準 ZIP サイズは約 `0.7 MiB` → 約 `71 MiB` へ増加するため、軽量版が必要なユーザー向けに `-fd.zip` と案内ドキュメントを整備する。
