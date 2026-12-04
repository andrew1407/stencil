#include "MainWindow.hpp"
#include "CanvasWidget.hpp"
#include "zoomPan.hpp"
#include "pageFitCore.hpp"
#include "controlReveal.hpp"
#include "WrapRow.hpp"

#include <QScrollBar>
#include <QSignalBlocker>
#include <QComboBox>
#include <QCoreApplication>
#include <QLabel>
#include <QScrollArea>
#include <QTimer>

// Zoom, fit and the cursor-anchored zoom; the page size and units the pointer readout converts
// with, and the readout's idle line.

namespace stencil::gui {

  void MainWindow::setZoom(double scale, bool syncCombo, bool reveal) {
    scale = core::clampScale(scale);  // shared [ZOOM_MIN, ZOOM_MAX] bound (core/state/zoomPan)
    canvas->setScale(scale);
    if (syncCombo) {
      const QString pct = QString::number(qRound(scale * 100));   // the "%" is its own label (browser #zoom-input)
      // setEditText with NoInsert never appends list items; signals blocked so a programmatic zoom
      // does not re-trigger setZoom.
      QSignalBlocker block(zoom);
      zoom->setEditText(pct);
    }
    // The single debounced persistence path for every zoom route (browser zoom/pan.js persistZoom).
    parts.persistence.scheduleViewSave();
    parts.view.revealCanvasScrollbars(reveal);   // a zoom can grow/shrink the scrollable range — show it
  }

  void MainWindow::fitToWindow() {
    if (!canvas->hasImage()) return;
    // The room the toolbar leaves once its opening groups land, laid out now (browser zoom/pan.js fitScale over
    // settledContentHeight): fitted to the old height, the picture hung past the frame as the row wrapped.
    holdRevealedRow(wrapRowIn(findChild<QToolBar*>(QStringLiteral("mainToolbar"))));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    setZoom(parts.view.fitScale());
    parts.view.fitShown = canvas->getScale();
    // A first picture reflows the toolbar after its load fits it (browser zoom/pan.js fitToWindow):
    // the room is read again once that lands, and the fit follows it while nothing else moved the zoom.
    QTimer::singleShot(0, this, [this] { parts.view.followFit(); });
  }

  // Keeps the image pixel under the cursor fixed; mirrors zoom/pan.js zoomToward via
  // core::anchoredZoom.
  void MainWindow::setZoomAnchored(double newScale,
                                   const QPoint& cursorInViewport) {
    if (!canvas->hasImage()) return;   // a wheel or a pinch over the empty editor zooms nothing (browser control/state.js)
    const double oldScale = canvas->getScale();
    const double sl = scroll->horizontalScrollBar()->value();
    const double st = scroll->verticalScrollBar()->value();
    const auto z = core::anchoredZoom(sl, st, cursorInViewport.x(),
                                      cursorInViewport.y(), oldScale, newScale);
    setZoom(z.scale);
    parts.view.scrollTo(qRound(z.scrollLeft), qRound(z.scrollTop));
  }

  // The item data, never the label text (which carries the physical size and, while searching,
  // whatever was typed).
  QString MainWindow::pageSizeValue() const {
    return units.pageSize->currentData().toString();
  }

  core::PageSize MainWindow::currentPageDimensions() const {
    return core::pageDimensions(pageSizeValue().toStdString(),
                                canvas->imageWidth(), canvas->imageHeight(),
                                settings.customPageWidth,
                                settings.customPageHeight, model::pageFitOf(settings.pageFit));
  }

  // Raw pixel -> page (cm) under the fit, then the formula transform, as the browser's pixelToPageCoords
  // (pageMetrics.js). Both raw axes ride the context, so f(x) may read y and f(y) may read x.
  core::Point MainWindow::pageCoords(double imageX, double imageY) const {
    core::FormulaContext ctx = parts.view.formulaContext();
    const core::PageSize dims{ctx.pageWidthCm, ctx.pageHeightCm};
    core::Point raw = core::pixelToPageRaw(imageX, imageY, dims, canvas->imageWidth(), canvas->imageHeight());
    if (model::isPlaceFit(settings.pageFit)) {   // only a place fit has an offset or one shared scale
      const core::PageMap m = parts.view.pageMap();
      raw.x = m.ox + m.sx * imageX;
      raw.y = m.oy + m.sy * imageY;
    }
    ctx.x = raw.x;
    ctx.y = raw.y;
    core::Point p;
    p.x = core::FormulaParser::apply(settings.formulaX.toStdString(), 'x', raw.x,
                                     settings.allowFormulas, ctx);
    p.y = core::FormulaParser::apply(settings.formulaY.toStdString(), 'y', raw.y,
                                     settings.allowFormulas, ctx);
    return p;
  }

  // Inches scale cm by 1/2.54, millimetres by 10. Shared with the hover tooltip via core::buildTooltipRows.
  core::UnitFormat MainWindow::unitFormat() const {
    return {UnitsController::factor(settings.units), UnitsController::label(settings.units)};
  }

  void MainWindow::updateStatusIdle() {
    // Browser unitDisplay.js POINTER_OUTSIDE: a picture open and the pointer off it; nothing to read without one.
    status->setText(canvas && canvas->hasImage()
                        ? QStringLiteral("Pointer outside the image — move over it to read its coordinates") : QString());
  }

}  // namespace stencil::gui
