# Changelog

All notable changes to **ZeroExt4** will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [0.14.0] - 2026-12-06

### Added
- WSL2 / exclusive-access precheck in `doctor` (design: [docs/design/phase4-packaging/03-wsl2-precheck.md](docs/design/phase4-packaging/03-wsl2-precheck.md), requirement `REQ-F-012`):
  - `src/disk/source_lock_probe.{h,c}` — non-destructive shared-violation open test (`CreateFileW` with no share flags) reporting the source lock state as `free` / `busy` / `denied` / `unknown` (`ext4_probe_source_lock()`, `ext4_source_lock_state_name()`).
  - `src/disk/wsl_probe.{h,c}` — `wsl.exe --list --running --quiet` enumeration via `CreateProcessW` + `PeekNamedPipe` with a 3 s internal timeout (`ext4_probe_wsl_running()`, `ext4_parse_wsl_running_output()`, UTF-16LE / UTF-8 BOM decoding, bounded pipe read, `WSL_PROBE_MAX_NAMES` cap, and `truncated` / `timed_out` flags).
  - `cmd_doctor()` integration: automatic source probing for image-like sources (`.vhd` / `.vhdx` / `.img` / `.raw`) and `\\.\PhysicalDriveN`, new `--wsl-precheck` / `--no-wsl-precheck` flags, and a new `wsl` object in `doctor --json` output (`source_lock_state`, `wsl_running`, `conflict`, `severity`, `hint`, ...). A `busy` source is reported as `overall_status: error` with `can_mount_drive: false`; `denied` / `unknown` are warnings only.
  - 4 new CTest functions in `tests/test_partition_and_probe.c` (`test_source_lock_probe_free`, `test_source_lock_probe_busy`, `test_source_lock_probe_missing`, `test_wsl_probe_does_not_block`), bringing the suite to 7 suites / 66 test functions.
- GUI integration for WSL2 / source-lock prechecks (`gui/ZeroExt4.Gui/Models/DiskModels.cs`, `MainViewModel.cs`, `MainWindow.xaml.cs`, `Strings.{en,ja}.xaml`): `DoctorWslInfo`, `FormatDoctorSummary` WSL status line, pre-mount `.vhd`/`.vhdx` conflict confirmation dialog, and `Phase4_DoctorWslParsingAndSummary` in `ZeroExt4.Gui.Tests` (14 GUI tests total).
- Deterministic release packaging (`scripts/package_release.ps1` with fixed `1980-01-01T00:00:00Z` entry timestamps, ordinal path sorting, `.pdb`/test exclusions, and lowercase `.sha256` output) plus byte-for-byte reproducibility verification in `.github/workflows/release.yml`.
- `.NET` distribution evaluation (`scripts/evaluate_dotnet_distribution.ps1`, `-SelfContained` / `-ReadyToRun` switches in `scripts/build_gui.ps1`, default-false properties in `ZeroExt4.Gui.csproj`, [`docs/reports/dotnet-distribution-evaluation.md`](docs/reports/dotnet-distribution-evaluation.md), and [`ADR-0016`](docs/adr/0016-gui-distribution-model.md)): `.github/workflows/release.yml` now publishes standalone Self-Contained `ZeroExt4-<tag>-win-x64.zip` (`~71 MiB`) alongside lightweight Framework-Dependent `ZeroExt4-<tag>-win-x64-fd.zip` (`~0.7 MiB`).

## [0.13.3] - 2026-12-06

### Fixed
- Fixed `ext4_evaluate_mount_advice()` (`src/disk/superblock_probe.c`) leaving `mount_advice.rw_reason` empty on `EXT4_FEATURE_RO_COMPAT_BIGALLOC` volumes, and strengthened `test_space_calculation_and_rw_feature_gates` (`tests/test_partition_and_probe.c`) to assert non-empty `rw_reason` across all blocked RW features.
- Hardened recursive Overlay upperdir tree deletion (`overlay_delete_tree_w()` in `src/overlay/overlay_vfs.c`) with heap-allocated walk frames, a maximum recursion depth guard (`OV_MAX_WALK_DEPTH = 128`), and an NTFS directory Reparse Point non-recursion guard (`!(attrs & FILE_ATTRIBUTE_REPARSE_POINT)`).

### Changed
- Introduced internal header `src/overlay/overlay_internal.h` to unify marker constants, `overlay_win32_err_to_errno()`, `overlay_normalize_upper_dir_w()`, `overlay_join_child_norm()`, and `overlay_delete_tree_w()` between `overlay_vfs.c` and `overlay_tools.c`, removed the unused `copy_lower_tree_to_upper` forward declaration, and exposed `overlay_build_lower_identity_from_ctx()` (`src/overlay/overlay_vfs.h`) to remove duplicated lower-identity construction in `src/cli/main.c`.
- Simplified local helpers for v1/v2 marker verification (`src/overlay/overlay_vfs.c`), CLI `--uid`/`--gid`/`--inherit-owner`/`--fmode`/`--dmode` parsing and single-exit `cmd_overlay` cleanup (`src/cli/main.c`), and inode timestamp/stat refresh (`src/vfs/op_write.c`).

## [0.13.2] - 2026-12-06

### Changed
- Bumped unified CLI/GUI version metadata to `v0.13.2` (`CMakeLists.txt`, `gui/ZeroExt4.Gui/ZeroExt4.Gui.csproj`) and updated `test_cli_version_command` (`tests/test_cli_options.c`) to assert `ZEROEXT4_VERSION_STRING` dynamically.

### Documentation
- Synchronized `CHANGELOG.md`, `README.md`, `README.ja.md`, `AGENTS.md`, `docs/README.md`, `docs/roadmap.md`, `docs/requirements.md`, `docs/testing.md`, `docs/guides/usage.md`, `docs/guides/development.md`, `docs/design/detailed-design.md`, and `.github/ISSUE_TEMPLATE/bug_report.md` with all `v0.13.0`–`v0.13.2` features, the 6-mode mount options, GUI live telemetry, the default `ZeroExt4` volume label, and Phase 3.5 hardening changes.

## [0.13.1] - 2026-12-05

### Added
- Added `zeroext4 version [--json]` / `--version` / `-v` commands and version reporting inside `zeroext4 doctor` (`src/cli/main.c`), unified version metadata via `CMakeLists.txt` (`VERSION`), `src/common/zeroext4_version.h.in`, `src/cli/zeroext4.rc.in`, and `gui/ZeroExt4.Gui/ZeroExt4.Gui.csproj`, and release tag vs. project version validation in `.github/workflows/release.yml`.
- Added live read/write throughput time-series sparklines, cumulative write telemetry (`Total Written`), deduplicated header unmount actions, and an embedded multi-resolution `ZE` app/taskbar icon in `ZeroExt4Gui.exe` (with `ActiveMountTelemetry_DeduplicationAndIcon`, expanding GUI automated tests to 13).
- Added Phase 3.5 CTest coverage (`test_space_calculation_and_rw_feature_gates`, `test_cli_version_command`, and Overlay `statfs` `free_bytes <= total_bytes` assertions; 7 suites / 62 CTest functions total).

### Changed
- Defaulted unnamed ext4 volumes (empty `s_volume_name`) to volume label `ZeroExt4` instead of `ext4` (`src/driver/winfsp_driver.c`).
- Hardened Read-Write mount feature gates with ZeroExt4-verified masks (`src/disk/superblock_probe.c`, `src/vfs/op_init.c`) blocking unverified `bigalloc`, `quota`, `project`, `orphan_present`, `casefold`, `ea_inode`, and `largedir` on RW (`-ENOTSUP`) while preserving dirty-journal recovery policies (`EXT3_FEATURE_INCOMPAT_RECOVER` -> `-EROFS` / `--ro-fallback` / `--force-dirty`), added explicit MMP (`EXT4_FEATURE_INCOMPAT_MMP`) diagnostics, and replaced magic `0x0004U` with `EXT4_FEATURE_RO_COMPAT_BTREE_DIR_LEGACY`.

### Fixed
- Unified `total_bytes` / `free_bytes` space accounting (`ext4_compute_space_from_counts()`) across `src/disk/superblock_probe.c` (`inspect`) and `src/vfs/op_statfs.c` (`statfs`) including `s_r_blocks_count` and `s_overhead_clusters` without double-subtracting journal blocks, and fixed `overlay_vfs_statfs()` (`src/overlay/overlay_vfs.c`) so `total_bytes = lower_used + avail` and `0 <= free_bytes <= total_bytes`.
- Moved `cmd_cat` 64 KB buffer in `src/cli/main.c` to the heap to eliminate MSVC `/analyze` `C6262`.

## [0.13.0] - 2026-12-02

### Changed
- Unified `zeroext4 mount` mode and I/O selection into 6 mutually exclusive options (`src/cli/main.c`):
  - `--ro-fast` (default when omitted), `--ro-std`
  - `--rw-std`, `--rw-fast`
  - `--overlay-fast <ntfs_upper_dir>`, `--overlay-std <ntfs_upper_dir>`
- Updated GUI CLI argument generation (`gui/ZeroExt4.Gui/Services/ZeroExt4ArgBuilder.cs`) and UI strings (`Strings.en.xaml` / `Strings.ja.xaml`) to emit and reference the 6-option scheme (`--ro-fast` / `--ro-std`, `--rw-std` / `--rw-fast`, `--overlay-fast` / `--overlay-std`).
- Updated CTest `cli_options` (`tests/test_cli_options.c`), `ZeroExt4.Gui.Tests` (`gui/ZeroExt4.Gui.Tests/Program.cs`), `tests/bench_direct_io.c`, and PowerShell test/benchmark scripts (`scripts/bench_compare_ssd.ps1`, `scripts/run_winfsp_tests.ps1`, `scripts/verify_e2fsck_wsl.ps1`).

### Removed
- Completely removed the legacy `mount` flags `--ro`, `--rw`, `--overlay`, `--ro-fast-io`, `--no-ro-fast-io`, and `--rw-fast-io` (in addition to `--direct-io` / `--no-direct-io` removed in `v0.12.0`). Specifying any removed flag fails at argument parsing (`stage: "args"`, `-EINVAL`) with a migration error message (`doctor --overlay` and the `zeroext4 overlay` subcommand remain unchanged).

## [0.12.0] - 2026-12-01

### Added
- `--ro` mount option to make Read-Only mode explicit (same behaviour as the default; mutually exclusive with `--rw` and `--overlay`).
- `--ro-fast-io` / `--no-ro-fast-io` mount options replacing `--direct-io` / `--no-direct-io` for the default-on RO / `--overlay` extent-resolution read path (`src/cli/main.c`, `src/vfs/op_init.c`).
- `ro_fast_io` field in the `--json-events` `mounted` event and `ro_fast_io=on|off` in the human-readable mount banner (the existing `direct_io` field is kept for compatibility).
- New CTest suite `cli_options` (`tests/test_cli_options.c`, 2 test functions, 7 CTest suites / 60 functions total) verifying the new flag conflicts (`--ro` + `--rw`, `--ro` + `--overlay`, RO fast-io flags with `--rw`, `--rw-fast-io` without `--rw`) and explicit rejection of removed `--direct-io` / `--no-direct-io` options.
- `ext4_extent_extract_range()` and `ext4_extent_map_reset_stack()` (`src/extent/extent_map.{h,c}`) for stack-friendly (`inline_runs[8]`) range-limited extent extraction (`O(tree depth + runs in range)`), with 20-extent fragmented + sparse-hole unit coverage in `tests/test_extent_and_overlay.c`.

### Changed
- Consolidated the duplicated extent-tree walk / data read-write helpers into `src/extent/extent_walk.{h,c}` shared by `src/vfs/op_read.c`, `src/vfs/op_write.c` and `src/extent/extent_map.c`.
- `--rw --rw-fast-io` reads now resolve file data through the shared `ext4_extent_extract_range()` / `ext4_extent_pread_cached()` layer (`src/vfs/op_read.c`), eliminating per-read heap allocations for typical reads (`<= 8` runs) and redundant `ext2fs_read_inode_full()` calls.
- GUI mount arguments now pass `--no-ro-fast-io` (`gui/ZeroExt4.Gui/Services/ZeroExt4ArgBuilder.cs`), GUI labels / logs use the "RO Fast I/O" wording, and the `RO Fast I/O` option is hidden when Read-Write mode is selected (`gui/ZeroExt4.Gui/Views/MainWindow.xaml`).

### Removed
- Removed legacy `--direct-io` and `--no-direct-io` mount flags in favor of `--ro-fast-io` and `--no-ro-fast-io` (passing the removed flags fails at argument validation with `-EINVAL` and prints a migration message).

### Documentation
- Added [ADR-0015](docs/adr/0015-extent-resolution-single-layer-and-fast-io-options.md) recording the extent-resolution single-layer consolidation and the `--ro` / `--rw` / `--ro-fast-io` / `--no-ro-fast-io` / `--rw-fast-io` option scheme, and amended [ADR-0012](docs/adr/0012-lockless-direct-extent-io-ro-overlay-default.md) accordingly.
- Synchronized the "RO Fast I/O" wording and updated `2026-12-01` full-suite benchmark results (WinFsp 4-mode live mount, VFS single-layer RO/RW, and 5-way same-NVMe SSD comparison) across `README.md`, `README.ja.md`, `docs/overview.md`, and [performance-evaluation.md](docs/reports/performance-evaluation.md), and fixed the `ZeroExt4 (Default FastIO)` summary lookup key in `scripts/bench_compare_ssd.ps1`.
## [0.11.2] - 2026-11-29

### Fixed
- Canonicalized ancestor directory and existing-entry casing in CI `--overlay` mode (`src/overlay/overlay_vfs.c`, [ADR-0014](docs/adr/0014-overlay-ancestor-case-normalization.md)): `overlay_resolve_impl()` now resolves each path component in priority order **Upper NTFS > Lower ext4 (`ext4_vfs_lower_stat_with_name`) > caller leaf** (preserving caller target-leaf casing during `overlay_vfs_rename`), preventing uppercase Windows paths from creating permanent uppercase Upperdir directory trees, `.wh.*` markers, or Explorer / `overlay diff` / `overlay export` path mismatches. Note: any pre-existing uppercase Upperdir trees created prior to this fix can be reset via `zeroext4 overlay reset --upper <dir> --yes`.

### Added
- Added `test_overlay_ancestor_case_normalization` in `tests/test_extent_and_overlay.c` (58 CTest functions total).

### Changed
- Updated `docs/roadmap.md` with refined Phase 4 packaging/WSL2 precheck items and Phase 5A–5C roadmap (JBD2 / `--rw-fast-io` promotion criteria / POSIX gaps / WinFsp dirnotify & callbacks), and synchronized release documentation to `v0.11.2`.

## [0.11.1] - 2026-11-28

### Fixed
- Fixed case-insensitive directory-open failures when a real directory (e.g., `AAA` / `ZZZ`) and a case-colliding symlink pointing to it (`aaa -> AAA` / `zzz -> ZZZ`) coexist in the same parent directory (`src/vfs/op_init.c`, `src/overlay/overlay_vfs.c`):
  - Added `leaf_canonical` tracking and `all_ci_unique` guards in `ext4_vfs_lookup_locked_ex()` / `dentry_cache` so mixed-case ancestor lookups never cache unverified exact matches as case-insensitive wildcards (`exact_only = 0`), preventing `STATUS_REPARSE_POINT_NOT_RESOLVED` loops.
  - Scoped `overlay_assign_ino()` (`ov_find_by_path_for_assign_locked()`) by `lower_ino` to prevent symlink/directory inode aliasing under case-insensitive mounts, and resolved Lower directories using the actual Upper directory leaf casing after copy-up in `overlay_resolve_impl()`.

### Changed
- Bundled `docs/guides/usage.md` in the Windows release ZIP archive (`.github/workflows/release.yml`) so `README.md` / `README.ja.md` links resolve offline after extraction.
- Added regression tests (`test_ci_dir_and_self_symlink_dentry_cache`, `test_overlay_ci_dir_and_self_symlink`, `test_winfsp_ci_dir_and_self_symlink_reparse`; 57 CTest functions total) and synchronized release documentation to `v0.11.1`.

## [0.11.0] - 2026-11-28

### Added
- **Phase 1 — Safety & Diagnostics**:
  - Extended `zeroext4 inspect` / `list --json` diagnostics with `partition_uuid`, readable feature-flag arrays (`feature_compat_names`, `feature_incompat_names`, `feature_ro_compat_names`), `last_mount_time`, `last_fsck_time`, `fsck_error_count`, `metadata_csum_enabled`, `sb_checksum_valid`, and `mount_advice` (`read_only_allowed`, `overlay_allowed`, `read_write_allowed`, `recommended_mode`, `reasons`), plus automatic RW suppression / RO preset fallback in `ZeroExt4Gui.exe` (`MountAdvice.ReadWriteAllowed == false`).
  - Added `zeroext4 doctor` CLI subcommand and GUI Diagnostics panel integration to check WinFsp runtime status/version, process elevation, target volume health, and `--overlay` upperdir compatibility in one command.
  - Upgraded `.wh.__ext4_lower_id` to v2 format (`v2;uuid=...;blocks=...;bsize=...;part_uuid=...;part_off=...;part_size=...;cs=...`) to detect cloned `.img`/VHDX volumes and layout mismatches while maintaining v1 backward compatibility; rejected non-empty unmarked upperdirs (`-ENOTEMPTY`), corrupted markers (`-EINVAL`), and unknown future marker versions (`-ENOTSUP`).
- **Phase 2 — Overlay Operations, Scalability & Namespace**:
  - Added `zeroext4 overlay <status|diff|validate|export|reset> --upper <dir>` CLI subcommands (`src/overlay/overlay_tools.c`)—including POSIX USTAR `.tar` export with `manifest.json`—along with preview, `.tar` export, and confirmed reset actions in `ZeroExt4Gui.exe`.
  - Replaced linear `O(N)` overlay inode/path maps with dynamically resizing bidirectional hash tables (`O(1)` lookup with shared-lock fast path) and deterministic hash-derived synthetic inodes (`0x80000000U+`) preserved across remounts and renames (`src/overlay/overlay_vfs.c`), plus pre-copyup tree sizing, NTFS free-space validation (`-ENOSPC`), and partial-copy rollback (`measure_lower_tree_copyup`).
  - Added WinFsp Reparse Point symlink pass-through (`IO_REPARSE_TAG_SYMLINK`, `ResolveReparsePoints`, `GetReparsePoint`, `SetReparsePoint`, `DeleteReparsePoint`) with POSIX-absolute-to-volume-relative translation, directory symlink post-processing, 16-hop loop guard, host-escape blocking, and overlay lower readlink/whiteout support (blocking symlink copy-up/creation/rename with `-ENOTSUP`).
  - Added Windows namespace safety guards (`src/common/win_namespace.c`) blocking creation, rename, and overlay copy-up of Windows reserved device names (`CON`, `NUL`, `AUX`, `PRN`, `COM1..9`, `LPT1..9` including extensions), forbidden characters, and trailing dots/spaces while keeping lower RO reads accessible, plus deterministic case-insensitive collision resolution (exact match -> lexicographical minimum -> lowest inode) with `stat_ci_collisions` tracking.
- **Phase 3 — ext4 Compatibility, Read-Only `fsck-lite` & Stateless RW Policy**:
  - Added explicit detection and RW guards for unsupported/restricted ext4 features (`s_journal_dev` external journal, `encrypt` / `fscrypt`, `verity`, `shared_blocks`, unknown `incompat`/`ro_compat` bits) across `superblock_probe`, `mount_advice`, `ext4_vfs_mount`, and `inspect`, plus `--ignore-csum-errors` for RO / `--overlay` rescue mounts (rejected under `--rw` with `-EINVAL`).
  - Added non-destructive 4-pass read-only ext4 consistency diagnostics (`zeroext4 fsck-lite`, `src/disk/fsck_lite.c`) and GUI integration (`ZeroExt4CoreClient.RunFsckLiteAsync`) checking superblocks, block group descriptors, bitmaps, extent trees / duplicate blocks, directory entries, orphan chains, and JBD2 headers without modifying the image/disk.
  - Added configurable **POSIX Ownership & Permissions** (`--uid`, `--gid`, `--inherit-owner`, `--fmode`, `--dmode`, and `--mode` on offline `write`/`mkdir`) across VFS, CLI (`mount`, `write`, `mkdir`, `overlay diff`/`export`), and `ZeroExt4Gui.exe` (Advanced Options + per-volume preset persistence), including `setgid` directory GID/bit inheritance, `UID:GID` output in `zeroext4 stat` / `ls --json` / `overlay diff --json`, a `UID:GID` column in the GUI File Browser (`LsEntry.OwnerFormatted`), and USTAR `.tar` owner/mode metadata during `overlay export`.
  - Expanded test coverage to 54 CTest functions and 12 GUI automated tests (including `test_ext4_format_boundaries_phase3`, `test_rw_standard_stateless_coherence`, `test_fsck_lite_clean_and_corruptions`, `test_create_uid_gid_modes_and_inheritance`, `test_overlay_tools_status_diff_validate_export_reset`, `test_overlay_case_only_rename`, `test_winfsp_symlink_reparse_points_and_namespace_guards`, `test_winfsp_overlay_case_only_rename`, and `Phase3_FsckLiteArgsAndLiveIntegration`).

### Fixed
- Fixed case-only renames in `--overlay` mode (`src/overlay/overlay_vfs.c`, `src/driver/winfsp_driver.c`): `overlay_vfs_rename()` now compares the actual on-disk leaf casing instead of returning early on `_stricmp` matches, skips `-EEXIST`/self-deletion (`delete_tree_w`) and self-whiteout (`.wh.<old_leaf>`) traps on case-insensitive NTFS, omits `MOVEFILE_REPLACE_EXISTING` on directory/case-only renames, and updates `FspGetDirInfoByName_impl` via `overlay_vfs_stat_with_name()` to report actual stored filename casing.

### Changed
- Formalized the stateless upstream `libext2fs` (`ext2fs_file_open` -> I/O -> `ext2fs_file_close`) reference policy for default `--rw` mounts (keeping custom batch optimizations strictly gated behind opt-in `--rw --rw-fast-io`), and fixed `inline_data` read clamping to `EXT2_I_SIZE` in `ext4_vfs_standard_read_fallback_locked()` (`src/vfs/op_read.c`).
- Re-measured all 4 I/O modes and same-NVMe-SSD 5-backend benchmarks on the current codebase (`2026-11-28`), clarified `--rw-fast-io` vs default modes in [`docs/reports/performance-evaluation.md`](docs/reports/performance-evaluation.md), and synchronized figures and version references to `v0.11.0` across `README.md`, `README.ja.md`, `docs/overview.md`, `docs/reports/ext4windows-comparison.md`, `docs/reports/perfetto-trace-analysis.md`, `docs/roadmap.md`, `docs/testing.md`, `docs/requirements.md`, `docs/architecture.md`, `docs/design/detailed-design.md`, and `SECURITY.md`.

## [0.10.2] - 2026-11-28

### Fixed
- Hardened `--rw-fast-io` crash/error consistency and guard symmetry: write physical data blocks before inserting new extent metadata in `src/vfs/op_write.c` (with partial-write block/inode-block-count rollback on error so exposed extents never point at stale disk data), symmetrized `EXT2_INODE_SIZE` / `EXT4_EXTENTS_FL` / `EXT4_INLINE_DATA_FL` / `EXT4_ENCRYPT_FL` guards across both `src/vfs/op_read.c` and `src/vfs/op_write.c`, and unconditionally invalidated the `win32_io` cache slot on write errors in `src/io/win32_io.c` to prevent stale dirty cache retention on partial I/O failure.

### Added
- Added configurable `ZEROEXT4_FSX_SEED` / `ZEROEXT4_FSX_OPS` overrides to `test_rw_fast_io_fsx_fuzzer` and a new 2 GiB / 4 GiB sparse-boundary & `EXT2_FEATURE_RO_COMPAT_LARGE_FILE` integration test (`test_rw_fast_io_large_file_4gb_sparse_boundary`) in `tests/test_vfs_operations.c` (40 CTest functions total).
- Extended `scripts/verify_e2fsck_wsl.ps1` with `-RandOps` / `-RandSeed` live Win32 `FileStream` randomized write/truncate/rename workload (`rand_fsx.bin`) verified against WSL2 `e2fsck -fn`, Linux kernel `mount -t ext4 -o loop,ro` SHA-256, and ZeroExt4 RO Direct Extent I/O readback.

## [0.10.1] - 2026-11-27

### Added
- Added opt-in `--rw-fast-io` mount option across VFS (`ext4_mount_config_t.enable_rw_fast_io`), CLI (`zeroext4 mount --rw --rw-fast-io`, rejected outside `--rw`), WPF GUI (`MainWindow.xaml` / `MainViewModel` / `ZeroExt4ArgBuilder` / `VolumePreset` / localized strings / `ArgBuilder` tests), WinFsp callback E2E test (`test_winfsp_rw_fast_io_e2e` including `ConstrainedIo` / `WriteToEndOfFile` / `SetFileSize` / `Overwrite` / `SetDelete` / RO Direct I/O readback), bidirectional WSL2 Linux kernel verification script (`scripts/verify_e2fsck_wsl.ps1`: real `mount -t ext4 -o loop` + `e2fsck -fn` + RO SHA-256 verification), WinFsp official test suite runner (`scripts/run_winfsp_tests.ps1`: 45/45 applicable `winfsp-tests-x64.exe --fuse-external` tests + post-test `e2fsck -fn` passing on both `--rw` and `--rw --rw-fast-io`), and unit tests (`test_rw_batched_extent_write_and_read_coherence`, `test_rw_extent_tree_split_reverse_and_fsck_integrity`, `test_rw_uninit_extent_fallback_and_truncate_stress`, `test_rw_fast_io_multileaf_hole_boundary_write_and_read`, `test_rw_fast_io_fsx_fuzzer`, and 10-thread `test_rw_fast_io_concurrent_rw_stress`; 39 CTest functions total).

### Fixed
- Fixed multi-leaf extent-tree (`eh_depth >= 1`) hole-boundary navigation in `--rw-fast-io` (`src/vfs/op_write.c`, `src/vfs/op_read.c`): replaced `EXT2_EXTENT_NEXT_LEAF` after `ext2fs_extent_goto()` (whose `EXT2_EXTENT_DOWN` leaves interior `visit_num == 0`) with explicit sibling/ancestor traversal (`find_next_leaf_after()`), preventing overlapping extent insertion on cross-leaf hole writes, preventing silent zero-reads across leaf-boundary holes, and unconditionally restoring handle level to `left_ext` on `EXT2_ET_EXTENT_NO_NEXT`.
- Fixed `FspRename_impl` directory-replacement semantics (`src/driver/winfsp_driver.c`): reject replacing a different existing directory when `ReplaceIfExists` is set with `STATUS_ACCESS_DENIED` (matching Windows/WinFsp `rename_test` semantics, with regression coverage in `test_winfsp_interface_e2e`), and hardened `FspWrite_impl` `ConstrainedIo` length clamping against addition overflow.

### Changed
- Restored strict upstream `e2fsprogs` (`ext2fs_file_read` / `ext2fs_file_write`) behavior by default for `--rw` and `--no-direct-io` mounts so custom extent read/write logic is only active when `--rw --rw-fast-io` is explicitly requested (aligned zero-copy `win32_aligned_write`, batched `win32_zeroout`, and 64-slot `icache` remain active within the standard `libext2fs` I/O layer).
- Updated `zeroext4_bench.exe --rw-bench` to benchmark both default `--rw` (`e2fsprogs`: `241.4 MB/s` Seq 1MB write, `887.2 MB/s` 8T read) and `--rw --rw-fast-io` (`4,091.9 MB/s` Seq 1MB write, `32,879.9 MB/s` 8T read), and synchronized documentation and version references to `v0.10.1`.

## [0.10.0] - 2026-11-27

### Added
- Added `--rw-bench` mode to `zeroext4_bench.exe` (`tests/bench_direct_io.c`) and RW integrity/coherence tests (`test_rw_batched_extent_write_and_read_coherence`, `test_rw_extent_tree_split_reverse_and_fsck_integrity`, `test_rw_uninit_extent_fallback_and_truncate_stress`) with `verify_ext4_image_integrity()` in `tests/test_vfs_operations.c` (35 CTest functions total).

### Changed
- Accelerated `--rw` and standard (`--no-direct-io`) extent I/O while keeping Direct Extent I/O strictly RO/Overlay-only: added contiguous extent-batched multi-block writes with error-path `inode_dirty` flushing (`src/vfs/op_write.c`), parallel multi-block standard reads releasing `ctx->fs_lock` across `io_channel_read_blk64` under `ctx->rwlock (Shared)` (`src/vfs/op_read.c`), zero-copy aligned writes and batched `win32_zeroout` (`src/io/win32_io.c`), 64-slot `libext2fs` `icache`, and acquire loads for `cached_extents` / `dentry_cache->epoch` (`src/vfs/op_init.c`, `src/vfs/op_read.c`) — improving Standard Cold NVMe Seq 1MB from `75.2` to `1,433.5 MB/s` (19.1x), WinFsp live mount `--no-direct-io` 1MB Seq from `675.8` to `2,739.8 MB/s` (4.05x), and VFS 8T Seq 64KB from `838.7` to `23,314.0 MB/s` (27.8x), with RW 1MB Seq writes reaching `4,184.5 MB/s`.
- Re-evaluated same-SSD / WinFsp live mount / VFS / `--rw` benchmarks and synchronized version references (`v0.10.0`), supported versions in `SECURITY.md`, issue template examples, and documentation indices across `README.md`, `README.ja.md`, `docs/README.md`, `docs/overview.md`, `docs/roadmap.md`, `docs/testing.md`, `docs/reports/performance-evaluation.md`, and `docs/reports/ext4windows-comparison.md`.

## [0.9.0] - 2026-11-26

### Added
- Added technical source-level comparison report against `Ext4Windows` (`v1.3.0` / `31b83e2`) in [`docs/reports/ext4windows-comparison.md`](docs/reports/ext4windows-comparison.md), linked from `README.md`, `README.ja.md`, `docs/README.md`, `docs/overview.md`, and `docs/reports/README.md`.

### Changed
- **Breaking**: Renamed the project, executables, build targets, CMake options, GUI solution/projects, and settings path from `ZeroExt` to `ZeroExt4` (`zeroext.exe` -> `zeroext4.exe`, `zeroext_bench.exe` -> `zeroext4_bench.exe`, `zeroext_tests.exe` -> `zeroext4_tests.exe`, `zeroext_core` -> `zeroext4_core`, `ZEROEXT_*` -> `ZEROEXT4_*` CMake options, `ZeroExtGui.exe` -> `ZeroExt4Gui.exe`, `gui/ZeroExt.sln` -> `gui/ZeroExt4.sln`, `gui/ZeroExt.Gui*` -> `gui/ZeroExt4.Gui*`, `%LOCALAPPDATA%\ZeroExt\gui_settings.json` -> `%LOCALAPPDATA%\ZeroExt4\gui_settings.json`, `ZeroExt-<tag>-win-x64.zip` -> `ZeroExt4-<tag>-win-x64.zip`, `zeroext_crash.dmp` -> `zeroext4_crash.dmp`).
- Synchronized version references (`v0.9.0`), supported versions in `SECURITY.md`, issue template examples, and documentation indices across `README.md`, `README.ja.md`, `docs/README.md`, `docs/roadmap.md`, `docs/design/detailed-design.md`, and `docs/reports/ext4windows-comparison.md`.

## [0.8.1] - 2026-11-25

### Added
- Added [`docs/guides/README.md`](docs/guides/README.md) hub and [`docs/guides/development.md`](docs/guides/development.md) to separate developer build, `e2fsprogs` upstream sync, benchmark, and Perfetto tracing procedures from end-user instructions.

### Changed
- Standardized H1 titles, `## N.` / `### N.M` section numbering, and 1:1 index link labels across `docs/` and root hubs (`docs/README.md`, `docs/adr/README.md`, `docs/design/README.md`, `docs/reports/README.md`).
- Migrated requirement IDs in `docs/requirements.md` (and `ADR-0010`) from `FR-*` / `NFR-*` to `REQ-F-001..011` / `REQ-NF-001..004`, reflecting `ZeroExt4Gui.exe`, `--case-sensitive`, and safe `unmount`.
- Streamlined `README.md` and `README.ja.md` with strict 1:1 section/link parity and synchronized benchmark figures in `README.md`, `README.ja.md`, and `docs/overview.md` to the `78cd744` (`e2fsprogs 1.47.4`) evaluation.
- Updated `docs/architecture.md` (added `ZeroExt4Gui.exe` IPC boundary and `src/trace/`), `docs/design/detailed-design.md` (32-shard CLOCK / 16-shard `extent_cache` / `cached_extents`), `docs/roadmap.md` (removed duplicated completed sections and updated `ADR-0013` anchor), and `docs/reports/perfetto-trace-analysis.md` (reframed as a completed optimization report).

## [0.8.0] - 2026-11-23

### Added
- Added `--case-sensitive` mount mode in CLI (`zeroext4 mount`) and `ZeroExt4Gui.exe` Advanced Options, enabling NTFS per-directory `FileCaseSensitiveInfo` on `--overlay` upperdirs and its subdirectories.
- Added `:cs` suffix to `.wh.__ext4_lower_id` markers in case-sensitive overlay upperdirs to block accidental mixing with case-insensitive mounts.
- Added pre-mount upperdir validation (`IsDirectoryCaseSensitive`), `_cs` suffix in suggested overlay paths, and translated GUI error diagnostics (`winerr=145`, `winerr=5`, unsupported volumes) in `MountErrorTranslator`.
- Added native unit tests (`test_case_sensitive_coexistence`, `test_overlay_case_sensitive_upperdir`) and GUI tests for `--case-sensitive` arg building, `:cs` upperdir validation, and error translations.

### Changed
- Prioritized drive letter `L:` first (`L:..Z:`, `E:..K:`, `D:`) in `DriveLetterService` and standardized CLI usage, GUI hints, and documentation examples on `L:`.
- Clarified GUI header language selector labels (`🌐 Auto (JA)` / `🌐 Auto (EN)` / `🌐 English` / `🌐 日本語`).

### Fixed
- Themed WPF `ComboBox` and `ComboBoxItem` dropdown popups in `Controls.xaml` so Dark mode no longer renders white text on a white popup background.
- Moved "Add Image..." and "New Image..." buttons to the left sidebar footer (`UniformGrid`) to prevent right-edge header clipping of the theme toggle button.

## [0.7.0] - 2026-11-22

### Changed
- Standardized the OSS repository layout and engineering documentation structure: organized `docs/` into lowercase kebab-case paths (`docs/README.md`, `docs/overview.md`, `docs/design/`, `docs/reports/`, `docs/guides/`, `docs/testing.md`, `docs/roadmap.md`) and extracted `ADR-001` through `ADR-013` into individual records under `docs/adr/`.
- Split `.github/workflows/ci.yml` into dedicated CI (`ci.yml`) and tag release (`.github/workflows/release.yml`) workflows.

### Added
- Added `CHANGELOG.md`, `CONTRIBUTING.md`, `SECURITY.md`, `AGENTS.md`, `.github/ISSUE_TEMPLATE/`, and `.github/PULL_REQUEST_TEMPLATE.md`.

## [0.6.0] - 2026-11-21

### Fixed
- Added WinFsp/ext4 target verification (`QueryDosDeviceW` / `GetVolumeInformationW`) in CLI `zeroext4 unmount` and `ZeroExt4Gui` residual-drive cleanup to prevent accidental detachment of non-ZeroExt4 volumes.
- Expanded `winfsp_callbacks` and `ZeroExt4.Gui.Tests` coverage with safe-unmount target validation tests.

## [0.5.0] - 2026-11-21

### Changed
- Upgraded bundled upstream `e2fsprogs` (`libext2fs`) from `1.47.2` to `1.47.4` (`scripts/update_e2fsprogs.ps1`), adding `fs_lock` serialization around shared `fs->icache` state and re-evaluating same-SSD NTFS / ZeroExt4 / WSL2 benchmarks.
- Excluded `zeroext4_bench.exe` from GitHub Release archives.
- Updated the multi-phase project roadmap covering safety guards, Overlay diff management, `fsck-lite`, and distribution.

### Added
- Added live English/Japanese localization (`i18n`) switching in `ZeroExt4Gui.exe` (`Strings.en.xaml`, `Strings.ja.xaml`, `LocalizationService`) and localization completeness tests.

## [0.4.0] - 2026-11-21

### Added
- Added GitHub Actions CI (`ci.yml`) with Visual Studio toolchain auto-discovery (`scripts/find_vs.ps1`) and automated GitHub Release packaging on `v*.*.*` tags.
- Added bilingual English `README.md` paired with Japanese `README.ja.md`.
- Added GPLv2 `LICENSE`, `THIRD_PARTY_NOTICES.md`, and `.gitignore` for open-source release.

## [0.3.0] - 2026-11-21

### Added
- Added lockless thread-local Perfetto Chrome Trace Event profiling (`--trace`, `--trace-events`, `src/trace/perfetto_trace.c`) and quantitative bottleneck analysis report.
- Added AddressSanitizer (`ZEROEXT4_ENABLE_ASAN`), MSVC Debug CRT heap leak check (`ZEROEXT4_ENABLE_LEAK_CHECK`), `/analyze` static code analysis (`ZEROEXT4_ENABLE_ANALYZE`), orchestrated by `scripts/run_sanitizers.ps1`, plus concurrent RW and dentry-invalidation stress tests.

### Changed
- Completed Step 1–4 I/O and metadata performance optimizations: `FILE_FLAG_OVERLAPPED` + FLS events eliminating kernel `FileObject->Lock` serialization, `FileInfoTimeout = INFINITE` default on Read-Only mounts for NT Cache Manager (`CcCopyRead`) cooperation, 32-shard CLOCK `win32_io` cache, 16-shard `extent_cache` + open-handle extent caching, 16-shard positive/negative dentry cache, `FspGetDirInfoByName` fast lookup, and single-pass `ext4_vfs_open_stat` / `ext4_vfs_write_stat`.

## [0.2.0] - 2026-11-19

### Added
- Added desktop GUI mount manager `ZeroExt4Gui.exe` (`gui/ZeroExt4.Gui/`, .NET 10 WPF) and `ZeroExt4.Gui.Tests` with zero external NuGet dependencies.
- Added loosely coupled JSON / Named Event IPC modes (`--json`, `--json-events`, `--stop-event`, `--stats-interval`) on `zeroext4.exe` so the WPF GUI never links GPLv2 `libext2fs` directly.

## [0.1.0] - 2026-11-19

### Added
- Initial **ZeroExt4** (`zeroext4.exe`) release built on upstream `e2fsprogs` (`libext2fs`) + `WinFsp`.
- Implemented lockless Direct Extent I/O engine (`src/extent/`, enabled by default for Read-Only and `--overlay`), non-destructive NTFS Overlay VFS (`--overlay` with `.wh.__ext4_lower_id` lower-volume guard), Dirty Journal safety protection, and `UmFileContextIsUserContext2 = 1` per-open handle context tracking.
- Added Direct I/O benchmark tool (`tests/bench_direct_io.c`) and same-SSD NTFS / ZeroExt4 / WSL2 comparison suite (`scripts/bench_compare_ssd.ps1`).

[Unreleased]: https://github.com/totatake/ZeroExt4/compare/v0.14.0...HEAD
[0.14.0]: https://github.com/totatake/ZeroExt4/compare/v0.13.3...v0.14.0
[0.13.3]: https://github.com/totatake/ZeroExt4/compare/v0.13.2...v0.13.3
[0.13.2]: https://github.com/totatake/ZeroExt4/compare/v0.13.1...v0.13.2
[0.13.1]: https://github.com/totatake/ZeroExt4/compare/v0.13.0...v0.13.1
[0.13.0]: https://github.com/totatake/ZeroExt4/compare/v0.12.0...v0.13.0
[0.12.0]: https://github.com/totatake/ZeroExt4/compare/v0.11.2...v0.12.0
[0.11.2]: https://github.com/totatake/ZeroExt4/compare/v0.11.1...v0.11.2
[0.11.1]: https://github.com/totatake/ZeroExt4/compare/v0.11.0...v0.11.1
[0.11.0]: https://github.com/totatake/ZeroExt4/compare/v0.10.2...v0.11.0
[0.10.2]: https://github.com/totatake/ZeroExt4/compare/v0.10.1...v0.10.2
[0.10.1]: https://github.com/totatake/ZeroExt4/compare/v0.10.0...v0.10.1
[0.10.0]: https://github.com/totatake/ZeroExt4/compare/v0.9.0...v0.10.0
[0.9.0]: https://github.com/totatake/ZeroExt4/compare/v0.8.1...v0.9.0
[0.8.1]: https://github.com/totatake/ZeroExt4/compare/v0.8.0...v0.8.1
[0.8.0]: https://github.com/totatake/ZeroExt4/compare/v0.7.0...v0.8.0
[0.7.0]: https://github.com/totatake/ZeroExt4/compare/v0.6.0...v0.7.0
[0.6.0]: https://github.com/totatake/ZeroExt4/compare/v0.5.0...v0.6.0
[0.5.0]: https://github.com/totatake/ZeroExt4/compare/v0.4.0...v0.5.0
[0.4.0]: https://github.com/totatake/ZeroExt4/compare/v0.3.0...v0.4.0
[0.3.0]: https://github.com/totatake/ZeroExt4/compare/v0.2.0...v0.3.0
[0.2.0]: https://github.com/totatake/ZeroExt4/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/totatake/ZeroExt4/releases/tag/v0.1.0
