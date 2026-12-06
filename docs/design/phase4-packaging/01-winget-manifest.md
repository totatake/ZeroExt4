# 01. winget マニフェスト設計案（Phase 4-7.1）

## 1. 前提として確認した仕様（2025-11 時点）

winget manifest schema **1.12.0**（`https://aka.ms/winget-manifest.installer.1.12.0.schema.json`）を実スキーマから確認した結果:

| 項目 | 確認内容 |
| :--- | :--- |
| `InstallerType` enum | `msix, msi, appx, exe, zip, inno, nullsoft, wix, burn, pwa, portable, font` — **`zip` と `portable` が正式に存在** |
| `NestedInstallerType` enum | `msix, msi, appx, exe, inno, nullsoft, wix, burn, portable, font`（`zip` は archive 側、中身は `portable`） |
| `NestedInstallerFiles` | `RelativeFilePath`（必須、archive ルート相対）+ `PortableCommandAlias`（`portable` のみ、40 字上限） |
| `Dependencies` | `WindowsDependencies`, `WindowsLibraryDependencies`, **`PackageDependencies`（`PackageIdentifier` + `MinimumVersion`）**, `ExternalDependencies` — **WinFsp 依存宣言は可能** |
| 実例 | `BurntSushi.ripgrep.MSVC` が `InstallerType: zip` + `NestedInstallerType: portable` + `PortableCommandAlias: rg` で winget-pkgs に登録済み（ZIP 配布物の前例） |
| 実例 | `WinFsp.WinFsp` は `InstallerType: wix`, `Scope: machine` で登録済み → 依存 ID は `WinFsp.WinFsp` |

**結論**: ZeroExt4 は既存の GitHub Release ZIP をそのまま winget に公開できる。Inno Setup / NSIS / WiX によるインストーラ新規作成は Phase 4 のスコープに含めない（必要になるのは 02 の配布形態確定後）。

## 2. パッケージ識別子と配布単位

| 項目 | 提案 | 根拠 |
| :--- | :--- | :--- |
| `PackageIdentifier` | `totatake.ZeroExt4` | GitHub リポジトリ `totatake/ZeroExt4` と一致。winget は 1 識別子 = 1 アプリであり、CLI と GUI は同一 ZIP 同梱のため 1 パッケージに統合 |
| `Publisher` | `totatake` | 実名ではなく GitHub アカウント名に統一（`README.md` の表記と揃える） |
| `PackageName` | `ZeroExt4` | |
| `License` | `GPL-2.0-only` | `zeroext4_core` が `libext2fs`（GPLv2）をリンク。GUI は分離されているが配布単位は 1 つのためパッケージ全体は GPLv2 で申告 |
| `MinimumOSVersion` | `10.0.17763.0` | Win10 1809（WinFsp 2.0 / WSL2 の実運用下限） |
| `Platform` | `[Windows.Desktop]` | |
| `UpgradeBehavior` | `install`（ZIP portable は上書き展開） | |

## 3. マニフェスト構成（multi-file、3 ファイル）

`winget-pkgs` 上の配置（multi-file 形式。installer が 1 個でも `PackageDependencies` 等の追加フィールドを使うため singleton にしない方が安全）:

```
manifests/t/totatake/ZeroExt4/<version>/
├── totatake.ZeroExt4.yaml                       # version
├── totatake.ZeroExt4.installer.yaml             # installer
└── totatake.ZeroExt4.locale.en-US.yaml          # defaultLocale
```

### 3.1 `totatake.ZeroExt4.yaml`

```yaml
# yaml-language-server: $schema=https://aka.ms/winget-manifest.version.1.12.0.schema.json
PackageIdentifier: totatake.ZeroExt4
PackageVersion: 0.11.2
DefaultLocale: en-US
ManifestType: version
ManifestVersion: 1.12.0
```

### 3.2 `totatake.ZeroExt4.installer.yaml`

```yaml
# yaml-language-server: $schema=https://aka.ms/winget-manifest.installer.1.12.0.schema.json
PackageIdentifier: totatake.ZeroExt4
PackageVersion: 0.11.2
Platform:
  - Windows.Desktop
MinimumOSVersion: 10.0.17763.0
InstallerType: zip
NestedInstallerType: portable
UpgradeBehavior: install
ReleaseDate: 2026-11-29
Dependencies:
  PackageDependencies:
    - PackageIdentifier: WinFsp.WinFsp
      MinimumVersion: 2.0
Installers:
  - Architecture: x64
    Scope: user
    InstallerUrl: https://github.com/totatake/ZeroExt4/releases/download/v0.11.2/ZeroExt4-v0.11.2-win-x64.zip
    InstallerSha256: 0000000000000000000000000000000000000000000000000000000000000000
    NestedInstallerFiles:
      - RelativeFilePath: ZeroExt4Gui.exe
      - RelativeFilePath: zeroext4.exe
        PortableCommandAlias: zeroext4
ManifestType: installer
ManifestVersion: 1.12.0
```

> ZIP 名は現行 `release.yml` の `ZeroExt4-$tag-win-x64.zip`（`$tag` は `v` を含む）に従う。上記の `InstallerUrl` はタグ `v0.11.2` に対する実名 `ZeroExt4-v0.11.2-win-x64.zip` である。

設計上の要点:

- **`NestedInstallerFiles` は ZIP ルート相対**。現行 `release.yml` は `build/gui/*` をフラットに同梱するため `ZeroExt4Gui.exe` / `zeroext4.exe` は ZIP 直下にある（サブフォルダ化しない限りこのまま成立）。
- **`PortableCommandAlias: zeroext4`** により winget 展開後に `zeroext4` がコマンドとして利用可能（PATH 登録相当）。GUI は alias を付けない（開始メニュー登録は portable 形式では行わない）。
- **`Scope: user`** を提案。portable/zip は winget が管理するユーザー配下の展開先に配置する。`machine` スコープを要求する WinFsp 本体とは分離される。
- **`InstallerSwitches` は不要**（portable にはインストール処理がないため silent 要件を満たす）。
- **`AppsAndFeaturesEntries` は記載しない**（portable はアプリと機能に登録されない。記載すると winget の ARP 整合性チェックで失敗する）。

### 3.3 `totatake.ZeroExt4.locale.en-US.yaml`

```yaml
# yaml-language-server: $schema=https://aka.ms/winget-manifest.locale.1.12.0.schema.json
PackageIdentifier: totatake.ZeroExt4
PackageVersion: 0.11.2
PackageLocale: en-US
Publisher: totatake
PublisherUrl: https://github.com/totatake/ZeroExt4
PublisherSupportUrl: https://github.com/totatake/ZeroExt4/issues
PackageName: ZeroExt4
PackageUrl: https://github.com/totatake/ZeroExt4
License: GPL-2.0-only
LicenseUrl: https://github.com/totatake/ZeroExt4/blob/main/LICENSE
Copyright: Copyright (c) totatake. Portions Copyright (c) the e2fsprogs and WinFsp projects.
ShortDescription: Fast user-space ext2/ext3/ext4 driver for Windows (WinFsp + libext2fs) with CLI and WPF GUI
Description: >-
  ZeroExt4 mounts ext2/ext3/ext4 images and physical partitions as native Windows drives via WinFsp,
  bypassing the 9P layer. Read-Only and non-destructive Overlay modes use a lockless Direct Extent I/O
  engine. Includes the `zeroext4` CLI (list/inspect/fsck-lite/doctor/mount/overlay) and the ZeroExt4Gui WPF manager.
Tags:
  - ext4
  - filesystem
  - winfsp
  - mount
  - linux
  - wsl2
FileExtensions:
  - img
  - vhdx
ManifestType: defaultLocale
ManifestVersion: 1.12.0
```

`ja-JP` locale を追加する場合は `totatake.ZeroExt4.locale.ja-JP.yaml`（`ManifestType: locale`）を同ディレクトリに置く。日本語ユーザー向けには追加価値があるが、winget 審査上 `en-US` が必須、`ja-JP` は任意のため Phase 4 では任意項目とする。

### 3.4 リポジトリ内のテンプレート（`packaging/winget/`）

上記 3 枚の**プレースホルダ付きテンプレート**を `packaging/winget/` に置く想定だが、winget-pkgs 提出は見送り中のため現時点では未配置としている（`{{VERSION}}` / `{{SHA256}}` / `{{RELEASE_DATE}}`）。今後 `scripts/render_winget_manifest.ps1` 等でタグと `dist/<zip>.sha256` から置換し `dist/winget/` へ出力し、**レンダリング済み 3 枚のみ**を Release Asset として公開する。テンプレート自体を winget-pkgs へ提出しない。

## 4. 実装上の本命課題：ZIP の SHA256 再現性

winget は `InstallerSha256` とダウンロード実体のハッシュを一致させないとインストールを拒否する。現行 `release.yml` は `Compress-Archive` を使うため、**同一タグでもワークフローを再実行すると ZIP のバイト列が変わる**（各エントリの DOS タイムスタンプがチェックアウト時刻になる）。

### 対策案（推奨順）

| 案 | 内容 | 長所 / 短所 |
| :--- | :--- | :--- |
| **A. 決定的 ZIP 生成へ置き換え（推奨）** | `scripts/package_release.ps1` を追加し、Python `zipfile` で **固定タイムスタンプ（1980-01-01 00:00:00）**・固定順序（相対パス辞書順）・固定圧縮レベル（`ZIP_DEFLATED`, `compresslevel=9`）で生成。CI には `actions/setup-python@v5`（3.12）が既に存在するため追加依存なし | 完全再現。`Compress-Archive` 依存を除去。既存の `<zip>.sha256` 出力形式（小文字 hex + 2 スペース + ファイル名）はそのまま維持 |
| B. Asset 固定運用 | 一度公開したタグの ZIP を再アップロードしない運用規約（`release.yml` の `workflow_dispatch` 再実行時に既存 Asset を上書きしない） | 実装不要だが、人的ミスを防げない・監査できない |
| C. 7-Zip 使用 | `7z a -mtm=off` 等 | CI ランナーへの追加取得が必要。A で足りるため不要 |

**A を採用する場合の受け入れ条件**: 同一コミット／同一タグで 2 回パッケージジョブを実行し、`dist/*.sha256` のハッシュが完全一致すること（CI の check ステップで自己検証）。

### 付随して必要な変更（`release.yml`）

1. ステージングと ZIP 化を `scripts/package_release.ps1`（または `package_release.py`）へ移出し、ワークフローはそれを呼ぶだけにする（ローカルでも同じ ZIP を再現できるようにする）。
2. `dist/` に **`winget/` 配下のレンダリング済みマニフェスト 3 枚**を追加して Release Asset に同梱（人間が `wingetcreate update` で流し込めるようにする）。
3. 任意: `winget` マニフェストのハッシュを自動補完するジョブを追加（`InstallerSha256` を `<zip>.sha256` から注入）。

## 5. 提出手順（winget-pkgs 側）

1. ローカル検証: `winget validate packaging/winget/` と `winget install --manifest packaging/winget/ --location <tmp>`（`--location` は portable でも受理されることを確認。不可なら `--ignore-security-hash` ではなく素の `winget install totatake.ZeroExt4` の事前検証に切り替える）
2. 提出: `wingetcreate submit` または `wingetcreate update totatake.ZeroExt4 -u <url> -s <sha256>`（PR を自動作成）
3. 審査で必ず問われる項目への回答を `docs/guides/usage.md` / PR 本文に用意する:
   - 商標・配布の権利（作者本人提出であること）
   - インストーラの silent 動作（portable は該当なし＝問題なし）
   - 追加依存（WinFsp）の存在理由と、WinFsp 導入が**ドライバーインストール**を伴うことの明示
4. 初回登録後の更新フロー: タグ发布 → `wingetcreate update` → 自動 PR。この手順を `docs/guides/development.md` に 1 節として追記する。

## 6. 作業項目（7.1 winget 部分）

- [ ] `scripts/package_release.ps1`（決定的 ZIP + `<zip>.sha256`）を追加し `release.yml` から呼び出す
- [ ] 決定的 ZIP の再現性チェック（同一タグ 2 回生成でハッシュ一致）を CI に追加
- [ ] `packaging/winget/` に 3 枚のテンプレート（`<version>` / `<sha256>` / `<date>` プレースホルダ）を配置
- [ ] `scripts/render_winget_manifest.ps1`（タグ + `<zip>.sha256` から `packaging/winget/` をレンダリング、`dist/winget/` へ出力）を追加
- [ ] `docs/guides/usage.md` §1 に `winget install totatake.ZeroExt4` を追記（`winget install WinFsp.WinFsp` の案内と統合）
- [ ] `docs/guides/development.md` に「リリース後の winget 更新手順」を追記
- [ ] `README.md` / `README.ja.md` の導入セクションに winget 導線を追記（1:1 対応を維持）
- [ ] `CHANGELOG.md` の `## [Unreleased]` に Added / Changed を追記

## 7. リスクと判断保留事項

| # | 事項 | 対応 |
| :--- | :--- | :--- |
| R-1 | `zip` + `portable` の展開先が winget 管理領域になるため、`zeroext4.exe` が参照する `winfsp-x64.dll` の探索（動的ローダ）が展開先依存で壊れないか | 動的ローダは WinFsp 既定インストールパス優先のため影響なしと想定。`winget install` 後の `zeroext4 doctor --json` で `winfsp.dll_path` を実測確認して検証完了とする |
| R-2 | GPLv2 派生物の再配布に対する winget 審査 | `License: GPL-2.0-only` + `THIRD_PARTY_NOTICES.md` 同梱で申告。審査で追加要求があれば ADR-0016 以降で配布ライセンス方針を明文化 |
| R-3 | 02 の配布評価で `SelfContained` 版を公開する場合、同一識別子で 2 種の ZIP を出すべきか | **1 識別子 1 成果物**を維持し、評価結果に基づいて ZIP 内容を差し替える（`InstallerUrl` のファイル名は `<ver>` を含むため変更可能）。別識別子（`totatake.ZeroExt4.SelfContained`）は混乱源として不採用 |
| R-4 | `PortableCommandAlias` は 1 つのファイルのみ alias 化可能 | CLI のみ alias 化。GUI は展開先の実行ファイルを直接起動する運用を文書で明示 |
