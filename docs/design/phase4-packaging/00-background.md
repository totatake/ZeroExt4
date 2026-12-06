# 00. 背景：現行の配布形態と Phase 4 の課題

## 1. 現行のリリース成果物

[.github/workflows/release.yml](../../../.github/workflows/release.yml) は `v*.*.*` タグ push（または `workflow_dispatch`）で次を行う。

1. `scripts/build_and_test.ps1`（ネイティブ C11 + CTest + GUI + GUI テスト + `--self-test`）
2. `scripts/run_sanitizers.ps1`（ASan + Debug CRT リーク + `/analyze`）
3. ステージング → ZIP 化 → GitHub Release 公開

| 項目 | 現行内容 |
| :--- | :--- |
| ステージ先 | `build/gui/*`（`ZeroExt4Gui.exe`、`ZeroExt4Gui.dll`、`zeroext4.exe`、`*.runtimeconfig.json` 等） |
| 同梱文書 | `LICENSE`, `THIRD_PARTY_NOTICES.md`, `README.md`, `README.ja.md`, `docs/guides/usage.md` |
| 成果物 | `dist/ZeroExt4-<tag>-win-x64.zip` と `<zip>.sha256`（**小文字** hex、`<hash>  <filename>` 形式） |
| 公開 | `softprops/action-gh-release@v2` の `files: dist/*` |

## 2. 現行形態の制約

| # | 制約 | 影響 |
| :--- | :--- | :--- |
| B-1 | ZIP は「インストーラ」ではない（展開して手動実行するのみ） | アプリと機能／開始メニューへの登録なし、PATH 登録なし、`winget` 等のパッケージマネージャから導入できない |
| B-2 | `ZeroExt4Gui.exe` はフレームワーク依存（`.NET 10 Desktop Runtime` が必要） | ランタイム未導入環境では「遅い」のではなく「起動しない」。CLI 単体利用でも .NET 導入案内が必要 |
| B-3 | WinFsp が別途必要であることが導線で見えない | [docs/guides/usage.md](../../guides/usage.md) §1 で `winget install WinFsp.WinFsp` を案内しているが、ZeroExt4 自体の導入手順とは分離されている |
| B-4 | 停止済み WSL2 `ext4.vhdx` の安全な参照手順は文書（[docs/overview.md](../../overview.md) §3.6）のみ | 稼働中 WSL2 を停止せずにマウントする誤操作は ext4 破損に直結するが、`zeroext4 doctor` は現状その衝突を検出しない |
| B-5 | ZIP のバイト列が再現しない（`Compress-Archive` がファイルタイムスタンプを保存する） | 同一タグでも再実行すると SHA256 が変わる → winget マニフェストの `InstallerSha256` と GitHub Asset が食い違う |

## 3. Phase 4 で扱う範囲と扱わない範囲

### 扱う範囲（roadmap §7 の 2 項目）

- **7.1 パッケージ配布**: `winget-pkgs` 用マニフェストテンプレート整備、WinFsp 依存宣言（`Dependencies`）、`.NET` 自己完結／AOT 配布のバイナリサイズ・起動時間トレードオフの実測評価
- **7.2 WSL2 連携**: `zeroext4 doctor` への WSL 稼働中プリチェック（`wsl --list --running` による二重アクセス衝突検出）および GUI/CLI 補助ガイド

### 扱わない範囲（本フェーズで変更禁止）

- RO Fast I/O（Direct Extent I/O）の Read-Only Lower 限定（`--rw-std` / `--rw-fast` では自動無効化、`v0.13.0` の排他 6 モードでの併用は `-EINVAL` を維持）
- `win32_io` の `[partition_offset, partition_offset + partition_size)` クランプ
- dirty JBD2 journal / `EXT2_ERROR_FS` による RW マウント阻止（`--ro-fallback` / `--force-dirty` の意味）
- `.wh.__ext4_lower_id` による Upperdir 検証、`unmount` の WinFsp/ZeroExt4 所有権検証
- `gui/ZeroExt4.Gui/` が `zeroext4_core` / `ext2fs` をリンク・P-Invoke しないこと（CLI サブプロセス + JSON / Named Event IPC のみ）
- `third_party/e2fsprogs/` の手動パッチ（MSVC 向け調整は `scripts/update_e2fsprogs.ps1` 内のみ）

## 4. 既存の足場（再利用できるもの）

| 足場 | 用途 |
| :--- | :--- |
| [scripts/build_gui.ps1](../../../scripts/build_gui.ps1) | GUI ビルド・`build/gui` への集積・GUI テスト実行・`--self-test`。配布評価スクリプトの雛形 |
| `ZeroExt4Gui.exe --self-test` | 配布形態変更後の動作確認の自動判定（headless で完結） |
| `zeroext4 doctor --json` | 診断構造化出力の既存基盤（`overall_status` / `winfsp` / `source` / `overlay`） |
| `gui/ZeroExt4.Gui/Services/LocalizationService.cs` + `Themes/Strings.{en,ja}.xaml` | 新規診断行の日英表示（`Str_*` キー） |
| `gui/ZeroExt4.Gui/Views/WinFspGuideDialog.xaml` | 「依存ソフト導入ガイド」ダイアログの既存パターン（WSL2 ガイドの流用先） |
| CTest 7 スイート 60 関数（[CMakeLists.txt](../../../CMakeLists.txt)） | 診断ロジックの回帰テスト追加先（WSL2 プリチェックで 64 関数へ） |
| `src/common/ext4_errno.h` の `ext4_utf8_to_wide` / `ext4_wide_to_utf8` | `wsl.exe` の UTF-16LE 出力を UTF-8 診断文字列へ変換する既存ヘルパー |
