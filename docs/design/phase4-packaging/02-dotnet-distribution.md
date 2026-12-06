# 02. .NET 配布形態の評価（Phase 4-7.1 / `SelfContained`・`PublishAot`）

## 1. 現状

[gui/ZeroExt4.Gui/ZeroExt4.Gui.csproj](../../../gui/ZeroExt4.Gui/ZeroExt4.Gui.csproj) は `net10.0-windows` + `UseWPF` + `UseWindowsForms`、NuGet 依存ゼロ、**フレームワーク依存**配布。

`build/gui` の実測（Release、本机 .NET SDK 10.0.404）:

| ファイル | サイズ |
| :--- | ---: |
| `zeroext4.exe` | 464,384 B |
| `ZeroExt4Gui.dll` | 335,360 B |
| `ZeroExt4Gui.exe` | 162,816 B |
| `ZeroExt4Gui.pdb` | 92,420 B |
| `ZeroExt4Gui.runtimeconfig.json` / `.deps.json` | 1,046 B |
| **合計** | **1,055,926 B（約 1.0 MiB）** |

→ 現行 ZIP は非常に小さいが、**`.NET 10 Desktop Runtime` が未導入の端末では GUI が起動しない**。

## 1.1 事前測定（本机・暫定値 / .NET SDK 10.0.404、`-p:DebugType=none`）

設計確定前に 3 構成を実測した。数値は **参考値**（単一マシン、1 回目以外は OS ファイルキャッシュが温まっている）であり、正式値は §3 のプロトコルで CI と本机で再測定する。

| 構成 | 成果物 | 合計サイズ | ZIP（Optimal） | `--self-test` 1 回目 | 2 回目 | exit |
| :--- | ---: | ---: | ---: | ---: | ---: | :--- |
| FD（現行） | 5 | 1,055,926 B（約 1.0 MiB） | 490,356 B | 64 ms | 3 ms | 0 |
| FD-R2R | 4 | 794,600 B | 未測定 | 84 ms | 2 ms | 0 |
| SC | 251 | 161,993,535 B（約 155 MiB） | 73,857,643 B（約 70.4 MiB） | 62 ms | 3 ms | 0 |
| SC-R2R | — | 未測定 | 未測定 | 未測定 | 未測定 | — |

観測された事実:

- **SC の ZIP は約 70 MiB**（`Compress-Archive` Optimal、251 ファイル）。§3.3 の 120 MiB ゲートは本机では通過する。
- **`--self-test` 経由の起動時間では FD / SC / FD-R2R に有意差が出ない**（60 ms 台、2 回目以降は 3 ms 以下）。`--self-test` は headless で完結し WPF ウィンドウ生成・XAML パースを通らないため、**R2R の効果を検知できない**。→ §3.2 のコールドスタート測定は `--self-test` を**終了条件の検証**に限定し、起動時間は GUI 実起動（ウィンドウ表示完了まで）で測定する必要がある。
- FD-R2R は `ZeroExt4Gui.dll` が 335,360 B → 630,784 B に増加（R2R 事前コンパイル）。合計が FD より小さいのは `.pdb` 非同梱のためであり、R2R 自体はサイズ増。
- SC の `ZeroExt4Gui.exe` は 162,816 B（apphost は同一）で、ランタイムは DLL 群（251 ファイル）として同梱される。

## 2. 各配布形態の技術的成立性

| 形態 | 成立性 | 内容 |
| :--- | :--- | :--- |
| フレームワーク依存（現行） | ◎ | 最小。ランタイム導入が前提 |
| `SelfContained`（`-r win-x64 --self-contained true`） | ◎ | .NET 10 + Windows Desktop 共有ライブラリを同梱。追加依存なしで起動。実測で 251 ファイル / 約 155 MiB（ZIP 約 70 MiB） |
| `PublishReadyToRun`（`-p:PublishReadyToRun=true`） | ◎（`SelfContained` と併用が定石） | JIT 初回コンパイルを省き GUI 起動を短縮。メイン DLL が約 1.9 倍（335 KB → 631 KB）。`--self-test` では効果を観測できない（§1.1） |
| `PublishAot`（Native AOT） | **×（WPF と非互換）** | WPF は XAML / COM 相互運用 / JIT 依存のため Native AOT 対象外。`Microsoft.DotNet.ILCompiler` を WPF プロジェクトで解決しようとしても AOT 対応パッケージが提供されない。`ZeroExt4Gui` には適用不可 |
| CLI 単体の `PublishAot` | 対象外 | `zeroext4.exe` は C11 ネイティブであり .NET 製ではない（AOT の議論対象にならない） |

**本フェーズの結論（事前判断）**: 評価対象は **`SelfContained`（± `PublishReadyToRun`）** に限定し、`PublishAot` は「WPF 非互換のため不採用」を評価結果として記録する。Aot を将来検討するのは GUI を WinForms/WinUI 等へ置き換える場合に限られ、Phase 4 のスコープ外。

## 3. 測定プロトコル（`scripts/evaluate_dotnet_distribution.ps1` を新規追加）

### 3.1 測定マトリクス

| 構成 | パラメータ |
| :--- | :--- |
| FD（現行） | `dotnet publish -c Release` |
| SC | `dotnet publish -c Release -r win-x64 --self-contained true` |
| SC-R2R | `dotnet publish -c Release -r win-x64 --self-contained true -p:PublishReadyToRun=true` |
| FD-R2R | `dotnet publish -c Release -r win-x64 --self-contained false -p:PublishReadyToRun=true` |

共通: `-p:DebugType=none`（`.pdb` を同梱しない = 配布サイズの実値に寄せる）、`-p:PublishSingleFile=false`（Phase 4 では単一ファイル化は評価外。単一ファイル化は展開一時ファイルを伴い WinFsp DLL 探索と相性が悪いため別途検討）。

### 3.2 測定項目

| 項目 | 測定方法 |
| :--- | :--- |
| 成果物サイズ | publish 出力ディレクトリの合計バイト数（`.pdb` 除外）と、`release.yml` と同じ決定的 ZIP 生成後の ZIP サイズ |
| コールドスタート | **GUI 実起動**（`ZeroExt4Gui.exe` を起動し、メインウィンドウが表示されるまでを計測して閉じる）。初回（OS ファイルキャッシュ未温）と 2 回目（温）で各 3 回計測し中央値。表示完了の検知は `MainWindowHandle` が非 0 になるまでのポーリング（上限 30 s）。**`--self-test` は headless のため起動時間測定には使えない**（§1.1 で FD/SC 差なし） |
| 起動失敗検知 | 各構成で `ZeroExt4Gui.exe --self-test` の exit code が 0 であること（非 0 ならその構成は不合格） |
| 外部ランタイム非依存の証明 | SC 構成の成果物を、`DOTNET_ROOT` を未定義にした状態（または .NET Desktop Runtime を持たないテスト VM）で起動できること。CI 上では `dotnet` 非経由の直接実行で代用 |
| WinFsp 動的ローダ | 各構成の出力先ディレクトリで `zeroext4 doctor --json` を実行し `winfsp.available == true` かつ `dll_path` が解決されること（配布形態変更で壊れやすい箇所） |

### 3.3 出力

- 集計は `docs/reports/dotnet-distribution-evaluation.md`（新規、[docs/reports/README.md](../../reports/README.md) の表に追加）に記載。
- 表形式: 構成 × (合計サイズ / ZIP サイズ / コールドスタート ms / Warm ms / `--self-test` 合否 / `doctor` 合否)
- 判定基準（合否ライン）:
  - **SC が FD に対してコールドスタート 1.5 倍以上悪化しない**こと（JIT 省去の効果を期待）
  - **SC の ZIP が FD の ZIP に対して 120 MiB 以内**こと（超過なら「SC 同梱は配布として不適」と判定し FD 維持 + ランタイム導入案内の強化に切り替える）
  - 数値は測定マシン（CPU / NVMe）を明記し、CI の `windows-latest` と本机の両方で測定する

## 4. 実装メモ（csproj / スクリプト）

- `ZeroExt4.Gui.csproj` に配布形態の切り替えを**既定値変更なし**で導入する:

```xml
<PropertyGroup>
  <!-- 配布評価用: 既定はフレームワーク依存のまま (SelfContained は CLI スイッチで明示) -->
  <SelfContained Condition="'$(SelfContained)' == ''">false</SelfContained>
  <PublishReadyToRun Condition="'$(PublishReadyToRun)' == ''">false</PublishReadyToRun>
</PropertyGroup>
```

- `scripts/build_gui.ps1` に `-SelfContained` / `-ReadyToRun` / `-RuntimeIdentifier` パラメータを追加し、`build/gui`（配布）と `build/publish-<mode>`（評価）を分離する。既定動作は現行と同一（`build/gui` 出力、GUI テスト実行、`--self-test` 実行）でなければならない。
- `ZeroExt4.Gui.Tests` は配布評価の対象にしない（開発時テストであり ZIP に同梱しない。`.pdb`  likewise 同梱しない）。

## 5. 環境依存の注意（実測時に必ず確認）

- `SelfContained` / `PublishAot` の復元は **runtime パッケージ（`Microsoft.NETCore.App.Runtime.win-x64`, `Microsoft.WindowsDesktop.App.Runtime.win-x64`）の取得**を伴う。開発機で NuGet 復元が失敗する環境（プロキシ／`NuGet.Config` 読み取り不可）では `NU1100` になる。[scripts/build_gui.ps1](../../../scripts/build_gui.ps1) には既に `APPDATA` / `LOCALAPPDATA` / `DOTNET_CLI_HOME` を `build\dotnet-env` へ退避する回避があるため、評価スクリプトも同じ退避を再利用する。
- 本机での実測では、退避だけでは `NU1100` が解消せず、**`-p:RestoreSources=https://api.nuget.org/v3/index.json` の明示**で解消した（§1.1 の測定はこの組み合わせで実施）。評価スクリプトは退避 + `RestoreSources` の両方を既定として組み込むこと。`dotnet publish` の `--source` スイッチは MSBuild へ透過されず `MSB1001` になるため使用しない。
- CI（`windows-latest`）は nuget.org 到達可能であり、この課題は発生しない。実測レポートには **CI 値を正**、本机値を参考として記載する。

## 6. 作業項目（7.1 配布評価部分）

- [ ] `scripts/evaluate_dotnet_distribution.ps1` を追加（3 のマトリクスと測定項目を自動実行、Markdown 表を出力）
- [ ] `scripts/build_gui.ps1` に `-SelfContained` / `-ReadyToRun` / `-RuntimeIdentifier` を追加（既定動作は不変）
- [ ] `ZeroExt4.Gui.csproj` に `SelfContained` / `PublishReadyToRun` の既定 false プロパティを追加
- [ ] CI に `evaluate-dotnet-distribution` ジョブ（`workflow_dispatch` 限定、PR 時はスキップ）を追加し、`docs/reports/dotnet-distribution-evaluation.md` の数値を更新
- [ ] 評価結果に基づく方針決定を **ADR-0016「GUI 配布形態（SelfContained / フレームワーク依存）の選択」** として記録（`PublishAot` 不採用の理由明記）
- [ ] 採用決定後、`release.yml` の ZIP 内容と [docs/guides/usage.md](../../guides/usage.md) §1 の要件（.NET 要否）を同期。`README.md` / `README.ja.md` の必須要件表も更新

## 7. 判断保留事項

| # | 事項 | 判断材料 |
| :--- | :--- | :--- |
| D-1 | SC 版を既定配布にするか、FD 版と 2 種の ZIP を出すか | 01 §7 R-3 のとおり winget 識別子は 1 つ。サイズが 120 MiB 以内なら **SC を既定**とし FD 版は「軽量版」として Release Asset に併存（winget には SC のみ登録） |
| D-2 | `PublishSingleFile` を併用するか | 単一ファイル化は展開一時ファイルを使うため `winfsp-x64.dll` 動的ローダと `--self-test` の自己探索パスに影響。Phase 4 では評価外とし、必要なら ADR で扱う |
| D-3 | `InvariantGlobalization` でサイズ削減するか | GUI は日英切替（`LocalizationService`）と文化依存フォーマットを使うため、有効化は表示崩れリスク。評価時に有効/無効のサイズ差のみ計測し、採用は保留 |
