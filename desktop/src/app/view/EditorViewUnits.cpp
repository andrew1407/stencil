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
    if (!hooks.units->pageSize) return;
    fillPageSizeCombo(hooks.units->pageSize, /*includeCustom=*/true, hooks.settings->units);
  }

  // What the f(x,y) names resolve to: the page in cm, the image in pixels — absent until one
  // is open, so IMAGE_WIDTH / IMAGE_HEIGHT stay unknown — and the active display unit.
  core::FormulaContext EditorView::formulaContext() const {
    const auto dims = hooks.currentPageDimensions();
    core::FormulaContext ctx;
    ctx.pageWidthCm = dims.width;
    ctx.pageHeightCm = dims.height;
    if (hooks.canvas()->hasImage()) {
      ctx.imageWidth = hooks.canvas()->imageWidth();
      ctx.imageHeight = hooks.canvas()->imageHeight();
    }
    ctx.unit = UnitsController::canonicalUnit(hooks.settings->units).toStdString();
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
    for (const auto& ln : hooks.canvas()->getLines()) total += sumLine(ln);
    if (!hooks.canvas()->getCurrentLine().points.empty()) total += sumLine(hooks.canvas()->getCurrentLine());
    return total;
  }

  void EditorView::stampCanvasMeta(core::ProjectMeta& meta) const {
    const bool hasImg = hooks.canvas()->hasImage();
    meta.imageW = hasImg ? hooks.canvas()->imageWidth() : 0;
    meta.imageH = hasImg ? hooks.canvas()->imageHeight() : 0;
    meta.lineLengthCm = currentLineLengthCm();
  }

  core::PageMap EditorView::pageMap() const {
    return core::pageMapping(hooks.currentPageDimensions(), hooks.canvas()->imageWidth(), hooks.canvas()->imageHeight(),
                             model::pageFitOf(hooks.settings->pageFit), model::pageAnchorOf(hooks.settings->pageAnchor));
  }

  // Model values stay in cm; signals blocked so the programmatic setValue does not feed back.
  void EditorView::applyUnitToPageInputs() {
    if (!hooks.units->customW || !hooks.units->customH) return;
    const auto u = hooks.unitFormat();
    const int decimals = UnitsController::decimalsFor(hooks.settings->units);
    // Display units: the 500 cm cap reads 5000 in mm; inches keep the bare 500.
    const double maxV = 500.0 * std::max(1.0, u.factor);
    QSignalBlocker bw(hooks.units->customW), bh(hooks.units->customH);
    for (QDoubleSpinBox* box : {hooks.units->customW, hooks.units->customH}) {
      box->setDecimals(decimals);
      box->setRange(0.1, maxV);
    }
    hooks.units->customW->setValue(hooks.settings->customPageWidth * u.factor);
    hooks.units->customH->setValue(hooks.settings->customPageHeight * u.factor);
  }

  void EditorView::syncUnitControls() {
    const int idx = UnitsController::indexOf(hooks.settings->units);
    if (hooks.units->unitCm && hooks.units->unitMm && hooks.units->unitIn) {
      QSignalBlocker bc(hooks.units->unitCm), bm(hooks.units->unitMm), bi(hooks.units->unitIn);
      hooks.units->unitCm->setChecked(idx == 0);
      hooks.units->unitMm->setChecked(idx == 1);
      hooks.units->unitIn->setChecked(idx == 2);
    }
    if (hooks.units->unitCombo) {
      QSignalBlocker b(hooks.units->unitCombo);
      hooks.units->unitCombo->setCurrentIndex(idx);
    }
    syncPageFitControls();
  }

  void EditorView::applyUnits(const QString& code) {
    const QString c = UnitsController::canonicalUnit(code);
    if (hooks.settings->units == c) return;
    hooks.settings->units = c;
    hooks.persistSettings();
    syncUnitControls();
    applyUnitToPageCombo();  // page-format labels re-render in the new unit
    applyUnitToPageInputs();
    onHovered(lastHoverX, lastHoverY);  // status bar + live tooltip
    hooks.onSelectionChanged();                 // selection panel rows
  }

  // Status mirrors the browser status bar: Pixel / Page / To edge, in brackets, in the active
  // unit.
  void EditorView::onHovered(double imageX, double imageY) {
    // No image, or a cache replay while the cursor is off the canvas (NaN — see lastHoverX): keep
    // the bar empty.
    if (!hooks.canvas()->hasImage() || std::isnan(imageX) || std::isnan(imageY)) {
      hooks.updateStatusIdle();
      return;
    }
    lastHoverX = imageX;
    lastHoverY = imageY;
    const auto page = hooks.pageCoords(imageX, imageY);
    const auto dims = hooks.currentPageDimensions();
    const auto u = hooks.unitFormat();
    const QString lbl = QString::fromStdString(u.label);
    hooks.status()->setText(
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
    if (hooks.pageSizeValue() != hooks.settings->pageSize && !hooks.viewerRefusal(true).isEmpty()) {
      const QSignalBlocker block(hooks.units->pageSize);
      hooks.units->pageSize->setCurrentIndex(hooks.units->pageSize->findData(hooks.settings->pageSize));
      return;
    }
    const bool custom = hooks.pageSizeValue() == "custom";
    revealControls(hooks.units->customGroup, custom);
    hooks.settings->pageSize = hooks.pageSizeValue();
    const core::PageSize page = naturalPageCm(hooks.pageSizeValue(), hooks.settings->customPageWidth, hooks.settings->customPageHeight);
    hooks.canvas()->setPageCm(page.width, page.height);
    hooks.persistSettings();
    onHovered(lastHoverX, lastHoverY);
    hooks.onSelectionChanged();  // refresh panel cm for the new page size (GAP-2)
    hooks.remoteSync()->scheduleRemotePush();  // page format rides the layout — push to peers
  }

  void EditorView::onPageFitChanged() {
    const QString fit = hooks.tools->pageFit->currentData().toString();
    const QString anchor = hooks.tools->pageAnchor->currentData().toString();
    const bool moved = fit != hooks.settings->pageFit || anchor != hooks.settings->pageAnchor;
    // A viewer keeps the fit its host's layout carries (pair §6b).
    if (moved && !hooks.viewerRefusal(true).isEmpty()) return syncPageFitControls();
    core::EditorMemento framed = hooks.canvas()->memento();   // the step on screen, framed for the old fit
    framed.pageFit = hooks.settings->pageFit.toStdString();
    hooks.settings->pageFit = fit;
    hooks.settings->pageAnchor = anchor;
    syncPageFitControls();
    if (!moved) return;
    hooks.canvas()->takeHistoryStep(framed);   // re-frames a default crop to the new fit, no undo step
    hooks.persistSettings();
    onHovered(lastHoverX, lastHoverY);
    hooks.onSelectionChanged();
    hooks.remoteSync()->scheduleRemotePush();
  }

  void EditorView::applyPageFit(const QString& fit, const QString& anchor) {
    if (!hooks.tools->pageFit || !hooks.tools->pageAnchor) return;
    {
      const QSignalBlocker bf(hooks.tools->pageFit), ba(hooks.tools->pageAnchor);
      hooks.tools->pageFit->setCurrentIndex(hooks.tools->pageFit->findData(model::canonicalPageFit(fit)));
      if (!anchor.isEmpty()) hooks.tools->pageAnchor->setCurrentIndex(hooks.tools->pageAnchor->findData(model::canonicalPageAnchor(anchor)));
    }
    onPageFitChanged();
  }

  void EditorView::syncPageFitControls() {
    if (!hooks.tools->pageFit || !hooks.tools->pageAnchor) return;
    {
      const QSignalBlocker bf(hooks.tools->pageFit), ba(hooks.tools->pageAnchor);
      hooks.tools->pageFit->setCurrentIndex(hooks.tools->pageFit->findData(model::canonicalPageFit(hooks.settings->pageFit)));
      hooks.tools->pageAnchor->setCurrentIndex(hooks.tools->pageAnchor->findData(model::canonicalPageAnchor(hooks.settings->pageAnchor)));
    }
    hooks.canvas()->setPageFit(model::canonicalPageFit(hooks.settings->pageFit));
    revealControls(hooks.tools->pageAnchor, model::isPlaceFit(hooks.settings->pageFit));
    if (hooks.tools->cropBtn)
      revealControls(hooks.tools->cropBtn, hooks.toolbarBuilder->sectionButtonVisible(hooks.acts->crop, hooks.tools->cropBtn));
  }

  // The browser's wireFormulaInputs commit: on settle, Enter, focus-out or a programmatic set —
  // never per keystroke.
  void EditorView::validateAndApplyFormulas() {
    // A focus-out commit also arrives during destruction, when the controllers are gone. Same
    // guard as the chat dock.
    if (hooks.tearingDown()) return;
    if (hooks.tools->formulaCommitTimer) hooks.tools->formulaCommitTimer->stop();   // a direct call pre-empts the pause
    const QString fx = hooks.tools->formulaX->text().trimmed();
    const QString fy = hooks.tools->formulaY->text().trimmed();
    if ((fx != hooks.settings->formulaX || fy != hooks.settings->formulaY) && !hooks.viewerRefusal(true).isEmpty()) {
      const QSignalBlocker bx(hooks.tools->formulaX), by(hooks.tools->formulaY);   // the host's formulas stand (pair §6b)
      hooks.tools->formulaX->setText(hooks.settings->formulaX);
      hooks.tools->formulaY->setText(hooks.settings->formulaY);
      return;
    }
    const core::FormulaContext ctx = formulaContext();
    const bool okX = core::FormulaParser::validate(fx.toStdString(), ctx);
    const bool okY = core::FormulaParser::validate(fy.toStdString(), ctx);
    hooks.tools->formulaError->setVisible(!okX || !okY);
    if (okX && okY) {
      hooks.settings->formulaX = fx;
      hooks.settings->formulaY = fy;
      hooks.persistSettings();
      onHovered(lastHoverX, lastHoverY);
      hooks.onSelectionChanged();  // refresh panel cm with the new formulas (GAP-2)
      hooks.remoteSync()->scheduleRemotePush();  // formulas ride the layout — push to peers
    }
  }
}  // namespace stencil::gui
