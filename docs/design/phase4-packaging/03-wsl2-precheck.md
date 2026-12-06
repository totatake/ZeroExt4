# 03. WSL2 `ext4.vhdx` 二重アクセス プリチェック設計（Phase 4-7.2）

## 1. 課題の再定義

[docs/overview.md](../../overview.md) §3.6 は「停止済み WSL2 `ext4.vhdx` を Hyper-V `Mount-VHD -ReadOnly` + ZeroExt4 で Read-Only マウントする」手順と、**稼働中 WSL2 / VM が書き込み中の `.vhdx` を同時にマウントしないこと**を警告している。roadmap §7.2 は `zeroext4 doctor` へのプリチェック追加を求めている。

現行 `zeroext4 doctor`（[src/cli/main.c](../../../src/cli/main.c) の `cmd_doctor()`）が検査するのは:

| 検査 | 有無 |
| :--- | :---: |
| 実行権限（elevated / physical disk access） | ◎ |
| WinFsp ランタイム（`winfsp-x64.dll` 探索・バージョン） | ◎ |
| ドライブマウント可否（`can_mount_drive`） | ◎ |
| `--source` のパーティション探索・ジャーナル状態・`mount_advice` | ◎ |
| `--overlay` Upperdir の `.wh.__ext4_lower_id` 整合 | ◎ |
| **対象ソースが他プロセス（WSL2 / Hyper-V）に占有されていないか** | **×** |

## 2. 検出方式の比較（なぜ「共有オープンテスト」を主検出にするか）

| 方式 | 検出できること | 検出できないこと / 問題 |
| :--- | :--- | :--- |
| A. `wsl.exe --list --running` による稼働中ディストロ列挙 | WSL2 が何か稼働している | **その VHDX が対象ソースと同一かどうかは分からない**。無関係なディストロが動いているだけで警告する誤検知。WSL1 / `wsl --mount`（VM 経由）の区別もできない |
| B. `wsl.exe --all --list` + `Get-ChildItem %LOCALAPPDATA%\wsl` での既定 VHDX パス推定 | 既定配置の `ext4.vhdx` を特定できる | 手動 `--vhd` 指定・`wsl --mount <disk>` のディスク、Docker Desktop の VHDX、移動済み VHDX を取りこぼす。パス文字列比較は大小文字・`\\?\` 前置きの差で壊れやすい |
| **C. 対象ソースの共有オープンテスト（推奨）** | **そのファイル／ディスクが他プロセスに排他オープンされているかを確実に検出** | 「誰に」占有されているかは分からない（占有者の特定はできない） |
| D. `FSCTL_QUERY_FILE_REGIONS` / `GetFileInformationByHandleEx(RegionInfo)` | Hyper-V / WSL2 が保持する**バイトレンジの所有**を取得できる | 管理者権限が必要。WSL2 が VHD をどう保持するかはバージョン依存で安定しない |

**設計方針**: **C を主検出**（確実・非破壊・管理者不要）、**A を補助情報**（警告理由の説明と `wsl --shutdown` 案内のため）。B・D は Phase 4 では採用しない（D は Phase 5 で検討）。

### 3. C の実装仕様（非破壊性の担保）

`src/disk/` に新規モジュール `src/disk/source_lock_probe.c`（`zeroext4_core` に追加）を実装する。

```c
typedef enum {
    SOURCE_LOCK_FREE = 0,      /* 単独オープン可能 = 他プロセスの排他占有なし */
    SOURCE_LOCK_BUSY = 1,      /* ERROR_SHARING_VIOLATION = 他プロセスが排他オープン中 */
    SOURCE_LOCK_DENIED = 2,    /* ERROR_ACCESS_DENIED 等（権限不足で判定不能） */
    SOURCE_LOCK_UNKNOWN = 3    /* 判定不可（リソース不足等） */
} source_lock_state_t;

typedef struct {
    source_lock_state_t state;
    uint32_t win32_error;      /* GetLastError() の生値（診断表示用） */
    char     path[MAX_PATH * 2];
} source_lock_probe_t;

/* 読み取り専用・共有なしのテストオープンを行う。いかなる書き込みも行わない。 */
int ext4_probe_source_lock(const char *path_utf8, source_lock_probe_t *out);
```

- イメージファイル（`.img` / `.vhdx`）: `CreateFileW(path, GENERIC_READ, 0 /* 共有フラグなし */, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL)`
  - 成功 → `SOURCE_LOCK_FREE`（即座に `CloseHandle`）
  - `ERROR_SHARING_VIOLATION` → `SOURCE_LOCK_BUSY`
  - `ERROR_ACCESS_DENIED` → `SOURCE_LOCK_DENIED`
- 物理ディスク（`\\.\PhysicalDriveN`）: 同上を `GENERIC_READ` + 共有フラグなしで試行。`win32_io` の既存パーティションクランプ方針には触れない（この probe は `win32_io` を経由しない独立ハンドル）。
- **絶対に書き込みフラグ・共有モードを付与しない**（既存の安全不変条件「読み取り専用診断に徹する」に従う）。
- UTF-16 変換は既存の `ext4_utf8_to_wide()`（[src/common/ext4_errno.h](../../../src/common/ext4_errno.h)）を使用。

### 4. A の実装仕様（`wsl.exe` 呼び出し）

`src/disk/wsl_probe.c`（新規）で次を提供する:

```c
typedef struct {
    int   available;              /* wsl.exe が存在し 0 で終了した */
    int   running_count;          /* --list --running のディストロ数 */
    char  running_names[8][64];   /* 最大 8 件（表示用） */
    int   truncated;              /* 8 件超 */
    int   vm_running;             /* 稼働中項目に VM ディストロが含まれる */
    char  last_error[128];
} wsl_probe_t;

int ext4_probe_wsl_running(wsl_probe_t *out);
```

- `wsl.exe --list --running` を `CreateProcessW` + パイプで実行（`_popen` は使わない。現行コードベースに `_popen` / `_wsystem` は存在せず、サブプロセスは `CreateProcessW` で統一する）。
- **出力エンコーディング注意**: `wsl.exe` は環境により **UTF-16LE**（BOM あり）で出力する。パイプ先頭 2 バイトが `FF FE` なら UTF-16LE、そうでなければ UTF-8 として扱い、`ext4_wide_to_utf8()` で正規化する。
- 稼働中 0 件の場合 `wsl.exe` は空出力 + exit 0、WSL 未導入は exit 非 0 / `wsl.exe` 不在 → `available = 0`。
- タイムアウト 3 秒（`WaitForSingleObject`）。超過時は `available = 0`, `last_error = "timeout"` として **doctor 全体を止めない**（診断機能の失敗で本体機能を止めない）。
- `wsl.exe` の探索は `%SystemRoot%\System32\wsl.exe` を優先し、無ければ `SearchPathW`。

## 5. `doctor` への統合

### 5.1 CLI インターフェース

| 追加 | 内容 |
| :--- | :--- |
| `--wsl-precheck` | 明示指定: 常に WSL 稼働中検査とソース共有テストを行う（`--source` 未指定時は共有テストのみ） |
| 自動発動 | `--source` が `.vhd` / `.vhdx` / `.img` を指す場合、または `--source` が物理ディスクで `\\.\PhysicalDrive` 経由の場合、**オプションなしで共有テストを自動実行**（WSL 列挙は共有テストが `BUSY` のときのみ実行 = 不要なサブプロセス起動を避ける） |
| `--no-wsl-precheck` | 自動発動を無効化（CI・スクリプトからの deterministic 出力用） |

`print_usage()` の doctor 行にオプションを追記する。

### 5.2 JSON 出力（後方互換な追加キー）

`--json` 出力に **既存キーを変更せず** `wsl` オブジェクトを追加する（GUI の `DoctorResponse` は未知キーを無視するため、GUI 側を先にリリースしても壊れない）。

```json
{
  "overall_status": "warn",
  "is_elevated": true,
  "physical_disk_access": true,
  "can_mount_drive": true,
  "winfsp": { "available": true, "dll_path": "...", "version": "2.1" },
  "source": { "path": "D:\\wsl\\ext4.vhdx", "partition_found": true, "partition": { } },
  "wsl": {
    "probed": true,
    "source_lock_state": "busy",
    "source_lock_error": 32,
    "wsl_available": true,
    "wsl_running_count": 2,
    "wsl_running": ["Ubuntu-22.04", "docker-desktop"],
    "wsl_running_truncated": false,
    "conflict": true,
    "severity": "error",
    "hint": "Target source is exclusively opened by another process. Run `wsl --shutdown` (or stop the VM / dismount the VHDX) and mount it read-only via `Mount-VHD -ReadOnly`."
  }
}
```

| キー | 型 | 意味 |
| :--- | :--- | :--- |
| `wsl.probed` | bool | プリチェックを実行したか（未実行時は `wsl` オブジェクト自体を省略） |
| `wsl.source_lock_state` | string | `free` / `busy` / `denied` / `unknown` |
| `wsl.source_lock_error` | number | Win32 エラーコード（0 = 該当なし） |
| `wsl.wsl_available` | bool | `wsl.exe` が利用可能 |
| `wsl.wsl_running_count` | number | 稼働中ディストロ数（未取得時 -1） |
| `wsl.wsl_running` | string[] | 稼働中ディストロ名（最大 8） |
| `wsl.conflict` | bool | 二重アクセス衝突と判定したか |
| `wsl.severity` | string | `info` / `warn` / `error` |
| `wsl.hint` | string | 対処案内（英語固定。GUI 側で表示文はローカライズ） |

**`overall_status` / `can_mount_drive` への影響（重要）**:

- `source_lock_state == "busy"` → `has_error = 1`、`overall_status = "error"`、`can_mount_drive = false`。
  - 理由: 稼働中の VHDX へのマウントは ext4 破損に直結する。dirty journal 検出と同じ「error で阻止」の扱いに揃える。
- `source_lock_state == "denied"` / `"unknown"` → `has_warn = 1`（`overall_status` は `warn`）、`can_mount_drive` は変更しない（判定不能で機能を提供停止しない）。
- `wsl_running_count > 0` かつ `source_lock_state == "free"` → `warn`（WSL2 は稼働しているが対象ソースは占有されていない = 注意喚起のみ）。

### 5.3 テキスト出力

既存の `[Source Check]` ブロックに続けて:

```text
[WSL2 / Source Lock Precheck] D:\wsl\ext4.vhdx
  Source Lock         : BUSY (Win32 error 32 = ERROR_SHARING_VIOLATION)
  WSL2 Running        : 2 distro(s) - Ubuntu-22.04, docker-desktop
  Conflict            : YES - do NOT mount while exclusively opened
  Action              : wsl --shutdown  ->  Mount-VHD -ReadOnly  ->  zeroext4 mount --ro-fast
```

`free` かつ WSL 未稼働なら 1 行のみ:

```text
[WSL2 / Source Lock Precheck] source is not exclusively opened (WSL2: not running)
```

### 5.4 GUI 統合

| 変更箇所 | 内容 |
| :--- | :--- |
| [gui/ZeroExt4.Gui/Models/DiskModels.cs](../../../gui/ZeroExt4.Gui/Models/DiskModels.cs) | `DoctorResponse` に `DoctorWslInfo? Wsl`（`JsonPropertyName("wsl")`）と `DoctorWslInfo` クラス（上の JSON キーに対応するプロパティ）を追加 |
| [gui/ZeroExt4.Gui/Services/ZeroExt4CoreClient.cs](../../../gui/ZeroExt4.Gui/Services/ZeroExt4CoreClient.cs) | `RunDoctorAsync` の引数構築部。`--source` が `.vhd/.vhdx/.img` のとき `--wsl-precheck` を付与（または CLI の自動発動に任せ GUI は追加フラグを送らない）。**後方互換: 旧 CLI は `wsl` を返さないため null 許容必須** |
| [gui/ZeroExt4.Gui/ViewModels/MainViewModel.cs](../../../gui/ZeroExt4.Gui/ViewModels/MainViewModel.cs) | `DoctorSummary` に WSL 行を追加。`Wsl?.Conflict == true` のとき診断パネルに警告表示、`Mount` 実行前に確認ダイアログ（既存の `ForceUnmountDialog.xaml` と同型の確認パターン） |
| [gui/ZeroExt4.Gui/Themes/Strings.en.xaml](../../../gui/ZeroExt4.Gui/Themes/Strings.en.xaml) / `Strings.ja.xaml` | `Str_DoctorWsl*` キーを日英で追加（`Str_DoctorWslBusy`, `Str_DoctorWslWarn`, `Str_DoctorWslFree`, `Str_DoctorWslConfirmMount`, `Str_DoctorWslGuideBtn`） |
| [gui/ZeroExt4.Gui/Views/WinFspGuideDialog.xaml](../../../gui/ZeroExt4.Gui/Views/WinFspGuideDialog.xaml) の流用 | 「停止済み WSL2 VHDX の安全な参照手順」ガイドダイアログ（`docs/overview.md` §3.6 の手順を引用表示）を新規追加 |

GUI は `zeroext4_core` を直接呼ばない（CLI サブプロセス + JSON のみ）という GPLv2 分離境界を維持する。

## 6. テスト計画

| テスト | 場所 | 内容 |
| :--- | :--- | :--- |
| `test_source_lock_probe_free` | `tests/test_partition_and_probe.c`（`partition_and_probe` スイート） | 一時 `.img` を作成 → probe → `FREE`、`win32_error == 0` |
| `test_source_lock_probe_busy` | 同上 | 同一 `.img` を `CreateFileW(..., GENERIC_READ, 0, ...)` で保持したまま probe → `BUSY`、`win32_error == ERROR_SHARING_VIOLATION`（32）。保持ハンドルは test 内で閉じる |
| `test_source_lock_probe_missing` | 同上 | 存在しないパス → `DENIED` または `UNKNOWN`（`GetLastError()` を許容幅で検証）。クラッシュしないこと |
| `test_wsl_probe_does_not_block` | 同上 | `ext4_probe_wsl_running()` が内部タイムアウト 3 秒（テスト上は 6 秒以内）で返し、doctor 相当フローを止めないこと（`wsl.exe` 不在環境でも正常終了、`NULL` 引数は `-1`） |
| `doctor --json` 後方互換 | `gui/ZeroExt4.Gui.Tests/Program.cs` | `wsl` を含まない JSON（旧 CLI 出力）を `ParseDoctorResponse` が例外なく受理し `Wsl == null`。`wsl` を含む JSON を受理し `Conflict == true` |
| GUI 表示 | `gui/ZeroExt4.Gui.Tests/Program.cs` | `DoctorSummary` 生成ロジックが `busy` / `free` / null でそれぞれ期待文字列を含むこと |

CTest 関数数は 60 → 64 になる（`docs/testing.md` と `docs/README.md` の「7 スイート 60 関数」表記を同期）。

## 7. 作業項目（7.2）

- [x] `src/disk/source_lock_probe.c` + `src/disk/wsl_probe.c` を追加し `CMakeLists.txt` の `zeroext4_core` に登録
- [x] `cmd_doctor()` にプリチェック統合（自動発動 + `--wsl-precheck` / `--no-wsl-precheck`）、JSON / テキスト出力追加
- [x] `print_usage()` の doctor 行更新
- [x] CTest 4 関数を `tests/test_partition_and_probe.c` に追加（suites 7 のまま、計 64 関数）
- [ ] GUI: `DoctorWslInfo` / `DoctorResponse.Wsl` 追加、診断パネル表示、衝突時のマウント確認ダイアログ、`Str_DoctorWsl*`（en/ja）
- [ ] GUI テスト（後方互換 + 衝突解析）を `ZeroExt4.Gui.Tests/Program.cs` に追加
- [x] [docs/guides/usage.md](../../guides/usage.md) §3.5「停止済み WSL2 `ext4.vhdx` の安全な参照（`doctor` プリチェック）」を新設（`doctor` 出力例 + `wsl --shutdown` 手順、[docs/overview.md](../../overview.md) §3.6 へリンクし重複記述を避ける）
- [x] `docs/requirements.md` の診断要件に `REQ-F-012`「WSL2 / 排他アクセス プリチェック (`doctor`)」を追加
- [x] `README.md` / `README.ja.md` の診断機能一覧に WSL2 / 排他ロック プリチェックを追記（1:1 対応維持）

## 8. リスク

| # | 事項 | 対応 |
| :--- | :--- | :--- |
| W-1 | 物理ディスクに対する共有オープンテストが、既存の WinFsp マウント（ZeroExt4 自身のマウント）と衝突して誤って `BUSY` を返す | ZeroExt4 自身のマウントハンドルは `win32_io` が共有読み取り付きで開くため、`GENERIC_READ` + 共有なしの probe は失敗する。**同一ボリュームの再 doctor は `--no-wsl-precheck` を案内**し、テキスト出力にも注記する |
| W-2 | `wsl.exe` 呼び出しが初回起動時に遅い（WSL 未導入環境でのエラーダイアログ） | 3 秒タイムアウト + 自動発動は「ソースが VHDX/IMG かつ共有テストが BUSY」のときのみ。`--no-wsl-precheck` で完全無効化可能 |
| W-3 | `error` 化により既存スクリプトの doctor 終了コードが変わる | `CHANGELOG.md` の **Changed** に明記。GUI は `overall_status` を既に参照しているため動作は整合的 |
| W-4 | 判定不能（`denied`）で誤って警告し続ける | `severity = "warn"` にとどめ、`hint` に「管理者実行時は確定できる」旨を記載 |
