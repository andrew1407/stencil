#include "MainWindow.hpp"
#include "EditorView.hpp"
#include "CanvasWidget.hpp"

#include <QScrollArea>
#include <algorithm>
#include <cmath>

// The zoom a rotate or flip keeps: the scale and the picture point centred in the viewport.
// Browser twin: ZoomPan.viewAnchor / restoreAnchor (js/core/zoom/pan.js).

namespace stencil::gui {

  // Unclamped: setZoom clamps it to the shared zoom range.
  double EditorView::fitScale() const {
    const QSize vp = w.scroll->viewport()->size();
    const double sx = double(vp.width()) / w.canvas->imageWidth();
    const double sy = double(vp.height()) / w.canvas->imageHeight();
    return std::min(sx, sy) * 0.95;
  }

  double EditorView::savedZoom() const {
    const double scale = w.canvas->getScale();
    return fitShown > 0 && scale == fitShown ? 0.0 : scale;
  }

  // A first picture reflows the toolbar after its load fits it: a picture still at that fit takes the new room;
  // a zoom the user chose is left alone (browser zoom/pan.js followFit).
  void EditorView::followFit() {
    if (!w.canvas->hasImage() || fitShown < 0 || w.canvas->getScale() != fitShown) return;
    const double fit = fitScale();
    if (std::abs(fit - fitShown) < 1e-6) return;
    w.setZoom(fit, true, /*reveal=*/false);
    fitShown = w.canvas->getScale();
  }

  EditorView::ViewAnchor EditorView::viewAnchor() const {
    ViewAnchor a;
    if (!w.canvas->hasImage()) return a;
    a.scale = w.canvas->getScale();
    a.fit = std::abs(a.scale - fitScale()) < 1e-6;
    const QSize vp = w.scroll->viewport()->size();
    a.x = (vp.width() / 2.0 - w.canvas->x()) / a.scale;
    a.y = (vp.height() / 2.0 - w.canvas->y()) / a.scale;
    return a;
  }

  void EditorView::restoreAnchor(const ViewAnchor& a) {
    if (!w.canvas->hasImage()) return;
    if (a.fit || a.scale <= 0) {
      w.fitToWindow();
      return;
    }
    w.setZoom(a.scale);
    const QSize vp = w.scroll->viewport()->size();
    const double s = w.canvas->getScale();
    scrollTo(qRound(a.x * s - vp.width() / 2.0), qRound(a.y * s - vp.height() / 2.0));
  }

}  // namespace stencil::gui
