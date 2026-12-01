# 性能評価レポート

本書は、**`ZeroExt4` (`zeroext4.exe` / `zeroext4_bench.exe`) の全 I/O モード比較**（Read-Only 既定の RO Fast I/O ＝ ダイレクト・エクステント I/O、`--no-ro-fast-io` 標準経路、`--rw` 既定経路、オプトイン `--rw --rw-fast-io` 経路）および **同一物理 NVMe SSD 上での Windows Native (NTFS)・`ZeroExt4`・`wsl --mount --vhd` 横並び比較** の実測結果をまとめたものである。

- 対象プロジェクト: **`ZeroExt4`**（コマンド名: `zeroext4.exe`、ベンチマークバイナリ: `zeroext4_bench.exe`、評価バージョン: `v0.12.0` / `ADR-0015` 統合＋`ext4_extent_extract_range` 適用、`2026-12-01` 全項目再計測）
- ベンチマーク実装: [tests/bench_direct_io.c](../../tests/bench_direct_io.c)（ビルド成果物: `build/zeroext4_bench.exe`）
- 同一 SSD 比較スクリプト: [scripts/bench_compare_ssd.ps1](../../scripts/bench_compare_ssd.ps1)（管理者権限 PowerShell 実行）
- 最適化の経緯と詳細トレース解析: [Perfetto トレース解析・最適化レポート](perfetto-trace-analysis.md)

### 本書における測定モードの定義（`--rw-fast-io` 使用有無の明確化）

`v0.10.0` ではバッチ連続エクステント読込を一時的に標準経路へ組み込んでいたため、`v0.10.0` 当時の計測では標準経路側にもその効果が含まれていた。`v0.10.1` 以降では安全性と責務分離のため、バッチ連続エクステント読込／書込を **`--rw --rw-fast-io` オプトイン専用** へ分離し、RO 標準経路および既定 `--rw` は上流 `e2fsprogs` (`ext2fs_file_read`/`write`) 準拠へ戻している。本書では誤認を防ぐため、最新コードで全項目を再計測のうえ以下の 4 モードを厳密に区別して表記する。

> [!NOTE]
> [`ADR-0015`](../adr/0015-extent-resolution-single-layer-and-fast-io-options.md) により、RO 既定の Direct Extent I/O を示す CLI フラグは `--direct-io` / `--no-direct-io` から **`--ro-fast-io` / `--no-ro-fast-io`** へ改称した（旧名は非推奨として受理継続）。本書の各表はすべて `ADR-0015` 統合および範囲限定・スタック優先抽出 (`ext4_extent_extract_range()`) 適用後の `2026-12-01` 再計測値である。`zeroext4_bench.exe` 内のモード見出しにある `--no-direct-io` / `enable_direct_io=0` は `--no-ro-fast-io` と同一経路を指す。

| 表記 / CLI フラグ | モード | 内部 I/O 経路 | `--rw-fast-io` | WinFsp `FileInfoTimeout` 既定 |
| :--- | :--- | :--- | :---: | :--- |
| **`RO 既定 (RO Fast I/O ON)`** | Read-Only / `--overlay` 既定 | ロックレス `cached_extents` + `win32_io_pread_direct` | **不使用**（指定不可 `-EINVAL`） | `INFINITE` (`CcCopyRead` 有効) |
| **`RO --no-ro-fast-io` (`Std`)** | Read-Only 標準フォールバック | 上流 `libext2fs` (`ext2fs_file_read` 4 KB 単位) | **不使用** | `INFINITE` (`CcCopyRead` 有効) |
| **`--rw 既定` (`e2fsprogs`)** | Read-Write 既定 | 上流 `libext2fs` (`ext2fs_file_read`/`write` ステートレス) | **不使用** | `1000 ms` |
| **`--rw --rw-fast-io`** | Read-Write 実験的高速化 | `ext4_extent_extract_range`（スタック `inline_runs[8]`）＋ `fs_lock` 外並列読込＋バッチ連続エクステント書込 | **使用**（オプトイン） | `1000 ms` |

---

## 1. 評価環境とワークロード構成

### 1.1 ビルド・ソフトウェア構成

| 項目 | 設定値 |
| :--- | :--- |
| ビルド構成 | CMake (`Ninja`) + MSVC 19.44 / `Release` ビルド (`scripts/build_and_test.ps1`) |
| ユーザー空間ブロックキャッシュ | `--cache-blocks 2048`（4 KB ブロック × 2048 = 8 MB LRU キャッシュ、デフォルト設定） |
| バッキングストレージ | Windows ローカルファイル上の ext4 イメージファイル（`.img`） |
| WinFsp マウントパス | `W:`（`zeroext4.exe mount --source <img_path> --mountpoint W: [--no-ro-fast-io \| --rw \| --rw --rw-fast-io]`） |

### 1.2 テストデータセット

1. **実マウント（WinFsp 経由）評価**:
   - **測定対象**: 320 MB ext4 イメージ上に配置した **256 MB** 連続ファイル `W:\model.gguf`（LLM モデル等のシーケンシャル / `mmap` 想定ワークロード）。
   - **アクセス種別**: Win32 `CreateFileW` / `ReadFile` により以下を測定。
     - `UNBUF SEQ (1024KB)` / `(64KB)`: `FILE_FLAG_NO_BUFFERING` + 4 KB アラインバッファによる 256 MB 全域シーケンシャル読み取り
     - `UNBUF RND (4KB)`: `FILE_FLAG_NO_BUFFERING` による 4 KB ランダムシーク読み取り（16,384 ops = 64 MB 読み取り）
     - `CACHED SEQ (1024KB)`: `FILE_FLAG_SEQUENTIAL_SCAN`（OS ページキャッシュ併用）での 256 MB 全域シーケンシャル読み取り
2. **VFS 単体層（インプロセス）評価**:
   - 160 MB ext4 イメージに以下 2 種類のファイルを生成。
     - `/model.gguf`（64 MB, `runs=1` の連続 extent）
     - `/frag.bin`（32 MB, 512 KB 単位で他ファイル `/sep.bin` と交互書き込みした断片化ファイル, `runs=65`）
   - 測定対象:
     - 1 スレッド シーケンシャル（64 KB × 8,192 = 512 MB / 1 MB × 1,024 = 1,024 MB / 4 KB × 32,768 = 128 MB）
     - 1 スレッド ランダム 4 KB（32,768 ops = 128 MB）
     - 8 スレッド 並列シーケンシャル 64 KB（4,096 ops/thread × 8 = 2,048 MB）
     - 8 スレッド 並列ランダム 4 KB（16,384 ops/thread × 8 = 131,072 ops = 512 MB、`/model.gguf` および `/frag.bin`）

---

## 2. 測定結果（`v0.12.0`・`2026-12-01` 全項目再計測）

### 2.1 WinFsp ライブマウント経由（256 MB `.img` 上の `model.gguf`・4 モード実測比較）

320 MB ext4 イメージ上の 256 MB 連続ファイル `W:\model.gguf` に対し、`zeroext4.exe mount` の全 4 モード（RO `--no-ro-fast-io` / RO 既定 RO Fast I/O ON / `--rw` 既定 / `--rw --rw-fast-io`）を同一条件で実測した結果は以下の通り。

| ワークロード | RO `--no-ro-fast-io`<br><sub>(`e2fsprogs` / `fast-io` なし)</sub> | RO 既定<br><sub>(RO Fast I/O ON / `fast-io` なし)</sub> | `--rw` 既定<br><sub>(`e2fsprogs` / `fast-io` なし)</sub> | `--rw --rw-fast-io`<br><sub>(バッチ連続 I/O)</sub> |
| :--- | ---: | ---: | ---: | ---: |
| `UNBUF SEQ (1024KB)` | `0.374 s` / `684.6 MB/s`<br><sub>(`685 IOPS`)</sub> | `0.091 s` / **`2,801.9 MB/s`**<br><sub>(`2802 IOPS` / RO Std 比 **4.09x**)</sub> | `0.361 s` / `709.0 MB/s`<br><sub>(`709 IOPS`)</sub> | `0.093 s` / **`2,738.4 MB/s`**<br><sub>(`2738 IOPS` / RW 既定比 **3.86x**)</sub> |
| `UNBUF SEQ (64KB)` | `0.405 s` / `631.7 MB/s`<br><sub>(`10107 IOPS`)</sub> | `0.133 s` / **`1,929.1 MB/s`**<br><sub>(`30865 IOPS` / RO Std 比 **3.05x**)</sub> | `0.394 s` / `649.6 MB/s`<br><sub>(`10393 IOPS`)</sub> | `0.142 s` / **`1,806.9 MB/s`**<br><sub>(`28910 IOPS` / RW 既定比 **2.78x**)</sub> |
| `UNBUF RND (4KB)`<br><sub>(64 MB / 16K ops)</sub> | `0.444 s` / `144.1 MB/s`<br><sub>(`36896 IOPS`)</sub> | `0.397 s` / **`161.2 MB/s`**<br><sub>(`41273 IOPS` / RO Std 比 **1.12x**)</sub> | `0.446 s` / `143.4 MB/s`<br><sub>(`36699 IOPS`)</sub> | `0.455 s` / `140.7 MB/s`<br><sub>(`36021 IOPS` / RW 既定比 0.98x)</sub> |
| `CACHED SEQ (1024KB)`<br><sub>(Cold)</sub> | `0.398 s` / `643.4 MB/s`<br><sub>(`643 IOPS`)</sub> | `0.076 s` / **`3,381.9 MB/s`**<br><sub>(`3382 IOPS` / RO Std 比 **5.26x**)</sub> | `0.362 s` / `707.8 MB/s`<br><sub>(`708 IOPS`)</sub> | `0.093 s` / **`2,756.1 MB/s`**<br><sub>(`2756 IOPS` / RW 既定比 **3.89x**)</sub> |

- **ポイント**:
  - `RO --no-ro-fast-io` と `--rw` 既定はいずれも上流 `ext2fs_file_read` 経路（`--rw-fast-io` 無効）を通るため、`UNBUF SEQ (1024KB)` は **`684.6〜709.0 MB/s`** と同水準になる。
  - **RO 既定（RO Fast I/O ON, `--rw-fast-io` 不使用）** は `UNBUF SEQ (1024KB)` で **`2,801.9 MB/s`（4.09x）**、`CACHED SEQ (1024KB)`（Cold）で **`3,381.9 MB/s`（5.26x）** と全モード中最速を記録する。
  - **`--rw --rw-fast-io`** をオプトインした場合は、`UNBUF SEQ (1024KB)` で **`2,738.4 MB/s`（既定 `--rw` 比 3.86x）**、`CACHED SEQ (1024KB)`（Cold）で **`2,756.1 MB/s`（3.89x）** へ高速化される（`v0.10.0` 当時に標準経路側で `2,739.8 MB/s` と計測されていたのは、当時の標準経路にこのバッチ並列読込が組み込まれていたためである）。

---

### 2.2 VFS 単体層（インプロセス測定、`zeroext4_bench.exe`、`2026-12-01` 再計測）

#### (A) Read-Only 経路比較：`--no-ro-fast-io` (`enable_direct_io=0`) vs 既定 RO Fast I/O ON (`enable_direct_io=1`)

※ 両列とも RO マウントであり、`--rw-fast-io` は**不使用**（`zeroext4_bench.exe` 引数なし実行）。対象 extent 構成: `/model.gguf` `runs=1`, `/frag.bin` `runs=65`。

| ワークロード | `enable_direct_io=0`<br><sub>(`--no-ro-fast-io` / 上流 `ext2fs_file_read`)</sub> | `enable_direct_io=1`<br><sub>(RO 既定 RO Fast I/O ON)</sub> | 速度比 (Fast I/O / Std) |
| :--- | ---: | ---: | ---: |
| `1T Seq  64KB /model.gguf (512MB)` | `0.560 s` / `914.2 MB/s` (`14628 IOPS`, `68.36 us/op`) | `0.091 s` / **`5,614.9 MB/s`** (`89839 IOPS`, `11.13 us/op`) | **6.14x** |
| `1T Seq   1MB /model.gguf (1024MB)` | `1.119 s` / `915.2 MB/s` (`915 IOPS`, `1092.66 us/op`) | `0.133 s` / **`7,714.4 MB/s`** (`7714 IOPS`, `129.63 us/op`) | **8.43x** |
| `1T Seq   4KB /model.gguf (128MB)` | `0.148 s` / `862.3 MB/s` (`220740 IOPS`, `4.53 us/op`) | `0.119 s` / **`1,076.3 MB/s`** (`275531 IOPS`, `3.63 us/op`) | **1.25x** |
| `1T Rnd   4KB /model.gguf (32K ops)` | `0.192 s` / `667.3 MB/s` (`170841 IOPS`, `5.85 us/op`) | `0.159 s` / **`803.8 MB/s`** (`205785 IOPS`, `4.86 us/op`) | **1.20x** |
| `8T Seq  64KB /model.gguf (2048MB)` | `2.362 s` / `867.1 MB/s` (`13873 IOPS`, `72.08 us/op`) | `0.064 s` / **`32,000.8 MB/s`** (`512013 IOPS`, `1.95 us/op`) | **36.91x** |
| `8T Rnd   4KB /model.gguf (131K ops)` | `1.001 s` / `511.3 MB/s` (`130904 IOPS`, `7.64 us/op`) | `0.403 s` / **`1,270.7 MB/s`** (`325289 IOPS`, `3.07 us/op`) | **2.49x** |
| `8T Rnd   4KB /frag.bin   (131K ops)` | `1.336 s` / `383.3 MB/s` (`98116 IOPS`, `10.19 us/op`) | `0.399 s` / **`1,282.0 MB/s`** (`328198 IOPS`, `3.05 us/op`) | **3.34x** |

#### (B) `--rw` モード比較：既定 `e2fsprogs` vs オプトイン `--rw --rw-fast-io` (`zeroext4_bench.exe --rw-bench`)

256 MB テスト用 ext4 イメージ上で、既定の `--rw`（上流 `ext2fs_file_read`/`write` 準拠・`--rw-fast-io` 不使用）と、オプトインの `--rw --rw-fast-io`（`ext4_extent_extract_range()` によるスタック優先範囲抽出＋`fs_lock` 外並列読込・バッチ連続エクステント書込）を横並び計測した結果は以下の通り（`2026-12-01` 実測）。

| ワークロード | `--rw` 既定 (`e2fsprogs` 準拠)<br><sub>(`--rw-fast-io` 不使用)</sub> | `--rw --rw-fast-io` (オプトイン)<br><sub>(バッチ連続 I/O 使用)</sub> | 速度比 (`fast-io` / 既定) |
| :--- | ---: | ---: | ---: |
| `RW 1T Write Seq  1MB (64MB)`（新規割当） | `0.266 s` / `240.3 MB/s` (`240 IOPS`, `4161.26 us/op`) | `0.015 s` / **`4,245.2 MB/s`** (`4245 IOPS`, `235.56 us/op`) | **17.67x** |
| `RW 1T Write Seq 64KB (64MB)`（新規割当） | `0.276 s` / `232.2 MB/s` (`3715 IOPS`, `269.18 us/op`) | `0.030 s` / **`2,126.4 MB/s`** (`34022 IOPS`, `29.39 us/op`) | **9.16x** |
| `RW 1T Overwrite 64KB (64MB)`（上書更新） | `0.081 s` / `793.5 MB/s` (`12696 IOPS`, `78.77 us/op`) | `0.021 s` / **`3,039.9 MB/s`** (`48639 IOPS`, `20.56 us/op`) | **3.83x** |
| `RW 1T Write Seq  4KB (16MB)`（EOF 追記） | `0.095 s` / `167.8 MB/s` (`42961 IOPS`, `23.28 us/op`) | `0.051 s` / **`311.2 MB/s`** (`79661 IOPS`, `12.55 us/op`) | **1.85x** |
| `RW 1T Read  Seq  1MB (256MB)` | `0.278 s` / `921.1 MB/s` (`921 IOPS`, `1085.70 us/op`) | `0.031 s` / **`8,357.8 MB/s`** (`8358 IOPS`, `119.65 us/op`) | **9.07x** |
| `RW 8T Read  Seq 64KB (1024MB)` | `1.129 s` / `906.7 MB/s` (`14507 IOPS`, `68.93 us/op`) | `0.038 s` / **`27,288.0 MB/s`** (`436609 IOPS`, `2.29 us/op`) | **30.10x** |
| `RW 8T Read  Rnd  4KB (65K ops)` | `0.527 s` / `485.8 MB/s` (`124375 IOPS`, `8.04 us/op`) | `0.121 s` / **`2,117.9 MB/s`** (`542192 IOPS`, `1.84 us/op`) | **4.36x** |

※ 上記 §2.2 (A)(B) は [`ADR-0015`](../adr/0015-extent-resolution-single-layer-and-fast-io-options.md) の単一レイヤー統合および `ext4_extent_extract_range()`（スタック `inline_runs[8]` 優先抽出）適用後の値である。旧バージョンの `v0.11.0`（`2026-11-28` 時点）比でも、RO 既定 `8T Seq 64KB` は `30,573.7` → **`32,000.8 MB/s`**、`RW 1T Read Seq 1MB` は `7,712.1` → **`8,357.8 MB/s`**、`RW 8T Read Rnd 4KB` は `1,942.0` → **`2,117.9 MB/s`**（`542,192 IOPS`）へ向上しており、統合・範囲限定抽出による回帰がないことを確認している。

---

### 2.3 同一 NVMe SSD 5 方式比較（Windows Native NTFS / `ZeroExt4` / `wsl --mount --vhd`）

#### 測定環境および条件（同一 SSD 上での公平比較）

`scripts/bench_compare_ssd.ps1` を管理者 PowerShell で実行し、全バックエンドを同一物理 NVMe SSD（`C:` ドライブ）上で計測した。`ZeroExt4` 側は `.img` ファイルの OS キャッシュ干渉を排除するため `Mount-VHD -ReadOnly` でアタッチした `\\.\PhysicalDrive4`（`win32_io.c` が実 SSD と同じ `FILE_FLAG_NO_BUFFERING` でオープン）を使用し、`wsl --mount --vhd` と同一の 1024 MB 固定サイズ VHDX（GPT Partition 1, ext4, `/model.gguf` 512 MB・`Runs: 4`）を共有した。

※ `ZeroExt4` 側はいずれも Read-Only マウントであり、**`--rw-fast-io` は不使用**（②は `--no-ro-fast-io` による上流 `e2fsprogs` 準拠経路、③は RO 既定の RO Fast I/O）。

| 項目 | 実環境・設定値 |
| :--- | :--- |
| 計測日時 | `2026-12-01 22:05:39 +09:00` |
| CPU / RAM | `AMD Ryzen 5 5600G with Radeon Graphics` / `63.8 GB` |
| OS / WSL2 | `Windows 10 Pro 26H2 (Build 26300)` / `WSL 2.3.26.0` (`Ubuntu`, `Kernel 5.15.167.4-microsoft-standard-WSL2`) |
| 対象 SSD | `Disk 3 [INTEL SSDPEKNU512GZ]` (`Bus=NVMe`, `Media=SSD`, `476.9 GB`, `C:`) |
| テストデータ | 決定論的非ゼロ 512 MB 連続ファイル（NTFS: `native_model.gguf`, ext4: `/model.gguf` `Runs=4`） |
| 比較 5 バックエンド | ① `Native NTFS` / ② `ZeroExt4 RO --no-ro-fast-io` (上流 `e2fsprogs` 標準経路 / `fast-io` なし) / ③ `ZeroExt4 RO 既定` (RO Fast I/O ON / `fast-io` なし) / ④ `WSL2 9P (\\wsl.localhost)` / ⑤ `WSL2 Linux Kernel (Ref)`（WSL2 内直接アクセス） |
| Cold / Unbuf 条件 | Windows 側: `FILE_FLAG_NO_BUFFERING` / WSL2 側: 各測定前に `sync && echo 3 > /proc/sys/vm/drop_caches`＋Linux 直接測定は `O_DIRECT` |
| Warm / Cached 条件 | `warm` 指定により計測前に 1 MB 単位で全 512 MB を 1 周先読みしシークバック後に計測（4KB ランダムは 16,384 ops = 64 MB） |

#### 横並びサマリー（MB/s）

| Workload | Native NTFS | `ZeroExt4 Std`<br><sub>(RO `--no-ro-fast-io` / `fast-io` なし)</sub> | `ZeroExt4 Fast I/O`<br><sub>(RO 既定 / `fast-io` なし)</sub> | WSL2 9P | WSL2 Kernel (Ref) |
| :--- | ---: | ---: | ---: | ---: | ---: |
| `Cold/Unbuf Seq 1024KB` | `2,093.5` | `78.6` | **`1,513.6`** | `156.7` | `1,509.7` |
| `Cold/Unbuf Seq 64KB` | `1,073.1` | `78.5` | **`668.3`** | `106.1` | `398.0` |
| `Cold/Unbuf Rnd 4KB` | `57.7` | `34.7` | **`37.7`** | `9.5` | `21.8` |
| `Warm/Cached Seq 1024KB` | `9,795.7` | `10,158.7` | **`10,794.5`** | `205.2` | `10,539.5` |
| `Warm/Cached Seq 64KB` | `5,975.9` | **`8,790.6`** | **`8,712.5`** | `121.5` | `14,396.0` |
| `Warm/Cached Rnd 4KB` | `968.5` | **`1,027.1`** | **`1,019.8`** | `16.3` | `3,422.2` |

#### 詳細実測値（所要時間 / スループット / IOPS）

<details>
<summary>5 バックエンド全 30 項目の詳細計測ログ（クリックで展開）</summary>

1. **Windows Native (NTFS)**:
   - `UNBUF SEQ (1024KB)`: `0.245 s` / `2093.5 MB/s` (`2094 IOPS`)
   - `UNBUF SEQ (64KB)`: `0.477 s` / `1073.1 MB/s` (`17169 IOPS`)
   - `UNBUF RND (4KB)`: `1.110 s` / `57.7 MB/s` (`14759 IOPS`)
   - `CACHED-WARM SEQ (1024KB)`: `0.052 s` / `9795.7 MB/s` (`9796 IOPS`)
   - `CACHED-WARM SEQ (64KB)`: `0.086 s` / `5975.9 MB/s` (`95615 IOPS`)
   - `CACHED-WARM RND (4KB)`: `0.066 s` / `968.5 MB/s` (`247934 IOPS`)
2. **`ZeroExt4` (RO `--no-ro-fast-io` 上流 `e2fsprogs` 標準経路 / `fast-io` なし, `\\.\PhysicalDrive4` → `W:`)**:
   - `UNBUF SEQ (1024KB)`: `6.517 s` / `78.6 MB/s` (`79 IOPS`)
   - `UNBUF SEQ (64KB)`: `6.518 s` / `78.5 MB/s` (`1257 IOPS`)
   - `UNBUF RND (4KB)`: `1.844 s` / `34.7 MB/s` (`8884 IOPS`)
   - `CACHED-WARM SEQ (1024KB)`: `0.050 s` / `10158.7 MB/s` (`10159 IOPS`)
   - `CACHED-WARM SEQ (64KB)`: `0.058 s` / `8790.6 MB/s` (`140649 IOPS`)
   - `CACHED-WARM RND (4KB)`: `0.062 s` / `1027.1 MB/s` (`262949 IOPS`)
3. **`ZeroExt4` (RO 既定 RO Fast I/O ON / `fast-io` なし, `\\.\PhysicalDrive4` → `W:`)**:
   - `UNBUF SEQ (1024KB)`: `0.338 s` / `1513.6 MB/s` (`1514 IOPS`)
   - `UNBUF SEQ (64KB)`: `0.766 s` / `668.3 MB/s` (`10693 IOPS`)
   - `UNBUF RND (4KB)`: `1.699 s` / `37.7 MB/s` (`9645 IOPS`)
   - `CACHED-WARM SEQ (1024KB)`: `0.047 s` / `10794.5 MB/s` (`10794 IOPS`)
   - `CACHED-WARM SEQ (64KB)`: `0.059 s` / `8712.5 MB/s` (`139400 IOPS`)
   - `CACHED-WARM RND (4KB)`: `0.063 s` / `1019.8 MB/s` (`261060 IOPS`)
4. **`WSL2 9P` (Windows アプリ → `\\wsl.localhost\Ubuntu\mnt\wsl\ext4bench\model.gguf`)**:
   - `UNBUF SEQ (1024KB)`: `3.267 s` / `156.7 MB/s` (`157 IOPS`)
   - `UNBUF SEQ (64KB)`: `4.825 s` / `106.1 MB/s` (`1698 IOPS`)
   - `UNBUF RND (4KB)`: `6.744 s` / `9.5 MB/s` (`2429 IOPS`)
   - `CACHED-WARM SEQ (1024KB)`: `2.495 s` / `205.2 MB/s` (`205 IOPS`)
   - `CACHED-WARM SEQ (64KB)`: `4.215 s` / `121.5 MB/s` (`1943 IOPS`)
   - `CACHED-WARM RND (4KB)`: `3.924 s` / `16.3 MB/s` (`4176 IOPS`)
5. **`WSL2 Linux Kernel Direct` (参考値: `/mnt/wsl/ext4bench/model.gguf`)**:
   - `UNBUF SEQ (1024KB)`: `0.339 s` / `1509.7 MB/s` (`1510 IOPS`)
   - `UNBUF SEQ (64KB)`: `1.287 s` / `398.0 MB/s` (`6367 IOPS`)
   - `UNBUF RND (4KB)`: `2.936 s` / `21.8 MB/s` (`5581 IOPS`)
   - `CACHED-WARM SEQ (1024KB)`: `0.049 s` / `10539.5 MB/s` (`10539 IOPS`)
   - `CACHED-WARM SEQ (64KB)`: `0.036 s` / `14396.0 MB/s` (`230336 IOPS`)
   - `CACHED-WARM RND (4KB)`: `0.019 s` / `3422.2 MB/s` (`876076 IOPS`)

</details>

---

## 3. 考察と技術的分析

### 3.1 大容量・シーケンシャル読込（64 KB〜1 MB）および `--rw` 経路の高速化要因

- **RO 既定 RO Fast I/O ON（`--rw-fast-io` 不使用）**: ファイルハンドル（`ReadPointerAcquire` で無競合参照）またはシャード化 `extent_cache` に保持した `ext4_extent_map_t` 上で論理オフセットからディスク実オフセットを解決し、`fs_lock` を一切取得せず `FILE_FLAG_OVERLAPPED` 並列 `ReadFile`（`win32_io_pread_direct`）で一括読み切りを行うため、VFS 8T Seq 64KB で **`32,000.8 MB/s` (`512,013 IOPS`, `1.95 us/op`)**・1T Seq 1MB で **`7,714.4 MB/s`** に達する。
- **`--rw --rw-fast-io`（オプトイン）の最適化 vs 既定 `--rw` / `--no-ro-fast-io`**:
  - 上流 `ext2fs_file_read` / `ext2fs_file_write` 経路（RO `--no-ro-fast-io` および既定 `--rw`）は 4 KB ブロック単位で `ext2fs_bmap2` と I/O（さらに `fs_lock` 直列化）を反復するため、VFS 書込 Seq 1MB は `240.3 MB/s`、8T 読込 Seq 64KB は `867.1〜906.7 MB/s` にとどまる。とくに物理ディスク直読（`FILE_FLAG_NO_BUFFERING`）では毎回 4 KB 非バッファ I/O に分割されるため、実 SSD Cold Seq 1024KB は **`78.6 MB/s`** まで低下する（これを一括連続直読へバイパスする RO 既定 RO Fast I/O の `1,513.6 MB/s` が **19.26x** 高速な理由である）。
  - `--rw --rw-fast-io` を併用した場合は、読込側で `ctx->fs_lock` 下では `ext4_extent_extract_range()`（スタック `inline_runs[8]` 優先）によるエクステント配置解決のみを行って即解放し `ctx->rwlock (Shared)` 保持のまま並列一括 `io_channel_read_blk64` を実行するよう切り替わるため、VFS 8T 読込 Seq 64KB が `906.7` → **`27,288.0 MB/s`（30.10x）**、1T 読込 Seq 1MB が `921.1` → **`8,357.8 MB/s`（9.07x）**、WinFsp 実マウントでも `UNBUF SEQ 1024KB` が `709.0` → **`2,738.4 MB/s`（3.86x）** へ劇的に改善する。
  - 書込側（`--rw --rw-fast-io`）でも `ext2fs_new_range` + `ext2fs_block_alloc_stats_range` による連続エクステントバッチ確保と一括 `io_channel_write_blk64`・整列ゼロコピー書込により、既定 `--rw` (`240.3 MB/s`) 比で `RW 1T Write Seq 1MB` **`4,245.2 MB/s`（17.67x）**・`RW 1T Overwrite 64KB` **`3,039.9 MB/s`（3.83x）** を達成する（`v0.10.1` 以降は想定外の独自実装バグによる破損リスクを避けるため、既定 `--rw` は上流 `e2fsprogs` 準拠のままとし、`--rw-fast-io` 指定時のみ有効化する安全設計としている）。

### 3.2 小ブロック（4 KB）ランダム読込における挙動とトレードオフ

1. **`FILE_FLAG_OVERLAPPED` と並列 I/O による多スレッド 4 KB 性能**:
   - RO Fast I/O 側の `8T Rnd 4KB` は `/model.gguf` **`1,270.7 MB/s`**・断片化 `/frag.bin` **`1,282.0 MB/s` (`328,198 IOPS`)** を安定して維持している。
   - 上流 `ext2fs_file_read` 準拠（`enable_direct_io=0`）では `/model.gguf` `511.3 MB/s`・`/frag.bin` `383.3 MB/s` となるため、RO / `--overlay` での既定 RO Fast I/O ON がそれぞれ **2.49x〜3.34x** の優位性を持つ。さらに `--rw --rw-fast-io` では範囲限定＋スタック配列化により `8T Rnd 4KB` **`2,117.9 MB/s`（`542,192 IOPS`、既定 `--rw` 比 4.36x）** に到達している。
2. **WinFsp 実マウント時の 4 KB 非バッファランダム性能**:
   - WinFsp 経由の `UNBUF RND (4KB)` はカーネル〜ユーザー空間ディスパッチ費用や NVMe 4 KB 非バッファ遅延が支配的となるため、RO Fast I/O ON/OFF の差は緩やか（実 SSD `37.7` vs `34.7 MB/s`、`.img` `161.2` vs `144.1 MB/s`）である。ただし通常のキャッシュ有効（`CACHED-WARM`）利用では NT Cache Manager により **`1,019.8 MB/s` (`261,060 IOPS`)** に達する。

### 3.3 同一 SSD 5 方式比較から得られた技術的知見・Step 1〜4 および最新分離の効果

1. **実ブロックデバイス直読（Cold / Unbuffered）で RO 既定 RO Fast I/O は `--no-ro-fast-io` 比 19.3x・`WSL2 9P` 比 9.7x**:
   - `Cold/Unbuf Seq 1024KB`: `ZeroExt4 Fast I/O`（RO 既定・`--rw-fast-io` 不使用）**`1,513.6 MB/s`**（`ZeroExt4 Std` `--no-ro-fast-io` `78.6 MB/s` の **19.26x**、`WSL2 9P` `156.7 MB/s` の **9.66x**、`Native NTFS` `2,093.5 MB/s` の **72.3%**、`WSL2 Linux Kernel` `1,509.7 MB/s` の **1.00x（同等）**）。なお `v0.10.0` で一時的に標準経路側で `1,433.5 MB/s` が出ていたのはバッチ並列読込が標準経路にも効いていたためであり、現在の `--no-ro-fast-io` は純粋な上流 `e2fsprogs` 4 KB 分割経路（`78.6 MB/s`）となっている。
   - `Cold/Unbuf Seq 64KB`: `ZeroExt4 Fast I/O` **`668.3 MB/s`**（`ZeroExt4 Std` `78.5 MB/s` の **8.51x**、`WSL2 9P` `106.1 MB/s` の **6.30x**、`WSL2 Linux Kernel` `398.0 MB/s` の **1.68x**）。
   - `Cold/Unbuf Rnd 4KB`: `ZeroExt4 Fast I/O` **`37.7 MB/s` (`9,645 IOPS`)**（`WSL2 9P` `9.5 MB/s` の **3.97x**、`WSL2 Linux Kernel` `21.8 MB/s` の **1.73x**、`ZeroExt4 Std` `34.7 MB/s` の **1.09x**）。
2. **Warm / Cached で `ZeroExt4` が `Native NTFS` 同等以上・`WSL2 9P` 比 53x〜72x に到達（Step 2 の効果）**:
   - Read-Only マウント時の `FileInfoTimeout` 既定値を `(UINT32)-1` (`INFINITE`) としたことで、Windows NT Cache Manager（`CcCopyRead`）が有効化され、全 Warm 項目で Native NTFS を上回る帯域を記録した（Warm 時は OS キャッシュヒットとなるため `--no-ro-fast-io` でも `10,158.7 MB/s` に到達するが、初回 Cold 読込は RO Fast I/O が 19.3x 高速）：
     - `Warm/Cached Seq 1024KB`: **`10,794.5 MB/s`**（`Native NTFS` `9,795.7 MB/s` の **1.10x**、`WSL2 9P` `205.2 MB/s` の **52.6x**）
     - `Warm/Cached Seq 64KB`: **`8,712.5 MB/s`**（`Native NTFS` `5,975.9 MB/s` の **1.46x**、`WSL2 9P` `121.5 MB/s` の **71.7x**）
     - `Warm/Cached Rnd 4KB`: **`1,019.8 MB/s` (`261,060 IOPS`)**（`Native NTFS` `968.5 MB/s` の **1.05x**、`WSL2 9P` `16.3 MB/s` の **62.6x**）
3. **`WSL2 9P`（`\\wsl.localhost`）経由との比較**:
   - WSL2 内の Linux カーネル直接読み取りは Warm 時に `10,539.5〜14,396.0 MB/s`（4 KB ランダム `3,422.2 MB/s`）に達するものの、Windows 側アプリから `\\wsl.localhost` 越しにアクセスする場合は 9P / HVSocket 往復が律速となり、`205.2 MB/s`（4 KB ランダムは `16.3 MB/s`）が上限となる。`ZeroExt4` は Windows ネイティブのドライブレター経由で **Cold 時最大 9.7x・Warm 時 53x〜72x** 高速にアクセスできる。

### 3.4 実運用における使い分け指針

- **既定設定（RO / `--overlay` で RO Fast I/O 自動有効 + `FileInfoTimeout = INFINITE`）**:
  - 初回（Cold）の大容量・実ディスク直読（`1,513.6 MB/s`）から 2 回目以降のメモリ帯域（`10.79 GB/s` / `261K IOPS`）、さらに Step 4 の Dentry キャッシュ・`FspGetDirInfoByName` による高速な Explorer / シェルメタデータ応答までそのまま最高性能を発揮する。
- **`--rw` / `--rw-fast-io` / `--no-ro-fast-io` / `--file-info-timeout <ms>` を検討すべきケース**:
  - 直接書き込み（`--rw`）の既定は `e2fsprogs` (`ext2fs_file_read`/`write`) 準拠として安全性を最優先する。テスト環境等で高速な直接書込／読込が必要な場合のみ `--rw --rw-fast-io` を併用することで、VFS RW 書込最大 **`4,245.2 MB/s`**・8T 読込最大 **`27,288.0 MB/s`** を引き出せる（`--rw` では整合性のため `FileInfoTimeout = 1000 ms`・RO Fast I/O 無効を維持）。
  - 外部プロセスからイメージを同時更新するような特殊用途でカーネルキャッシュを抑制したい場合は `--file-info-timeout 1000` を指定できる。

> [!NOTE]
> Step 1〜4 の各段階における Perfetto トレース定量的効果およびメタデータ最適化（`FspGetSecurityByName` **11.97x**、`FspOpen` **27.62x**、`FspReadDirectory` **14.51x**）の詳細は [Perfetto トレース解析・最適化レポート](perfetto-trace-analysis.md) を参照。

---

## 4. ベンチマーク再現手順

### 4.1 ビルド

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build_and_test.ps1
```

これにより `build\zeroext4.exe` および `build\zeroext4_bench.exe`（ソース: `tests/bench_direct_io.c`）が `Release` 構成でビルドされる。

### 4.2 VFS 単体ベンチマークの実行

引数なしで `zeroext4_bench.exe` を実行すると、`%TEMP%` に 160 MB のテスト用 ext4 イメージを自動作成し、`--no-ro-fast-io` 相当（`enable_direct_io=0`）と RO 既定 RO Fast I/O ON（`enable_direct_io=1`）を連続計測したのちイメージを自動削除する。

```powershell
.\build\zeroext4_bench.exe
.\build\zeroext4_bench.exe --rw-bench
```

### 4.3 WinFsp 実マウントベンチマークの実行

1. 任意の作業用イメージを作成し、大容量ファイルを格納する（例: 320 MB イメージ + 256 MB テストファイル）。

```powershell
# 例: PowerShell で 256MB のテストファイルを作成し ext4 イメージへ格納
$HostBin = "$env:TEMP\bench_payload_256mb.bin"
$Img     = "$env:TEMP\bench_live_320mb.img"
$fs = [System.IO.File]::Create($HostBin); $fs.SetLength(256MB); $fs.Close()

.\build\zeroext4.exe mkfs $Img --size-mb 320 --label BENCH
.\build\zeroext4.exe write $Img /model.gguf $HostBin --from-file
2. 以下で 4 モード（RO `--no-ro-fast-io` / RO 既定 RO Fast I/O ON / `--rw` 既定 / `--rw --rw-fast-io`）を切り替えて計測する。

```powershell
# マウント側（4 モードを切り替えて計測）
.\build\zeroext4.exe mount --source $Img --mountpoint W: --no-ro-fast-io
# または（RO 既定 RO Fast I/O ON）
.\build\zeroext4.exe mount --source $Img --mountpoint W:
# または（--rw 既定 / --rw --rw-fast-io）
.\build\zeroext4.exe mount --source $Img --mountpoint W: --rw
.\build\zeroext4.exe mount --source $Img --mountpoint W: --rw --rw-fast-io
```

```powershell
# 計測側
.\build\zeroext4_bench.exe --read W:\model.gguf 1024 unbuf seq
.\build\zeroext4_bench.exe --read W:\model.gguf 64   unbuf seq
.\build\zeroext4_bench.exe --read W:\model.gguf 4    unbuf rnd
.\build\zeroext4_bench.exe --read W:\model.gguf 1024 cached seq
```

3. 計測完了後、マウントプロセスを停止（`Ctrl+C`）し、一時ファイル `$HostBin` および `$Img` を削除する。

### 4.4 同一 NVMe SSD 5 方式比較ベンチマーク（`scripts\bench_compare_ssd.ps1`）の実行

Windows Native (NTFS)・`ZeroExt4`（`--no-ro-fast-io` / RO 既定 RO Fast I/O）・`wsl --mount --vhd`（9P / Linux カーネル参考値）の 5 バックエンドを同一 SSD 上で一括計測する場合は、**管理者権限の PowerShell** で以下を実行する（`Mount-VHD`, `\\.\PhysicalDriveN`, `wsl --mount --vhd` に管理者権限が必要）。

```powershell
powershell -ExecutionPolicy Bypass -File "D:\ZeroExt4\scripts\bench_compare_ssd.ps1"
```

計測ログおよび横並びサマリー表は `build\bench_ssd_compare_results.txt` へ出力され、テスト終了時に一時マウント・VHDX・一時ファイルは自動クリーンアップされる（空きドライブ `W:` が使用中の場合は `-MountDrive Y:` 等で変更可能）。
