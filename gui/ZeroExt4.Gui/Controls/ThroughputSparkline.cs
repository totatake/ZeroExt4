using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Media;

namespace ZeroExt4.Gui.Controls
{
    public sealed class ThroughputSparkline : FrameworkElement
    {
        public static readonly DependencyProperty SamplesProperty =
            DependencyProperty.Register(
                nameof(Samples),
                typeof(IReadOnlyList<double>),
                typeof(ThroughputSparkline),
                new FrameworkPropertyMetadata(null, FrameworkPropertyMetadataOptions.AffectsRender));

        public static readonly DependencyProperty SampleVersionProperty =
            DependencyProperty.Register(
                nameof(SampleVersion),
                typeof(int),
                typeof(ThroughputSparkline),
                new FrameworkPropertyMetadata(0, FrameworkPropertyMetadataOptions.AffectsRender));

        public static readonly DependencyProperty MaxCapacityProperty =
            DependencyProperty.Register(
                nameof(MaxCapacity),
                typeof(int),
                typeof(ThroughputSparkline),
                new FrameworkPropertyMetadata(60, FrameworkPropertyMetadataOptions.AffectsRender));

        public static readonly DependencyProperty ScaleMaxProperty =
            DependencyProperty.Register(
                nameof(ScaleMax),
                typeof(double),
                typeof(ThroughputSparkline),
                new FrameworkPropertyMetadata(65536.0, FrameworkPropertyMetadataOptions.AffectsRender));

        public static readonly DependencyProperty StrokeBrushProperty =
            DependencyProperty.Register(
                nameof(StrokeBrush),
                typeof(Brush),
                typeof(ThroughputSparkline),
                new FrameworkPropertyMetadata(Brushes.DodgerBlue, FrameworkPropertyMetadataOptions.AffectsRender));

        public static readonly DependencyProperty GridLineBrushProperty =
            DependencyProperty.Register(
                nameof(GridLineBrush),
                typeof(Brush),
                typeof(ThroughputSparkline),
                new FrameworkPropertyMetadata(Brushes.LightGray, FrameworkPropertyMetadataOptions.AffectsRender));

        public ThroughputSparkline()
        {
            SnapsToDevicePixels = true;
            IsHitTestVisible = false;
        }

        public IReadOnlyList<double>? Samples
        {
            get => (IReadOnlyList<double>?)GetValue(SamplesProperty);
            set => SetValue(SamplesProperty, value);
        }

        public int SampleVersion
        {
            get => (int)GetValue(SampleVersionProperty);
            set => SetValue(SampleVersionProperty, value);
        }

        public int MaxCapacity
        {
            get => (int)GetValue(MaxCapacityProperty);
            set => SetValue(MaxCapacityProperty, value);
        }

        public double ScaleMax
        {
            get => (double)GetValue(ScaleMaxProperty);
            set => SetValue(ScaleMaxProperty, value);
        }

        public Brush StrokeBrush
        {
            get => (Brush)GetValue(StrokeBrushProperty);
            set => SetValue(StrokeBrushProperty, value);
        }

        public Brush GridLineBrush
        {
            get => (Brush)GetValue(GridLineBrushProperty);
            set => SetValue(GridLineBrushProperty, value);
        }

        protected override void OnRender(DrawingContext dc)
        {
            base.OnRender(dc);

            double width = ActualWidth;
            double height = ActualHeight;
            if (width <= 2.0 || height <= 2.0)
            {
                return;
            }

            const double padTop = 4.0;
            const double padBottom = 3.0;
            double plotHeight = Math.Max(1.0, height - padTop - padBottom);
            double bottomY = padTop + plotHeight;

            Brush gridBrush = GridLineBrush ?? Brushes.LightGray;
            var gridPen = new Pen(gridBrush, 1.0)
            {
                DashStyle = new DashStyle(new[] { 3.0, 3.0 }, 0.0)
            };
            gridPen.Freeze();
            var basePen = new Pen(gridBrush, 1.0);
            basePen.Freeze();

            double midY = Math.Round(padTop + plotHeight * 0.5) + 0.5;
            double alignedBottomY = Math.Round(bottomY) - 0.5;
            dc.DrawLine(gridPen, new Point(0.0, midY), new Point(width, midY));
            dc.DrawLine(basePen, new Point(0.0, alignedBottomY), new Point(width, alignedBottomY));

            IReadOnlyList<double>? samples = Samples;
            if (samples == null || samples.Count == 0)
            {
                return;
            }

            int capacity = Math.Max(2, MaxCapacity);
            int count = samples.Count;
            double scaleMax = ScaleMax;
            if (double.IsNaN(scaleMax) || double.IsInfinity(scaleMax) || scaleMax <= 0.0)
            {
                scaleMax = 65536.0;
            }

            double stepX = width / (capacity - 1);
            int startSlot = Math.Max(0, capacity - count);
            int firstIdx = Math.Max(0, count - capacity);

            var points = new List<Point>(count - firstIdx);
            for (int i = firstIdx; i < count; i++)
            {
                double val = samples[i];
                if (double.IsNaN(val) || double.IsInfinity(val) || val < 0.0)
                {
                    val = 0.0;
                }
                double ratio = Math.Clamp(val / scaleMax, 0.0, 1.0);
                int slot = startSlot + (i - firstIdx);
                double x = (count == 1) ? width - 2.0 : Math.Min(width, slot * stepX);
                double y = bottomY - (ratio * plotHeight);
                points.Add(new Point(x, y));
            }

            Brush strokeBrush = StrokeBrush ?? Brushes.DodgerBlue;
            Color accentColor = (strokeBrush is SolidColorBrush scb) ? scb.Color : Colors.DodgerBlue;

            var fillBrush = new LinearGradientBrush
            {
                StartPoint = new Point(0.0, 0.0),
                EndPoint = new Point(0.0, 1.0),
                GradientStops = new GradientStopCollection
                {
                    new GradientStop(Color.FromArgb(65, accentColor.R, accentColor.G, accentColor.B), 0.0),
                    new GradientStop(Color.FromArgb(8, accentColor.R, accentColor.G, accentColor.B), 1.0),
                }
            };
            fillBrush.Freeze();

            if (points.Count >= 2)
            {
                var areaGeo = new StreamGeometry();
                using (StreamGeometryContext sgc = areaGeo.Open())
                {
                    sgc.BeginFigure(new Point(points[0].X, bottomY), isFilled: true, isClosed: true);
                    sgc.LineTo(points[0], isStroked: false, isSmoothJoin: false);
                    for (int i = 1; i < points.Count; i++)
                    {
                        sgc.LineTo(points[i], isStroked: false, isSmoothJoin: true);
                    }
                    sgc.LineTo(new Point(points[^1].X, bottomY), isStroked: false, isSmoothJoin: false);
                }
                areaGeo.Freeze();
                dc.DrawGeometry(fillBrush, null, areaGeo);

                var lineGeo = new StreamGeometry();
                using (StreamGeometryContext sgc = lineGeo.Open())
                {
                    sgc.BeginFigure(points[0], isFilled: false, isClosed: false);
                    for (int i = 1; i < points.Count; i++)
                    {
                        sgc.LineTo(points[i], isStroked: true, isSmoothJoin: true);
                    }
                }
                lineGeo.Freeze();

                var linePen = new Pen(strokeBrush, 1.75)
                {
                    LineJoin = PenLineJoin.Round,
                    StartLineCap = PenLineCap.Round,
                    EndLineCap = PenLineCap.Round
                };
                linePen.Freeze();
                dc.DrawGeometry(null, linePen, lineGeo);
            }
            else if (points.Count == 1)
            {
                double x0 = Math.Max(0.0, width - Math.Max(12.0, stepX));
                double y0 = points[0].Y;
                var singlePen = new Pen(strokeBrush, 1.75)
                {
                    StartLineCap = PenLineCap.Round,
                    EndLineCap = PenLineCap.Round
                };
                singlePen.Freeze();
                dc.DrawLine(singlePen, new Point(x0, y0), points[0]);
            }

            Point latest = points[^1];
            double dotX = Math.Clamp(latest.X, 2.5, Math.Max(2.5, width - 2.5));
            double dotY = Math.Clamp(latest.Y, 2.5, Math.Max(2.5, height - 2.5));
            dc.DrawEllipse(strokeBrush, null, new Point(dotX, dotY), 2.5, 2.5);
        }
    }
}
