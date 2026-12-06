# .NET GUI 配布形態評価レポート (`ZeroExt4Gui.exe`)

- **測定日**: 2026-12-06
- **対象**: `gui/ZeroExt4.Gui/ZeroExt4.Gui.csproj`（`.NET 10` WPF、NuGet 外部依存ゼロ、`zeroext4.exe` 同梱）
- **実行スクリプト**: [scripts/evaluate_dotnet_distribution.ps1](../../scripts/evaluate_dotnet_distribution.ps1)（ZIP 化は [scripts/package_release.ps1](../../scripts/package_release.ps1) 使用）
- **測定環境**: `AMD Ryzen 5 5600G with Radeon Graphics` / `Microsoft Windows 11 Pro` / `.NET SDK 10.0.404`
- **関連 ADR**: [ADR-0016](../adr/0016-gui-distribution-model.md) / [02-dotnet-distribution.md](../design/phase4-packaging/02-dotnet-distribution.md)

---

## 1. 実測結果（FD / FD-R2R / SC / SC-R2R）

各構成とも `-p:DebugType=none` で `.pdb` を除外し、`zeroext4.exe` および同梱ドキュメント一式を含めた決定的 ZIP で計測した。

| 構成 | ファイル数<br><sub>(配布dir / ZIP)</sub> | 非圧縮合計サイズ | 決定的 ZIP サイズ | `--self-test` | WinFsp 解決<br><sub>(`doctor --json`)</sub> | GUI 実起動<br><sub>(`MainWindowHandle != 0`)</sub> | FD 比 |
| :--- | :---: | ---: | ---: | :---: | :---: | ---: | :---: |
| **`FD`**（フレームワーク依存・従来既定） | `5` / `10` | `1,251,764 B` (`1.19 MiB`) | **`732,089 B` (`0.70 MiB`)** | `1,045 ms` / PASS | OK (`true`) | `889 ms` | `1.00x` |
| **`FD-R2R`**（フレームワーク依存 + R2R） | `5` / `10` | `1,562,602 B` (`1.49 MiB`) | `880,432 B` (`0.84 MiB`) | `1,030 ms` / PASS | OK (`true`) | `755 ms` | `0.85x` |
| **`SC`**（**Self-Contained**, `win-x64`） | `473` / `478` | `180,590,129 B` (`172.22 MiB`) | **`74,393,063 B` (`70.95 MiB`)** | `1,036 ms` / PASS | OK (`true`) | **`781 ms`** | **`0.88x`** |
| **`SC-R2R`**（Self-Contained + R2R） | `473` / `478` | `180,902,449 B` (`172.52 MiB`) | `74,542,237 B` (`71.09 MiB`) | `1,038 ms` / PASS | OK (`true`) | `814 ms` | `0.92x` |

> [!NOTE]
> **`PublishAot`（Native AOT）の非互換**: WPF（XAML / COM 相互運用 / 動的 JIT 前提）は .NET Native AOT の対象外であり、`Microsoft.DotNet.ILCompiler` は WPF プロジェクトで解決不可のため本評価マトリクスから除外した（`zeroext4.exe` 本体は既に C11 ネイティブバイナリ）。

---

## 2. ゲート判定（[02-dotnet-distribution.md](../design/phase4-packaging/02-dotnet-distribution.md) §3.3 基準）

1. **ZIP サイズ上限（`<= 120 MiB`）**:
   - `SC`: `70.95 MiB`（**合格**、上限に対し約 `49 MiB` の余裕）
   - `SC-R2R`: `71.09 MiB`（**合格**）
2. **実起動時間上限（FD 比 `<= 1.5x`）**:
   - `SC`: `781 ms` vs `FD` `889 ms`（**`0.88x`、むしろ高速化・合格**）
   - `SC-R2R`: `814 ms`（**`0.92x`、合格**）
3. **`--self-test` ＆ WinFsp 動的解決**:
   - 全 4 構成とも `--self-test` が exit `0`、`zeroext4 doctor --json` で `winfsp.available == true` を確認（**全合格**）。

---

## 3. 結論

- `SC` は `SC-R2R` と比べビルド時の Crossgen2 ツールチェイン取得が不要で、ZIP サイズも `0.14 MiB` 小さく（`70.95 MiB`）、初回ウィンドウ起動も `781 ms` と同等以上であったため、追加ランタイム不要の標準配布パッケージとして **`SC`（`SelfContained=true`, `PublishReadyToRun=false`）** を採用する。
- 一方、`FD` 版は **`0.70 MiB`** と約 1/100 のサイズであるため、`.NET 10 Desktop Runtime` 導入済み環境向けに **`ZeroExt4-<tag>-win-x64-fd.zip`** として GitHub Releases に併存させる（決定記録: [ADR-0016](../adr/0016-gui-distribution-model.md)）。
