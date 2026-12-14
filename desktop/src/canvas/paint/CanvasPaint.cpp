#include "CanvasWidget.hpp"
#include "canvasPaintCache.hpp"
#include "markMetrics.hpp"
#include "pointerTuning.hpp"
#include "strokeDash.hpp"
#include "theme.hpp"

#include <QPaintEvent>
#include <QPen>

// paintEvent: the scene drawn at the zoom with the live marks, the rubber bands and the hold ghost
// over it; and where the compare divider sits under the pointer.

namespace stencil::gui {

  namespace {
    // A rubber band (the zoom rect, the rect draw; browser drawingApp.js): dashed accent, no fill.
    void dashedBand(QPainter& p, const QColor& accent, const QRectF& band) {
      QPen pen(accent);
      pen.setStyle(Qt::DashLine);
      pen.setWidth(1);
      p.setPen(pen);
      p.setBrush(Qt::NoBrush);
      p.drawRect(band.normalized());
    }
    // Hold-to-draw ghost segment from `a` (when there is one) and point at `cur` (renderer.js drawHoldPreview).
    void paintHoldGhost(QPainter& p, const QColor& base, double scale, const QPointF& cur, const core::Point* a,
                        double thickness, double pointSize) {
      p.save();   // image space under the zoom, like every other stroke
      p.scale(scale, scale);
      const pointerTuning::Table& tune = pointerTuning::table();
      if (a) {
        QColor line = base; line.setAlphaF(tune.holdGhostLineAlpha);
        const double width = std::max(1.0, thickness);
        QPen pen(line);
        pen.setWidthF(width);
        pen.setDashPattern(strokeDash::inPenUnits(tune.holdGhostDashPx, width));
        pen.setCapStyle(Qt::RoundCap);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawLine(QPointF(a->x, a->y), cur);
      }
      QColor dot = base; dot.setAlphaF(tune.holdGhostPointAlpha);
      p.setPen(Qt::NoPen);
      p.setBrush(dot);
      p.drawEllipse(cur, pointSize, pointSize);
      p.restore();
    }
  }  // namespace

  void CanvasWidget::paintEvent(QPaintEvent* event) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const Palette& pal = paintPalette(dark, accentKey, selGlow, hoverRing);
    if (image.isNull()) {
      idle.paint(p, pal, dark, accentKey);
      return;
    }
    if (!toolTip().isEmpty()) setToolTip(QString());
    // "original" shows the cropped+rotated original alone (a BLANK page keeps fill + tint); the
    // split modes render the edit and overlay the original on one half at the end.
    if (filterDirty) refreshFilter();
    const CompareMode compare = effectiveCompareMode();
    const QRectF target(0, 0, image.width() * scale, image.height() * scale);
    if (editPreview) {
      editPreview->paintPreview(p, scale);
      return;
    }
    if (cleanPreview) {   // the logo drag's clean view: the bare picture, nothing over it
      basePremul.draw(p, target, image);
      return;
    }
    if (compare == CompareMode::ORIGINAL) {
      basePremul.draw(p, target, compareBaseImage());
      return;
    }
    // A "none" filter leaves no filtered picture behind (rebuildFilteredImage).
    shownPremul.draw(p, target, filteredImage.isNull() ? image : filteredImage);
    // A split compare view is read-only: no selection glow, no hover/focus rings. A line whose
    // padded bounds miss the exposed rect would paint nothing there, so it is not stroked.
    const bool hl = compare == CompareMode::NONE;
    const QRect exposed = bounds.painting(event->rect());
    const LiveMarks marks = liveMarks();
    for (int i = 0; i < static_cast<int>(lines.size()); ++i)
      if (exposed.intersects(paintRect(i))) drawLineScaled(p, lines[i], i, scale, /*highlight=*/hl, &marks);
    if (exposed.intersects(lineRect(-1))) drawLineScaled(p, currentLine, -1, scale, /*highlight=*/hl, &marks);

    if (gesture.is(Gesture::ZOOM_RECT)) dashedBand(p, pal.accent, QRectF(gesture.zoomStart, gesture.zoomEnd));
    if (gesture.is(Gesture::RECT_DRAW)) dashedBand(p, pal.accent, QRectF(gesture.rectStart, gesture.rectEnd));

    // Transient.
    if (hold.hasPreview) {
      const QColor base(QString::fromStdString(
          currentLine.points.empty() && selectedLine()
              ? selectedLine()->color
              : defColor.toStdString()));
      paintHoldGhost(p, base, scale, QPointF(hold.preview.x, hold.preview.y), holdAnchor(), defThickness, defPointSize);
    }

    if (compare == CompareMode::VERTICAL || compare == CompareMode::HORIZONTAL)
      paintCompareSplit(p, compare, scale);
  }

  bool CanvasWidget::nearCompareDivider(const QPoint& widgetPos) const {
    if (!isSplitCompare()) return false;
    const double f = std::clamp(compareSplit, 0.0, 1.0);
    const double tol = markMetrics::table().dividerGrabSlackPx;
    if (compareMode == CompareMode::VERTICAL)
      return std::abs(widgetPos.x() - image.width() * scale * f) <= tol;
    return std::abs(widgetPos.y() - image.height() * scale * f) <= tol;
  }

}  // namespace stencil::gui
