#include "MainWindow.hpp"
#include "EditorView.hpp"
#include <QLabel>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QToolButton>
#include <algorithm>
#include "naturalPage.hpp"
#include "pageFitCore.hpp"
#include "CanvasWidget.hpp"
#include "pageSizeCombo.hpp"
#include "RemoteSyncController.hpp"
#include "../../support/control/reveal/controlReveal.hpp"

// Page size and units: the page metrics, the unit-driven inputs and the hover readout.

namespace stencil::gui {

  // Items, data and selection are untouched, so no change handlers fire.
  void EditorView::applyUnitToPageCombo() {
    if (!w.units.pageSize) return;
    fillPageSizeCombo(w.units.pageSize, /*includeCustom=*/true, w.settings.units);
  }

  // What the f(x,y) names resolve to: the page in cm, the image in pixels — absent until one
  // is open, so IMAGE_WIDTH / IMAGE_HEIGHT stay unknown — and the active display unit.
  core::FormulaContext EditorView::formulaContext() const {
    const auto dims = w.currentPageDimensions();
    core::FormulaContext ctx;
    ctx.pageWidthCm = dims.width;
    ctx.pageHeightCm = dims.height;
    if (w.canvas->hasImage()) {
      ctx.imageWidth = w.canvas->imageWidth();
      ctx.imageHeight = w.canvas->imageHeight();
    }
    ctx.unit = UnitsController::canonicalUnit(w.settings.units).toStdString();
    return ctx;
  }

  // Raw px→cm per axis (not the formula path), independent of the display unit — mirrors
  // browser/js/core/settings/units.js layoutLineLengthCm. 0 when nothing is measurable.
  double EditorView::currentLineLengthCm() const {
    const core::PageMap m = pageMap();   // a place fit's one scale; otherwise pxToCm's two
    const UnitsController::Scale scale{m.sx, m.sy};
    if (!scale.measurable()) return 0.0;
    const auto sumLine = [&](const core::Line& ln) {
      double t = 0.0;
      const auto& pts = ln.points;
      for (std::size_t i = 1; i < pts.size(); ++i)
        t += UnitsController::segmentCm(pts[i].x - pts[i - 1].x, pts[i].y - pts[i - 1].y, scale);
      return t;
    };
    double total = 0.0;
    for (const auto& ln : w.canvas->getLines()) total += sumLine(ln);
    if (!w.canvas->getCurrentLine().points.empty()) total += sumLine(w.canvas->getCurrentLine());
    return total;
  }

  void EditorView::stampCanvasMeta(core::ProjectMeta& meta) const {
    const bool hasImg = w.canvas->hasImage();
    meta.imageW = hasImg ? w.canvas->imageWidth() : 0;
    meta.imageH = hasImg ? w.canvas->imageHeight() : 0;
    meta.lineLengthCm = currentLineLengthCm();
  }

  core::PageMap EditorView::pageMap() const {
    return core::pageMapping(w.currentPageDimensions(), w.canvas->imageWidth(), w.canvas->imageHeight(),
                             model::pageFitOf(w.settings.pageFit), model::pageAnchorOf(w.settings.pageAnchor));
  }

  // Model values stay in cm; signals blocked so the programmatic setValue does not feed back.
  void EditorView::applyUnitToPageInputs() {
    if (!w.units.customW || !w.units.customH) return;
    const auto u = w.unitFormat();
    const int decimals = UnitsController::decimalsFor(w.settings.units);
    // Display units: the 500 cm cap reads 5000 in mm; inches keep the bare 500.
    const double maxV = 500.0 * std::max(1.0, u.factor);
    QSignalBlocker bw(w.units.customW), bh(w.units.customH);
    for (QDoubleSpinBox* box : {w.units.customW, w.units.customH}) {
      box->setDecimals(decimals);
      box->setRange(0.1, maxV);
    }
    w.units.customW->setValue(w.settings.customPageWidth * u.factor);
    w.units.customH->setValue(w.settings.customPageHeight * u.factor);
  }

  void EditorView::syncUnitControls() {
    const int idx = UnitsController::indexOf(w.settings.units);
    if (w.units.unitCm && w.units.unitMm && w.units.unitIn) {
      QSignalBlocker bc(w.units.unitCm), bm(w.units.unitMm), bi(w.units.unitIn);
      w.units.unitCm->setChecked(idx == 0);
      w.units.unitMm->setChecked(idx == 1);
      w.units.unitIn->setChecked(idx == 2);
    }
    if (w.units.unitCombo) {
      QSignalBlocker b(w.units.unitCombo);
      w.units.unitCombo->setCurrentIndex(idx);
    }
    syncPageFitControls();
  }

  void EditorView::applyUnits(const QString& code) {
    const QString c = UnitsController::canonicalUnit(code);
    if (w.settings.units == c) return;
    w.settings.units = c;
    w.persistSettings();
    syncUnitControls();
    applyUnitToPageCombo();  // page-format labels re-render in the new unit
    applyUnitToPageInputs();
    onHovered(lastHoverX, lastHoverY);  // status bar + live tooltip
    w.onSelectionChanged();                 // selection panel rows
  }

  // Status mirrors the browser status bar: Pixel / Page / To edge, in brackets, in the active
  // unit.
  void EditorView::onHovered(double imageX, double imageY) {
    // No image, or a cache replay while the cursor is off the canvas (NaN — see lastHoverX): keep
    // the bar empty.
    if (!w.canvas->hasImage() || std::isnan(imageX) || std::isnan(imageY)) {
      w.updateStatusIdle();
      return;
    }
    lastHoverX = imageX;
    lastHoverY = imageY;
    const auto page = w.pageCoords(imageX, imageY);
    const auto dims = w.currentPageDimensions();
    const auto u = w.unitFormat();
    const QString lbl = QString::fromStdString(u.label);
    w.status->setText(
        // Browser parity (panel/unitDisplay.js): dot separators, one space each side as HTML collapses them.
        QString("Pixel (%1, %2) \u00b7 Page (%3, %4) %5 \u00b7 To edge (%6, %7) %5")
            .arg(qRound(imageX))
            .arg(qRound(imageY))
            .arg(page.x * u.factor, 0, 'f', 2)
            .arg(page.y * u.factor, 0, 'f', 2)
            .arg(lbl)
            .arg((dims.width - page.x) * u.factor, 0, 'f', 2)
            .arg((dims.height - page.y) * u.factor, 0, 'f', 2));
  }

  void EditorView::onPageSizeChanged() {
    // A viewer's host project keeps the page its layout carries (pair §6b): the combo goes back to it.
    if (w.pageSizeValue() != w.settings.pageSize && !w.viewerRefusal(true).isEmpty()) {
      const QSignalBlocker block(w.units.pageSize);
      w.units.pageSize->setCurrentIndex(w.units.pageSize->findData(w.settings.pageSize));
      return;
    }
    const bool custom = w.pageSizeValue() == "custom";
    revealControls(w.units.customGroup, custom);
    w.settings.pageSize = w.pageSizeValue();
    const core::PageSize page = naturalPageCm(w.pageSizeValue(), w.settings.customPageWidth, w.settings.customPageHeight);
    w.canvas->setPageCm(page.width, page.height);
    w.persistSettings();
    onHovered(lastHoverX, lastHoverY);
    w.onSelectionChanged();  // refresh panel cm for the new page size (GAP-2)
    w.remoteSync->scheduleRemotePush();  // page format rides the layout — push to peers
  }

  void EditorView::onPageFitChanged() {
    const QString fit = w.tools.pageFit->currentData().toString();
    const QString anchor = w.tools.pageAnchor->currentData().toString();
    const bool moved = fit != w.settings.pageFit || anchor != w.settings.pageAnchor;
    // A viewer keeps the fit its host's layout carries (pair §6b).
    if (moved && !w.viewerRefusal(true).isEmpty()) return syncPageFitControls();
    core::EditorMemento framed = w.canvas->memento();   // the step on screen, framed for the old fit
    framed.pageFit = w.settings.pageFit.toStdString();
    w.settings.pageFit = fit;
    w.settings.pageAnchor = anchor;
    syncPageFitControls();
    if (!moved) return;
    w.canvas->takeHistoryStep(framed);   // re-frames a default crop to the new fit, no undo step
    w.persistSettings();
    onHovered(lastHoverX, lastHoverY);
    w.onSelectionChanged();
    w.remoteSync->scheduleRemotePush();
  }

  void EditorView::applyPageFit(const QString& fit, const QString& anchor) {
    if (!w.tools.pageFit || !w.tools.pageAnchor) return;
    {
      const QSignalBlocker bf(w.tools.pageFit), ba(w.tools.pageAnchor);
      w.tools.pageFit->setCurrentIndex(w.tools.pageFit->findData(model::canonicalPageFit(fit)));
      if (!anchor.isEmpty()) w.tools.pageAnchor->setCurrentIndex(w.tools.pageAnchor->findData(model::canonicalPageAnchor(anchor)));
    }
    onPageFitChanged();
  }

  void EditorView::syncPageFitControls() {
    if (!w.tools.pageFit || !w.tools.pageAnchor) return;
    {
      const QSignalBlocker bf(w.tools.pageFit), ba(w.tools.pageAnchor);
      w.tools.pageFit->setCurrentIndex(w.tools.pageFit->findData(model::canonicalPageFit(w.settings.pageFit)));
      w.tools.pageAnchor->setCurrentIndex(w.tools.pageAnchor->findData(model::canonicalPageAnchor(w.settings.pageAnchor)));
    }
    w.canvas->setPageFit(model::canonicalPageFit(w.settings.pageFit));
    revealControls(w.tools.pageAnchor, model::isPlaceFit(w.settings.pageFit));
    if (w.tools.cropBtn)
      revealControls(w.tools.cropBtn, w.parts.toolbarBuilder.sectionButtonVisible(w.acts.crop, w.tools.cropBtn));
  }

  // The browser's wireFormulaInputs commit: on settle, Enter, focus-out or a programmatic set —
  // never per keystroke.
  void EditorView::validateAndApplyFormulas() {
    // A focus-out commit also arrives during destruction, when the controllers are gone. Same
    // guard as the chat dock.
    if (w.tearingDown) return;
    if (w.tools.formulaCommitTimer) w.tools.formulaCommitTimer->stop();   // a direct call pre-empts the pause
    const QString fx = w.tools.formulaX->text().trimmed();
    const QString fy = w.tools.formulaY->text().trimmed();
    if ((fx != w.settings.formulaX || fy != w.settings.formulaY) && !w.viewerRefusal(true).isEmpty()) {
      const QSignalBlocker bx(w.tools.formulaX), by(w.tools.formulaY);   // the host's formulas stand (pair §6b)
      w.tools.formulaX->setText(w.settings.formulaX);
      w.tools.formulaY->setText(w.settings.formulaY);
      return;
    }
    const core::FormulaContext ctx = formulaContext();
    const bool okX = core::FormulaParser::validate(fx.toStdString(), ctx);
    const bool okY = core::FormulaParser::validate(fy.toStdString(), ctx);
    w.tools.formulaError->setVisible(!okX || !okY);
    if (okX && okY) {
      w.settings.formulaX = fx;
      w.settings.formulaY = fy;
      w.persistSettings();
      onHovered(lastHoverX, lastHoverY);
      w.onSelectionChanged();  // refresh panel cm with the new formulas (GAP-2)
      w.remoteSync->scheduleRemotePush();  // formulas ride the layout — push to peers
    }
  }
}  // namespace stencil::gui
