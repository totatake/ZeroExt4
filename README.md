# ZeroExt4

**Language:** English | [日本語](README.ja.md)

A high-performance **ext2 / ext3 / ext4** user-space filesystem driver, CLI tool (`zeroext4.exe`), and desktop GUI mount manager (`ZeroExt4Gui.exe`) for Windows 11 / 10, built on upstream **`libext2fs` (`e2fsprogs`) + `WinFsp`**.

> **Why ZeroExt4?** Share large AI models (GGUF / Safetensors, etc.) and datasets on Linux partitions **directly with Windows at Native NTFS-class speed—without copying files, without risking ext4 corruption, and with zero BSOD risk** in user space.

## Comparison & Benchmark Highlights

- **Warm Read**: Up to **`10.8 GB/s`** / **`261K IOPS`** — **`53x–72x` faster than WSL2 (`\\wsl.localhost`)** and **`1.05x–1.10x` vs Native NTFS**
- **Cold Real NVMe Read**: **`1,514 MB/s`** — **`19.3x` faster than upstream `libext2fs` default path** and **`9.7x` faster than WSL2 9P** (matching WSL2 Linux Kernel direct `1,510 MB/s`)
- **Safety**: **Zero BSOD risk** in user space, plus non-destructive Overlay mode (`--overlay-fast` / `--overlay-std`) that never modifies the underlying ext4 volume

| Approach | Mount Style | Warm Read (`1MB` / `4KB Rnd`) | Cold NVMe (`1MB`) | Modern ext4 | BSOD Risk | Non-Destructive Write |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **`ZeroExt4` (Default RO / RO Fast I/O)** | **Drive (`L:` etc.)** | **`10,795` / `1,020 MB/s`**<br><sub>(`1.05x–1.10x` vs Native NTFS)</sub> | **`1,514 MB/s`** | **Yes (`libext2fs`)** | **Zero** | **Yes (`--overlay-fast` / `--overlay-std`)** |
| **WSL2 (`wsl --mount` + 9P)** | UNC (`\\wsl.localhost`) | `205` / `16.3 MB/s`<br><sub>(`1/53–1/72` of `ZeroExt4`)</sub> | `157 MB/s` | Yes | Low (VM req.) | No |
| **Legacy Kernel FSD (`Ext2Fsd`, etc.)** | Drive | Fast | Fast | Partial / Legacy | **High** | No |
| **Commercial Drivers / Viewers** | Drive / Viewer | Fast / Copy req. | Fast / Copy req. | Yes / Partial | Medium / Zero | No |

### How It Achieves This Speed

- **Coalesced Contiguous Extent Direct Reads (Avoiding 4 KB Splits — 19.3x faster on Cold NVMe)**: Upstream `libext2fs` (`ext2fs_file_read`) iterates 4 KB blocks through `bmap`, `fs_lock`, and the block cache, dropping unbuffered physical SSD reads (`FILE_FLAG_NO_BUFFERING`) to `78.6 MB/s`. ZeroExt4 coalesces contiguous ext4 extents into large single physical `ReadFile` calls to saturate real NVMe bandwidth (`1,514 MB/s`).
- **`FILE_FLAG_OVERLAPPED` + Lockless Parallel I/O (Eliminating Serialization — 36.9x on 8T VFS)**: Opening the backing volume with `FILE_FLAG_OVERLAPPED` (reusing per-thread FLS events) removes Windows kernel `FileObject->Lock` serialization, and releasing `fs_lock` before I/O allows multi-threaded reads to scale cleanly (with cached `O(log N)` extent-map lookup keeping layout resolution overhead minimal).
- **NT Cache Manager Integration & Local Direct Path (Warm `10.8 GB/s` — 53x–72x over WSL2 9P)**: Running as a local WinFsp FSD avoids WSL2's (`\\wsl.localhost`) VM / 9P RPC roundtrips, and defaulting to `FileInfoTimeout = INFINITE` in Read-Only mode enables Windows NT Cache Manager (`CcCopyRead`) so repeated reads hit Native NTFS-class speed without entering user space.
- For data-path comparison diagrams, sequence diagrams, and benchmark methodology, see **[Overview, Comparisons & Use Cases](docs/overview.md)** and **[Performance Evaluation Report](docs/reports/performance-evaluation.md)** (Japanese docs).

## Key Use Cases

- **Dual-Boot Large AI Model Sharing**: `mmap` and load 10–100 GB GGUF / Safetensors models directly from Linux ext4 into Windows LM Studio / `llama.cpp` / ComfyUI with zero duplication (pair with `--overlay-fast` to isolate Windows-side caches without touching ext4).
- **ML Datasets / Video & 3D Asset Sharing**: Traverse large directories smoothly via a 16-shard positive/negative dentry cache and `FspGetDirInfoByName`.
- **External Linux NVMe / microSD Recovery**: Inspect JBD2 dirty journals and mount read-only to safely recover Raspberry Pi / Jetson / Steam Deck / Linux server drives.
- **Non-Destructive Embedded / VM Image (`.img`) Testing**: Isolate modifications in an NTFS Overlay (`--overlay-fast` / `--overlay-std`) while keeping the base `.img` untouched (offline CLI/GUI browsing works without WinFsp).
- **Fast Access to Stopped WSL2 (`ext4.vhdx`) Images**: Bypass `\\wsl.localhost` (`16.3 MB/s`) and read files 62x+ faster on random 4KB workloads from native Windows tools.

See [docs/overview.md](docs/overview.md#3-実践ユースケース) for command examples and operational caveats.

## Features

- **Upstream `e2fsprogs` (`libext2fs` `1.47.4`)**: Supports 64-bit blocks, ext4 extents (`EXT4_EXTENTS_FL`), 256B+ inodes (nanosecond timestamps, `crtime`), `metadata_csum` (CRC32C), HTree directories, and WinFsp Reparse Point symlinks (`IO_REPARSE_TAG_SYMLINK`).
- **2-Tier High-Speed WinFsp Pipeline**: Read-only mounts default to `FileInfoTimeout = INFINITE` (`CcCopyRead` / `Mm`) alongside `PassQueryDirectoryFileName = 1`, `FspGetDirInfoByName`, early `Marker` skipping, and single-pass Open/Write Stat.
- **RO Fast I/O Engine (`--ro-fast` default / `--overlay-fast`; use `--ro-std` / `--overlay-std` for standard path)**: Uses open-handle `cached_extents`, a 16-shard `extent_cache`, `O(log N)` binary search (extent-resolution layer shared with `--rw-fast` reads), and lockless parallel physical-sector reads (`win32_io_pread_direct`). Never used in RW modes (`--rw-std` / `--rw-fast`).
- **Non-Destructive NTFS Overlay Mount (`--overlay-fast` / `--overlay-std`)**: Keeps the lower ext4 volume strictly read-only while redirecting copy-up writes, new files, and whiteout deletions (`.wh.*`) to an NTFS folder with O(1) hash maps, v2 `.wh.__ext4_lower_id` guard, `--case-sensitive` (`FileCaseSensitiveInfo`) support, configurable POSIX ownership/permissions (`--uid`/`--gid`/`--inherit-owner`/`--fmode`/`--dmode`), and `overlay <status|diff|validate|export|reset>` management tools.
- **Native Windows Async I/O, Diagnostics & Safety Guards**: Eliminates `FileObject->Lock` contention via `FILE_FLAG_OVERLAPPED` + FLS events, performs 4KB RMW, enforces GPT/MBR/EBR partition boundary clamping, blocks unsafe RW mounts on dirty JBD2 journals (`--ro-fallback`) or unverified/unsupported ext4 features (`encrypt`/`verity`/`s_journal_dev`/`bigalloc`/`quota`/`project`/`orphan_present`/`casefold`/`ea_inode`/`largedir`) with explicit MMP diagnostics, guards Windows reserved names (`CON`/`NUL`/etc.), provides `version`, `fsck-lite` & `doctor` diagnostics with a WSL2 / source exclusive-lock precheck (`doctor --wsl-precheck`, `busy` sources report `can_mount_drive: false`), and verifies WinFsp/ext4 ownership on `unmount`.
- **Perfetto Tracing (`--trace`) & Zero-Patch `e2fsprogs`**: Exports lockless thread-local trace spans for [Perfetto UI](https://ui.perfetto.dev/) with zero overhead when off, while isolating MSVC compatibility shims in `compat/`.

## Quick Start

### 1. Build & Test

Run with **Visual Studio 2022**, **Python 3.x**, and optionally **.NET 10 SDK** (no WinFsp SDK required at build time):

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\build_and_test.ps1
```

See [Development, Build & Maintenance Guide](docs/guides/development.md) and [Testing & Verification Guide](docs/testing.md) for standalone GUI builds (`build_gui.ps1`), ASan / CRT leak checks / `/analyze` (`run_sanitizers.ps1`), and `e2fsprogs` sync scripts.

### 2. Install WinFsp (Required for Drive Mounting)

Offline inspection/file commands and the GUI File Browser work without WinFsp; drive mounting requires the **WinFsp** runtime (`Core`):

```powershell
winget install WinFsp.WinFsp
```

See [Usage Guide §1](docs/guides/usage.md#1-winfsp-ランタイムのインストール) for Chocolatey, `.msi` installers, and verification steps.

### 3. Launch GUI or Mount via CLI

- **Desktop GUI (`.\build\gui\ZeroExt4Gui.exe`)**: Auto-detects disks and `.img` files, inspects JBD2 journal status, warns before mounting active WSL2 `.vhdx` images, browses files with `Mode` and `UID:GID` metadata without WinFsp, switches RO / Overlay / RW modes (default `L:` drive preference, `--case-sensitive`, configurable POSIX `--uid`/`--gid`/`--fmode`/`--dmode`, English/Japanese UI, Dark/Light theme), displays live read/write throughput sparklines and cumulative totals, stays in the system tray, and communicates with `zeroext4.exe` over JSON / Named Event IPC without linking GPLv2 native code (standalone release ZIPs bundle the `.NET 10` runtime via Self-Contained publish per [ADR-0016](docs/adr/0016-gui-distribution-model.md), alongside a lightweight `-fd` ZIP).
- **CLI Examples**:

```powershell
# Inspect disks/images and mount Read-Only + RO Fast I/O (default)
zeroext4.exe list
zeroext4.exe inspect test.img
zeroext4.exe mount --source \\.\PhysicalDrive2 --partition 2 --mountpoint L:

# Non-destructive Overlay mount (ext4 stays RO; changes saved to NTFS Upperdir)
zeroext4.exe mount --source \\.\PhysicalDrive2 --partition 2 --mountpoint L: --overlay-fast D:\ext4_upper

# Direct Read-Write mount (--rw-std = upstream e2fsprogs, --rw-fast = experimental batched I/O) and safe unmount
zeroext4.exe mount --source \\.\PhysicalDrive2 --partition 2 --mountpoint L: --rw-std
zeroext4.exe unmount L:
```

See [Usage Guide](docs/guides/usage.md) for the complete GUI walkthrough, offline image commands (`mkfs` / `ls` / `cat` / `write`), and all CLI flags.

> [!WARNING]
> **Data-corruption risk in `--rw-std` / `--rw-fast` modes**: Direct Read-Write (`--rw-std` / `--rw-fast`) modifies ext4 metadata and data blocks directly via `libext2fs` without JBD2 transaction journaling. Unexpected process termination, power loss, or an edge-case bug during RW writes can corrupt the ext4 filesystem. Back up important data beforehand, or prefer `--overlay-fast` / `--overlay-std` to keep the underlying ext4 volume strictly Read-Only.

## Documentation

*(Engineering documents under `docs/` are primarily written in Japanese.)*

- **[Documentation Hub (`docs/README.md`)](docs/README.md)**
- **[Overview, Comparisons & Use Cases](docs/overview.md)**
- [Requirements Specification](docs/requirements.md)
- [Architecture Design](docs/architecture.md)
- [Architecture Decision Records (ADR)](docs/adr/README.md)
- [Detailed Design](docs/design/detailed-design.md)
- [Usage Guide](docs/guides/usage.md)
- [Development, Build & Maintenance Guide](docs/guides/development.md)
- [Testing & Verification Guide](docs/testing.md)
- [Performance Evaluation Report](docs/reports/performance-evaluation.md)
- [Perfetto Trace Analysis & Optimization Report](docs/reports/perfetto-trace-analysis.md)
- [Technical Comparison with Ext4Windows](docs/reports/ext4windows-comparison.md)
- [`--direct-io` / `--rw-fast-io` Integration Study](docs/reports/direct-io-rw-fast-io-integration-study.md)
- [Roadmap](docs/roadmap.md)
- [Changelog](CHANGELOG.md)
- [Contributing Guide](CONTRIBUTING.md)

## License

This project is licensed under the **GNU General Public License v2.0 (GPLv2)** due to linking with `e2fsprogs` (`libext2fs`). See [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for details.
