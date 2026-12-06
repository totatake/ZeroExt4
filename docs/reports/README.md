# 評価・解析レポート

本ディレクトリは **ZeroExt4** の性能ベンチマーク実測結果、Perfetto トレース解析レポート、および他実装との技術比較レポートを格納します。

## レポート一覧

| レポート | 内容・計測前提 |
| :--- | :--- |
| [性能評価レポート](performance-evaluation.md) | Direct I/O 有無比較（WinFsp 実マウント / VFS インプロセス）および同一 NVMe SSD 5 方式横並び比較（Native NTFS / ZeroExt4 / WSL2 9P / Linux Kernel） |
| [Perfetto トレース解析・最適化レポート](perfetto-trace-analysis.md) | `--trace` 出力の定量ボトルネック解析および Step 1〜4 最適化の Before / After 実測検証 |
| [Ext4Windows との技術比較分析](ext4windows-comparison.md) | 同じ WinFsp + ext4 実装である `Ext4Windows` (`lwext4`) とのソースコード比較と ZeroExt4 高速化要因の整理 |
| [`--direct-io` と `--rw-fast-io` 実装統合検討](direct-io-rw-fast-io-integration-study.md) | 両機能のコアロジック所在、共有／重複／未共有コードの分析、4 モード性能根拠、統合案とオプション体系 (`--ro` / `--ro-fast-io` / `--rw-fast-io`) の推奨 |
| [`.NET` GUI 配布形態評価レポート](dotnet-distribution-evaluation.md) | `FD` / `FD-R2R` / `SC` / `SC-R2R` のサイズ・決定的 ZIP サイズ・`--self-test`・GUI 実ウィンドウ起動速度の実測評価（`PublishAot` 不採用根拠含む） |
