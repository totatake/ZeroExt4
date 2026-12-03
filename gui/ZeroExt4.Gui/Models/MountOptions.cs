using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Runtime.CompilerServices;
using ZeroExt4.Gui.Services;

namespace ZeroExt4.Gui.Models
{
    public enum MountMode
    {
        ReadOnly = 0,
        Overlay = 1,
        ReadWrite = 2,
    }

    public enum UpperDirCheckStatus
    {
        None = 0,
        WillCreate = 1,
        EmptyReady = 2,
        MatchingExisting = 3,
        NonEmptyUnmarked = 4,
        MismatchedLower = 5,
        InvalidPath = 6,
        CorruptMarker = 7,
        UnsupportedMarkerVersion = 8,
    }

    public sealed class UpperDirCheckResult
    {
        public UpperDirCheckStatus Status { get; init; }
        public string Message { get; init; } = string.Empty;
        public bool CanMount { get; init; }
    }

    public sealed class MountRequest
    {
        public string SourcePath { get; set; } = string.Empty;
        public uint PartitionNumber { get; set; }
        public string MountPoint { get; set; } = string.Empty;
        public MountMode Mode { get; set; } = MountMode.ReadOnly;
        public string OverlayUpperDir { get; set; } = string.Empty;
        public bool EnableDirectIo { get; set; } = true;
        public bool EnableRwFastIo { get; set; }
        public bool CaseSensitive { get; set; }
        public uint? CreateUid { get; set; }
        public uint? CreateGid { get; set; }
        public bool InheritOwner { get; set; }
        public string CreateFileModeOctal { get; set; } = "0644";
        public string CreateDirModeOctal { get; set; } = "0755";
        public uint CacheBlocks { get; set; } = 2048;
        public bool RoFallbackOnDirty { get; set; } = true;
        public bool ForceDirty { get; set; }
        public bool EnableDebugLog { get; set; }
        public string VolumeLabel { get; set; } = string.Empty;
        public bool AutoOpenExplorer { get; set; } = true;
        public string TraceOutputPath { get; set; } = string.Empty;
    }

    public sealed class ActiveMountInfo : INotifyPropertyChanged
    {
        public const int HistoryCapacity = 60;

        private readonly List<double> _readRateHistory = new List<double>(HistoryCapacity);
        private readonly List<double> _writeRateHistory = new List<double>(HistoryCapacity);
        private ulong _readBytes;
        private ulong _writeBytes;
        private long _readOps;
        private long _writeOps;
        private double _readBytesPerSec;
        private double _writeBytesPerSec;
        private int _historyVersion;
        private bool _isUnmounting;
        private string _statusText = LocalizationService.Get("Str_MountStatusActive");

        public string Id { get; init; } = string.Empty;
        public string SourcePath { get; init; } = string.Empty;
        public uint PartitionNumber { get; init; }
        public string MountPoint { get; init; } = string.Empty;
        public string VolumeLabel { get; init; } = string.Empty;
        public string ModeDisplay { get; init; } = string.Empty;
        public bool IsReadOnly { get; init; }
        public bool IsOverlay { get; init; }
        public string OverlayUpperDir { get; init; } = string.Empty;
        public bool DirectIoEnabled { get; init; }
        public bool FellBackToRo { get; init; }
        public int ProcessId { get; init; }
        public DateTime StartedAt { get; init; } = DateTime.Now;
        public string TraceOutputPath { get; init; } = string.Empty;
        public bool IsTracing => !string.IsNullOrWhiteSpace(TraceOutputPath);

        public ulong ReadBytes
        {
            get => _readBytes;
            set
            {
                if (_readBytes != value)
                {
                    _readBytes = value;
                    OnPropertyChanged();
                    OnPropertyChanged(nameof(ReadBytesFormatted));
                }
            }
        }

        public ulong WriteBytes
        {
            get => _writeBytes;
            set
            {
                if (_writeBytes != value)
                {
                    _writeBytes = value;
                    OnPropertyChanged();
                    OnPropertyChanged(nameof(WriteBytesFormatted));
                }
            }
        }

        public long ReadOps
        {
            get => _readOps;
            set
            {
                if (_readOps != value)
                {
                    _readOps = value;
                    OnPropertyChanged();
                }
            }
        }

        public long WriteOps
        {
            get => _writeOps;
            set
            {
                if (_writeOps != value)
                {
                    _writeOps = value;
                    OnPropertyChanged();
                }
            }
        }

        public double ReadBytesPerSec
        {
            get => _readBytesPerSec;
            set
            {
                if (Math.Abs(_readBytesPerSec - value) > 0.01)
                {
                    _readBytesPerSec = value;
                    OnPropertyChanged();
                    OnPropertyChanged(nameof(ReadRateFormatted));
                }
            }
        }

        public double WriteBytesPerSec
        {
            get => _writeBytesPerSec;
            set
            {
                if (Math.Abs(_writeBytesPerSec - value) > 0.01)
                {
                    _writeBytesPerSec = value;
                    OnPropertyChanged();
                    OnPropertyChanged(nameof(WriteRateFormatted));
                }
            }
        }

        public bool IsUnmounting
        {
            get => _isUnmounting;
            set
            {
                if (_isUnmounting != value)
                {
                    _isUnmounting = value;
                    OnPropertyChanged();
                }
            }
        }

        public string StatusText
        {
            get => _statusText;
            set
            {
                if (_statusText != value)
                {
                    _statusText = value;
                    OnPropertyChanged();
                }
            }
        }

        public string DisplayTitle =>
            string.IsNullOrWhiteSpace(VolumeLabel)
                ? $"{MountPoint}  (Part {PartitionNumber})"
                : $"{MountPoint}  ({VolumeLabel})";

        public string SourceSummary =>
            PartitionNumber == 0 ? SourcePath : $"{SourcePath} [Partition {PartitionNumber}]";

        public string ReadBytesFormatted => ByteFormatter.Format(ReadBytes);
        public string WriteBytesFormatted => ByteFormatter.Format(WriteBytes);
        public string ReadRateFormatted => ByteFormatter.FormatRate(ReadBytesPerSec);
        public string WriteRateFormatted => ByteFormatter.FormatRate(WriteBytesPerSec);
        public string DirectIoBadge => DirectIoEnabled ? "RO Fast I/O: ON" : "RO Fast I/O: OFF";

        public IReadOnlyList<double> ReadRateHistory => _readRateHistory;
        public IReadOnlyList<double> WriteRateHistory => _writeRateHistory;

        public int HistoryVersion
        {
            get => _historyVersion;
            private set
            {
                if (_historyVersion != value)
                {
                    _historyVersion = value;
                    OnPropertyChanged();
                }
            }
        }

        public double ReadRatePeakBytesPerSec => ComputeNiceScaleMax(_readRateHistory);
        public double WriteRatePeakBytesPerSec => ComputeNiceScaleMax(_writeRateHistory);
        public string ReadRatePeakFormatted => ByteFormatter.FormatRate(ReadRatePeakBytesPerSec);
        public string WriteRatePeakFormatted => ByteFormatter.FormatRate(WriteRatePeakBytesPerSec);

        public void RecordRateSample(double readBytesPerSec, double writeBytesPerSec)
        {
            double cleanRead = SanitizeRate(readBytesPerSec);
            double cleanWrite = SanitizeRate(writeBytesPerSec);

            AppendSample(_readRateHistory, cleanRead);
            AppendSample(_writeRateHistory, cleanWrite);

            ReadBytesPerSec = cleanRead;
            WriteBytesPerSec = cleanWrite;

            HistoryVersion++;
            OnPropertyChanged(nameof(ReadRatePeakBytesPerSec));
            OnPropertyChanged(nameof(ReadRatePeakFormatted));
            OnPropertyChanged(nameof(WriteRatePeakBytesPerSec));
            OnPropertyChanged(nameof(WriteRatePeakFormatted));
        }

        public static double ComputeNiceScaleMax(IReadOnlyList<double> samples)
        {
            const double MinScale = 64.0 * 1024.0;
            double maxVal = 0.0;
            if (samples != null)
            {
                for (int i = 0; i < samples.Count; i++)
                {
                    double v = samples[i];
                    if (!double.IsNaN(v) && !double.IsInfinity(v) && v > maxVal)
                    {
                        maxVal = v;
                    }
                }
            }
            if (maxVal <= MinScale)
            {
                return MinScale;
            }

            double[] niceSteps =
            {
                128.0 * 1024.0,
                256.0 * 1024.0,
                512.0 * 1024.0,
                1.0 * 1024.0 * 1024.0,
                2.0 * 1024.0 * 1024.0,
                5.0 * 1024.0 * 1024.0,
                10.0 * 1024.0 * 1024.0,
                25.0 * 1024.0 * 1024.0,
                50.0 * 1024.0 * 1024.0,
                100.0 * 1024.0 * 1024.0,
                250.0 * 1024.0 * 1024.0,
                500.0 * 1024.0 * 1024.0,
                1024.0 * 1024.0 * 1024.0,
                2.0 * 1024.0 * 1024.0 * 1024.0,
                5.0 * 1024.0 * 1024.0 * 1024.0,
                10.0 * 1024.0 * 1024.0 * 1024.0,
            };

            double padded = maxVal * 1.1;
            foreach (double step in niceSteps)
            {
                if (padded <= step)
                {
                    return step;
                }
            }
            return maxVal * 1.15;
        }

        private static double SanitizeRate(double rate)
        {
            if (double.IsNaN(rate) || double.IsInfinity(rate) || rate < 0.0)
            {
                return 0.0;
            }
            return rate;
        }

        private static void AppendSample(List<double> list, double value)
        {
            list.Add(value);
            if (list.Count > HistoryCapacity)
            {
                list.RemoveAt(0);
            }
        }

        public event PropertyChangedEventHandler? PropertyChanged;

        private void OnPropertyChanged([CallerMemberName] string? propertyName = null)
        {
            PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
        }
    }
}
