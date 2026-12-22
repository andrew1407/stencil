#include "ChatPlanTarget.hpp"

#include "MainWindow.hpp"
#include "ChatSessionController.hpp"
#include "naturalPage.hpp"
#include "../../../canvas/CanvasWidget.hpp"
#include "../../../model/imageTurn.hpp"
#include "../../../support/theme/theme.hpp"
#include "colorNames.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QSpinBox>
#include <QDoubleSpinBox>

namespace stencil::gui {

  bool ChatPlanTarget::hasImage() const { return hooks.canvas()->hasImage(); }
  QString ChatPlanTarget::editRefusal() const { return hooks.viewerRefusal(false); }
  bool ChatPlanTarget::isVideoInput() const { return !hooks.chatSession()->chatVideoPath.isEmpty(); }
  QSize ChatPlanTarget::effectiveOriginalSize() const {
    return model::turnedSize(hooks.canvas()->getOriginalImage().size(), hooks.canvas()->getRotationQuarters());
  }
  QSize ChatPlanTarget::workingSize() const { return hooks.canvas()->getImage().size(); }
  core::PageSize ChatPlanTarget::pageCm() const {
    return naturalPageCm(hooks.pageSizeValue(), hooks.settings->customPageWidth,
                         hooks.settings->customPageHeight);
  }
  bool ChatPlanTarget::applyCropRect(const core::CropRect& rect) {
    const core::PageSize page = pageCm();
    hooks.canvas()->setPageCm(page.width, page.height);
    hooks.canvas()->applyCrop(rect, /*recalc=*/true);
    return true;
  }
  void ChatPlanTarget::rotateQuarter(bool clockwise) { hooks.canvas()->rotateImage(clockwise); }
  double ChatPlanTarget::tiltImage(double degrees, double px, double py) {
    return hooks.canvas()->tiltImage(degrees, core::Point{px, py});
  }
  void ChatPlanTarget::setImageTurn(const core::Turn& turn) {
    CanvasWidget* c = hooks.canvas();
    c->commitLayout(c->getLines(), c->getCropRect(), c->getRotationQuarters(), -1, &turn);
  }
  // Mode and tint land as ONE undo step, measured against the step on screen.
  void ChatPlanTarget::setImageFilter(const QString& mode, const QString& tintHex) {
    if (!tintHex.isEmpty()) hooks.applyTintColor(QColor(tintHex), /*asUndoStep=*/false);
    hooks.applyImageFilter(mode, true);  // syncs toolbar combo + context radios + persists
  }
  void ChatPlanTarget::setLayoutLines(const core::Lines& lines) {
    hooks.canvas()->setLines(lines);
  }
  void ChatPlanTarget::commitLayoutLines(const core::Lines& lines) {
    hooks.canvas()->commitLines(lines);
  }
  std::optional<core::EditorMemento> ChatPlanTarget::captureEdit() const { return hooks.canvas()->memento(); }
  core::FormulaContext ChatPlanTarget::formulaContext() const { return hooks.view->formulaContext(); }
  void ChatPlanTarget::setFormula(QChar axis, const QString& expr) {
    if (!expr.isEmpty() && hooks.tools->allowFormulas && !hooks.tools->allowFormulas->isChecked())
      hooks.tools->allowFormulas->setChecked(true);  // shows the inputs + persists
    QLineEdit* edit = axis == QLatin1Char('x') ? hooks.tools->formulaX : hooks.tools->formulaY;
    if (!edit) return;
    edit->setText(expr);
    // An op-plan applies NOW: the typing-pause debounce is for a human at the keyboard.
    hooks.view->validateAndApplyFormulas();
  }
  // §2 formula enabled — the toolbar checkbox is the source of truth; acts.allowFormulas follows it.
  void ChatPlanTarget::setFormulasEnabled(bool on) {
    if (hooks.tools->allowFormulas && hooks.tools->allowFormulas->isChecked() != on)
      hooks.tools->allowFormulas->setChecked(on);  // applies + persists via its handler
  }
  void ChatPlanTarget::setPageFormat(const QString& isoName) {
    const int idx = hooks.units->pageSize->findData(isoName);
    if (idx >= 0) hooks.units->pageSize->setCurrentIndex(idx);  // fires onPageSizeChanged
  }
  void ChatPlanTarget::setPageFit(const QString& fit, const QString& anchor) { hooks.view->applyPageFit(fit, anchor); }
  // §2 page custom dims: the SAME controls the toolbar drives.
  void ChatPlanTarget::setPageCustom(double widthCm, double heightCm) {
    const double f = hooks.unitFormat().factor;
    if (hooks.units->customW) hooks.units->customW->setValue(widthCm * f);
    if (hooks.units->customH) hooks.units->customH->setValue(heightCm * f);
    // The spinboxes round to their display precision; keep the model exact.
    hooks.settings->customPageWidth = widthCm;
    hooks.settings->customPageHeight = heightCm;
    const int idx = hooks.units->pageSize->findData(QStringLiteral("custom"));
    if (idx >= 0) hooks.units->pageSize->setCurrentIndex(idx);
    hooks.view->onPageSizeChanged();  // idempotent when the combo change already fired
  }
  bool ChatPlanTarget::newBlank(const QString& color, const QString& isoName,
                                double widthCm, double heightCm, QString* err) {
    const auto rgba = core::parseColor(color.toStdString());
    if (!rgba) {
      if (err) *err = QStringLiteral("blank: unknown colour \"%1\"").arg(color);
      return false;
    }
    if (!hooks.sourceOpener->confirmBlankOverServer()) {
      if (err) *err = QStringLiteral("blank: left unchanged — the replace was declined");
      return false;
    }
    hooks.sourceOpener->leaveHostProject();   // the blank's page is its own, never set on the host's project
    if (widthCm > 0 && heightCm > 0) setPageCustom(widthCm, heightCm);
    else if (!isoName.isEmpty()) setPageFormat(isoName);
    const core::SizePx px = core::defaultBlankSizePx(pageCm(), 96.0);
    hooks.sourceOpener->createBlankImage(QColor(rgba->r, rgba->g, rgba->b), px.width, px.height);
    return true;
  }
  // §2 undo/redo
  int ChatPlanTarget::stepHistory(bool redo, int steps) {
    int done = 0;
    for (; done < steps; ++done) {
      if (redo ? !hooks.canvas()->canRedo() : !hooks.canvas()->canUndo()) break;
      if (redo) hooks.canvas()->redo();
      else hooks.canvas()->undo();
    }
    if (done > 0) hooks.refreshActions();
    return done;
  }
  void ChatPlanTarget::setTheme(const QString& mode) {
    Settings s = *hooks.settings;
    s.themeMode = mode;
    hooks.applySettings(s, true);  // the settings-dialog apply path
  }
  void ChatPlanTarget::setAccent(const QString& hex) {
    Settings s = *hooks.settings;
    s.accentColor = hex;
    hooks.applySettings(s, true);  // same as the logo colour picker
  }
  // §10 accent preset: the preset KEY is what the Settings dropdown / logo cycle store. Unknown name = note+skip.
  void ChatPlanTarget::setAccentPreset(const QString& preset, QString* note) {
    const QString want = preset.trimmed().toLower();
    for (const auto& p : accentPresets()) {
      if (p.key == want) {
        Settings s = *hooks.settings;
        s.accentColor = p.key;
        hooks.applySettings(s, true);
        return;
      }
    }
    if (note) *note = QStringLiteral("unknown accent preset \"%1\"").arg(preset);
  }
  void ChatPlanTarget::setDefaultLineStyle(const llm::Action& a) {
    if (!a.color.isEmpty()) {
      QColor c(a.color);  // hex or CSS name (validated upstream)
      if (!c.isValid())
        if (const auto rgba = core::parseColor(a.color.toStdString()))
          c = QColor(rgba->r, rgba->g, rgba->b);
      if (c.isValid()) {
        // The points keep their colour unless the plan names one (§10 pointColor, below).
        if (hooks.settings->defaultPointColor.isEmpty()) hooks.settings->defaultPointColor = hooks.settings->defaultColor;
        hooks.tools->lineColorValue = c;
        hooks.updateColorSwatch(hooks.tools->lineColorBtn, c);
        hooks.settings->defaultColor = c.name(QColor::HexRgb);
        hooks.styleControls->onLineStyleControlChanged();
      }
    }
    // §10 widening: pointColor ("" = follow the stroke).
    if (a.pointColorSet) {
      hooks.settings->defaultPointColor = a.pointColor;
      if (hooks.tools->pointColorBtn)
        hooks.updateColorSwatch(hooks.tools->pointColorBtn, hooks.styleControls->effectiveDefaultPointColor());
      hooks.styleControls->onLineStyleControlChanged();
    }
    if (!a.drawMode.isEmpty()) {
      hooks.canvas()->setDrawMode(a.drawMode == QLatin1String("rect")
                                  ? CanvasWidget::DrawMode::RECT
                                  : CanvasWidget::DrawMode::LINE);
      hooks.persistSettings();
    }
    if (a.thickness > 0 && hooks.tools->lineThickness) hooks.tools->lineThickness->setValue(a.thickness);
    if (a.pointSize > 0 && hooks.tools->pointSize) hooks.tools->pointSize->setValue(a.pointSize);
    if (!a.style.isEmpty() && hooks.tools->lineStyle) {
      const int idx = hooks.tools->lineStyle->findData(a.style);
      if (idx >= 0) hooks.tools->lineStyle->setCurrentIndex(idx);
    }
  }
  void ChatPlanTarget::setUnits(const QString& value) { hooks.view->applyUnits(value); }
  void ChatPlanTarget::setViewVisibility(int points, int lines) {
    if (points >= 0 && hooks.acts->showPoints) hooks.acts->showPoints->setChecked(points == 1);
    if (lines >= 0 && hooks.acts->showLines) hooks.acts->showLines->setChecked(lines == 1);
  }
  // §10 clear: no confirmation — a modal would stall the turn.
  void ChatPlanTarget::clearImage() { hooks.projectHost->flows.resetToBlankEditor(); }
  // §10 compare: the shared setter the toolbar combo and the View submenu drive.
  bool ChatPlanTarget::setCompare(const QString& mode, double split, QString*) {
    hooks.styleControls->setCompareModeUi(mode);
    if (split > 0) hooks.canvas()->setCompareSplit(split);
    return true;
  }
  bool ChatPlanTarget::setZoom(int percent, bool fit, QString*) {
    if (fit) hooks.fitToWindow();
    else hooks.setZoom(percent / 100.0, true, true);
    return true;
  }
  // §10 blankColor: blanks only (note+skip otherwise), keeps every drawn line.
  bool ChatPlanTarget::setBlankColor(const QString& color, QString* note) {
    if (hooks.projectHost->docSource.blankColor.isEmpty() || !hooks.canvas()->hasImage()) {
      *note = QStringLiteral("only a blank project's background can be recoloured");
      return true;
    }
    QColor c(color);  // hex or CSS name (validated upstream)
    if (!c.isValid())
      if (const auto rgba = core::parseColor(color.toStdString()))
        c = QColor(rgba->r, rgba->g, rgba->b);
    if (!c.isValid()) {
      *note = QStringLiteral("unknown colour \"%1\"").arg(color);
      return true;
    }
    hooks.projectHost->flows.applyBlankColor(c);
    return true;
  }
}  // namespace stencil::gui

