# 04. 実装順序・作業項目・受け入れ条件

## 1. 推奨実装順序（PR 分割）

Phase 4 は安全不変条件に触れないため、**独立して単独リリースできる 4 PR** に分割する。依存関係は 4 → 2 のみ（winget の `InstallerSha256` は ZIP 再現性と配布形態の確定に依存する）。

| PR | 内容 | 依存 | リスク |
| :--- | :--- | :--- | :--- |
| **PR-1** `feat(cli): WSL2 / source lock precheck in doctor` | 03 の CLI 実装（`src/disk/source_lock_probe.c`, `src/disk/wsl_probe.c`, `cmd_doctor()` 統合, CTest 4 関数, usage 更新） | なし | 低（診断のみ。既存マウント経路不変） |
| **PR-2** `feat(gui): doctor WSL2 conflict display and mount confirmation` | 03 の GUI 実装（`DoctorWslInfo`, 診断パネル, 確認ダイアログ, `Str_DoctorWsl*` en/ja, GUI テスト） | PR-1 | 低 |
| **PR-3** `feat(packaging): deterministic release ZIP and winget manifest templates` | 01 の実装（`scripts/package_release.ps1`, 再現性チェック, `packaging/winget/`, `scripts/render_winget_manifest.ps1`, `release.yml` 更新） | なし | 中（リリース成果物のバイト列が変わる。既存 Asset は差し替えない） |
| **PR-4** `feat(gui): self-contained distribution evaluation` | 02 の実装（`scripts/evaluate_dotnet_distribution.ps1`, `build_gui.ps1` パラメータ, csproj プロパティ, CI ジョブ, `docs/reports/dotnet-distribution-evaluation.md`, **ADR-0016**） | なし（結論が PR-3 の `InstallerUrl` に影響） | 中（配布サイズ変更） |
| （随時）`docs:` | 03/01 のガイド・README 対応、roadmap §7 のステータス更新、CHANGELOG | 各 PR | 低 |

> 02 の結論（SC 採用可否）が 01 の winget `InstallerUrl` / ZIP 内容を決定するため、**PR-3 と PR-4 は同時リリース**（同一タグ）とするのが運用上最も安全。

## 2. 作業項目チェックリスト（roadmap §7 対応）

### 7.1 パッケージ配布

- [x] `scripts/package_release.ps1` — 決定的 ZIP（固定タイムスタンプ `1980-01-01T00:00:00Z`、Ordinal パス順、DEFLATE Optimal）+ `<zip>.sha256`（既存形式維持）
- [x] `release.yml` — `scripts/package_release.ps1` 移行＋再現性チェック追加＋SC 標準 ZIP と `-fd` 軽量 ZIP 併存出力
- [ ] （後回し）`packaging/winget/` + `scripts/render_winget_manifest.ps1`（`winget-pkgs` 公開開始時に追加・PR 提出）
- [x] `scripts/evaluate_dotnet_distribution.ps1` — FD / FD-R2R / SC / SC-R2R の測定と結果記録
- [x] `scripts/build_gui.ps1` — `-SelfContained` / `-ReadyToRun` / `-RuntimeIdentifier`（既定動作は不変）
- [x] `ZeroExt4.Gui.csproj` — `SelfContained` / `PublishReadyToRun` 既定 false
- [x] `docs/reports/dotnet-distribution-evaluation.md` + `docs/reports/README.md` 索引
- [x] `docs/adr/0016-gui-distribution-model.md` + `docs/adr/README.md` 索引（`ADR-0016`）
- [x] `docs/guides/development.md` / `docs/guides/usage.md` / `README.md` / `README.ja.md` / `CHANGELOG.md` 同期

### 7.2 WSL2 連携

- [x] `src/disk/source_lock_probe.c` / `src/disk/wsl_probe.c` + `CMakeLists.txt` 登録
- [x] `cmd_doctor()` 統合（自動発動、`--wsl-precheck` / `--no-wsl-precheck`）、JSON `wsl` オブジェクト、テキスト `[WSL2 / Source Lock Precheck]`
- [x] `print_usage()` 更新
- [x] CTest 4 関数（`tests/test_partition_and_probe.c`）→ 計 66 関数（`main` の Phase 3.5 含む）
- [x] GUI: `DoctorWslInfo` / `DoctorResponse.Wsl`、`MainViewModel.FormatDoctorSummary`、`.vhd`/`.vhdx` マウント前確認ダイアログ、`Str_DoctorWsl*`（en/ja）
- [x] GUI テスト（`Phase4_DoctorWslParsingAndSummary` — 旧 CLI JSON 後方互換・衝突・非競合解析、計 14 件）
- [x] `docs/guides/usage.md` §3.5「停止済み WSL2 `ext4.vhdx` の安全な参照（`doctor` プリチェック）」（[docs/overview.md](../../overview.md) §3.6 へリンク）
- [x] `docs/requirements.md`（`REQ-F-012` 追記）、`docs/testing.md`（関数数更新）、`docs/README.md`（7 スイート 66 関数・GUI 14 件）、`README.md` / `README.ja.md` 診断機能一覧
- [x] `docs/roadmap.md` §7 更新

## 3. 受け入れ条件

| # | 条件 | 検証方法 |
| :--- | :--- | :--- |
| AC-1 | 同一タグで 2 回パッケージすると ZIP SHA256 が一致 | `scripts/package_release.ps1` を 2 回実行し `<zip>.sha256` を比較（CI ステップで自動） |
| AC-2 | winget マニフェストがスキーマ検証を通る | `winget validate packaging/winget/`（レンダリング済み）が成功 |
| AC-3 | winget 展開後に CLI/GUI が起動し WinFsp を解決できる | `winget install --manifest`（または `--location`）→ `zeroext4 doctor --json` で `winfsp.available == true`、`ZeroExt4Gui.exe --self-test` exit 0 |
| AC-4 | 配布評価の数値がレポートに測定マシン情報とともに記録され、`PublishAot` 不採用の理由が ADR に明文化されている | `docs/reports/dotnet-distribution-evaluation.md` / `docs/adr/0016-*.md` の内容確認 |
| AC-5 | SC 構成で `--self-test` が成功し、コールドスタートが FD 比 1.5 倍以内、ZIP が 120 MiB 以内 | 02 §3.3 の判定基準 |
| AC-6 | 稼働中 WSL2 に占有された `.vhdx` に対し `doctor` が `overall_status == "error"` / `can_mount_drive == false` を返し、かつ**対象ボリュームへ一切書き込まない** | CTest `test_source_lock_probe_busy` + 手動検証（WSL2 起動中に `zeroext4 doctor --source <vhdx> --json`） |
| AC-7 | 旧 CLI（`wsl` を返さない）に対して現行 GUI が例外なく動作する | GUI テスト（後方互換ケース） |
| AC-8 | `--rw-std` / `--rw-fast` のステートレス経路・RO Fast I/O の Lower RO 限定 / パーティションクランプ / dirty journal 阻止 / Overlay 検証の挙動が変更前後で同一 | 既存 CTest 全スイート + `scripts/run_winfsp_tests.ps1` が従来どおり PASS |
| AC-9 | Sanitizer / `/analyze` に新規指摘なし | `scripts/run_sanitizers.ps1` |
| AC-10 | README / README.ja の 1:1 対応、`docs/` の kebab-case と索引リンク整合 | `python3 ../skills/repository-structure/scripts/audit_repo.py . --tier full --strict`（利用可能な場合）+ 手動確認 |

## 4. 検証コマンド（PR ごとに実行）

```powershell
# PR-1 / PR-2（診断機能）
powershell -ExecutionPolicy Bypass -File .\scripts\build_and_test.ps1 -Clean -SkipGui
powershell -ExecutionPolicy Bypass -File .\scripts\build_gui.ps1
ctest --test-dir build -R "partition_and_probe" --output-on-failure
.\build\zeroext4.exe doctor --source .\tests\fixtures\sample.img --json   # wsl オブジェクト確認
powershell -ExecutionPolicy Bypass -File .\scripts\run_sanitizers.ps1

# PR-3（配布パイプライン）
powershell -ExecutionPolicy Bypass -File .\scripts\package_release.ps1 -Version 0.0.0-test
powershell -ExecutionPolicy Bypass -File .\scripts\package_release.ps1 -Version 0.0.0-test   # 2 回目: SHA256 一致確認
winget validate .\dist\winget\

# PR-4（配布形態評価）
powershell -ExecutionPolicy Bypass -File .\scripts\evaluate_dotnet_distribution.ps1
powershell -ExecutionPolicy Bypass -File .\scripts\build_gui.ps1 -SelfContained
```

## 5. 全体のリスク一覧

| # | リスク | 緩和 |
| :--- | :--- | :--- |
| P-1 | 決定的 ZIP への変更で既存リリース Asset のハッシュが変わり、過去の `<zip>.sha256` と winget 登録がずれる | 変更は新規タグから適用。既存タグの Asset は更新しない。CHANGELOG の **Changed** に「同一タグの再ビルドで ZIP ハッシュが再現されるようになった」旨を記載 |
| P-2 | winget 審査で GPLv2 再配布・ドライバー依存を指摘される | `License` / `LicenseUrl` / `THIRD_PARTY_NOTICES.md` 同梱、`ExternalDependencies` ではなく `PackageDependencies` で WinFsp を明示。審査回答文を PR テンプレに用意 |
| P-3 | SC 版が 120 MiB を超え配布として不適 | 02 §7 D-1 のとおり FD 版を併存させ winget には FD 版を登録、SC 版は Release Asset のみ |
| P-4 | `doctor` の `error` 化で既存スクリプトの終了コードが変わる | `--no-wsl-precheck` で無効化可能であることを CHANGELOG / usage に明記 |
| P-5 | ZeroExt4 自身のマウント中に doctor が自己ボリュームを `BUSY` と報告 | 03 §8 W-1 の注記と `--no-wsl-precheck` 案内 |
| P-6 | GUI が CLI の新 JSON に依存してバージョン整合性が崩れる | GUI は null 許容で未知フィールドを無視（AC-7）。リリース順序は CLI → GUI（PR-1 → PR-2） |

## 6. フェーズ完了後の roadmap 更新方針

- `docs/roadmap.md` §7 の 2 項目に完了マークし、残課題（`PublishSingleFile`、`FSCTL_QUERY_FILE_REGIONS` による占有者特定、winget `ja-JP` locale、`scoop` マニフェスト）を §7.3「Phase 4 残課題」として新設。
- Phase 5A（最優先）への影響はなし。Phase 5B で `ADR-0017` 以降を使う予定のため、配布形態の ADR は `ADR-0016` を先に確保する。
