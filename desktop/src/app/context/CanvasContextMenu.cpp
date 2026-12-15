// The canvas context menu's persistent action set — port of browser/js/ui/contextMenu/contextMenu.js wire().
#include "../../support/control/dblReset.hpp"
#include "../../support/control/lineLimits.hpp"
#include "MainWindow.hpp"
#include "CanvasContextMenu.hpp"
#include "MenuCheckBox.hpp"
#include "numericInput.hpp"
#include "modalReveal.hpp"
#include "menuRowPolish.hpp"
#include <QActionGroup>
#include <QButtonGroup>
#include <QRadioButton>
#include <QToolButton>
#include <QHBoxLayout>
#include <QLabel>
#include <QWidgetAction>

namespace stencil::gui {

  // Built once and reused on every right-click; showContextMenu() re-syncs state before exec (syncState ~239).
  // A hosted QWidget row at the shared indent; hosted so a click inside keeps the menu open.
  QHBoxLayout* CanvasContextMenu::makeContextMenuRow(QWidgetAction*& act, int topM, int botM) {
    auto* row = new QWidget(&w);
    auto* lay = new QHBoxLayout(row);
    lay->setContentsMargins(14, topM, 14, botM);
    act = new QWidgetAction(&w);
    act->setDefaultWidget(row);
    return lay;
  }

  // The button expands across the row so its click-consuming hit area covers the whole strip.
  void CanvasContextMenu::addContextCheckRow(const QString& text, bool checked, QCheckBox*& box,
                                     QWidgetAction*& act) {
    auto* lay = makeContextMenuRow(act);
    box = new MenuCheckBox(text, lay->parentWidget());
    box->setChecked(checked);
    box->setCursor(Qt::PointingHandCursor);   // submenu.css .ctx-checkbox-item / .ctx-radio-item: cursor: pointer (user report)
    box->setSizePolicy(QSizePolicy::Expanding, box->sizePolicy().verticalPolicy());
    lay->addWidget(box);
    new support::MenuPickRowHover(lay->parentWidget(), box);
  }

  // Phases in call order.
  void CanvasContextMenu::buildContextActions() {
    buildDrawNowActions();
    buildContextStyleActions();
    buildContextTooltipActions();
    buildUnitActions();
    // What a double-click on a menu row restores (support/control/dblReset.hpp).
    const Settings d;
    for (const auto& [o, v] : std::initializer_list<std::pair<QObject*, bool>>{
             {hooks.acts->showPoints, d.showPoints}, {hooks.acts->showLines, d.showLines}, {hooks.ctxMenu->tooltipEnableCheck, d.tooltipEnabled},
             {hooks.ctxMenu->ttPageCheck, d.tooltipShowPage}, {hooks.ctxMenu->ttScreenCheck, d.tooltipShowScreen},
             {hooks.ctxMenu->ttCoordsCheck, d.tooltipShowCoords}, {hooks.ctxMenu->allowFormulas, d.allowFormulas}})
      support::setResetDefault(o, v);
    support::setResetDefault(hooks.ctxMenu->thickSpin, int(d.defaultThickness));
    support::setResetDefault(hooks.ctxMenu->pointSpin, int(d.defaultPointSize));
  }

  void CanvasContextMenu::buildContextStyleActions() {
    // contextMenu.js:39-57; all push canvas DEFAULTS only. Captions are plain rows via makeContextMenuRow, NOT
    // QMenu::addSection() — a section draws its OWN separator line, which the browser's caption never has.
    auto makeSectionLabel = [this](const QString& text) -> QWidgetAction* {
      QWidgetAction* act = nullptr;
      auto* lay = makeContextMenuRow(act, 6, 2);
      auto* label = new QLabel(text.toUpper(), lay->parentWidget());
      label->setObjectName(QStringLiteral("panelSectionHeader"));
      lay->addWidget(label);
      return act;
    };
    hooks.ctxMenu->secImageAct = makeSectionLabel("Image");
    hooks.ctxMenu->secLayoutJsonAct = makeSectionLabel("Layout (JSON)");
    hooks.ctxMenu->secLineStyleAct = makeSectionLabel("Line Style");
    hooks.ctxMenu->secFilterAct = makeSectionLabel("Filter");
    hooks.ctxMenu->secCoordFormulasAct = makeSectionLabel("Coordinate Formulas");
    hooks.ctxMenu->secShowInTooltipAct = makeSectionLabel("Show in Tooltip");

    buildStyleSpins();

    // contextMenu.js:51-55, 494-501
    hooks.ctxMenu->lineStyleGroup = new QActionGroup(&w);
    hooks.ctxMenu->lineStyleGroup->setExclusive(true);
    auto mkStyle = [this](const QString& text, const QString& value) {
      auto* a = new QAction(text, &w);
      a->setCheckable(true);
      a->setData(value);
      hooks.ctxMenu->lineStyleGroup->addAction(a);
      QObject::connect(a, &QAction::triggered, &w,
                       [this, value] { hooks.styleControls->applyLineStyle(value); });
      return a;
    };
    hooks.ctxMenu->styleSolid = mkStyle("Solid", "solid");
    hooks.ctxMenu->styleDashed = mkStyle("Dashed", "dashed");
    hooks.ctxMenu->styleDotted = mkStyle("Dotted", "dotted");

    buildFilterRows();
  }

  void CanvasContextMenu::buildStyleSpins() {
    auto styleRow = [this](const QString& label, QSpinBox*& spin, int lo, int hi,
                                         QWidgetAction*& act) {
      auto* lay = makeContextMenuRow(act);
      auto* host = lay->parentWidget();
      lay->addWidget(new QLabel(label, host));
      spin = new ExprSpinBox(host);
      spin->setRange(lo, hi);
      lay->addStretch(1);
      lay->addWidget(spin);
    };
    const support::lineLimits::Table& limits = support::lineLimits::table();
    styleRow("Point Size", hooks.ctxMenu->pointSpin, limits.pointMin, limits.pointMax, hooks.ctxMenu->pointSizeAction);
    styleRow("Line Thickness", hooks.ctxMenu->thickSpin, limits.thickMin, limits.thickMax,
             hooks.ctxMenu->thicknessAction);
    // contextMenu.js:467-491
    QObject::connect(hooks.ctxMenu->pointSpin, QOverload<int>::of(&QSpinBox::valueChanged), &w,
                     [this](int v) {
                       hooks.settings->defaultPointSize = v;
                       if (hooks.tools->pointSize) {
                         QSignalBlocker b(hooks.tools->pointSize);
                         hooks.tools->pointSize->setValue(v);  // keep toolbar control in sync
                       }
                       hooks.styleControls->onLineStyleControlChanged();
                     });
    QObject::connect(hooks.ctxMenu->thickSpin, QOverload<int>::of(&QSpinBox::valueChanged), &w,
                     [this](int v) {
                       hooks.settings->defaultThickness = v;
                       if (hooks.tools->lineThickness) {
                         QSignalBlocker b(hooks.tools->lineThickness);
                         hooks.tools->lineThickness->setValue(v);
                       }
                       hooks.styleControls->onLineStyleControlChanged();
                     });
  }

  void CanvasContextMenu::buildFilterRows() {
    // contextMenu.js:59-74, 504-526; the tint picker shows only when "custom" is active.
    hooks.ctxMenu->filterButtons = new QButtonGroup(&w);
    hooks.ctxMenu->filterButtons->setExclusive(true);
    auto mkFilter = [this](const QString& text, const QString& value) {
      QWidgetAction* act;
      auto* lay = makeContextMenuRow(act);
      auto* rb = new QRadioButton(text, lay->parentWidget());
      rb->setProperty("filterValue", value);
      hooks.ctxMenu->filterButtons->addButton(rb);
      // Expand across the row so the whole strip is the hit area; the radio consumes the click.
      rb->setSizePolicy(QSizePolicy::Expanding, rb->sizePolicy().verticalPolicy());
      lay->addWidget(rb);
      new support::MenuPickRowHover(lay->parentWidget(), rb);
      // The tint row toggles while the menu is up (contextMenu.js .ctx-tint-visible); QMenu re-lays itself on a visibility change.
      QObject::connect(rb, &QRadioButton::toggled, &w, [this, value](bool on) {
        if (!on) return;
        hooks.applyImageFilter(value, true);
        if (hooks.ctxMenu->tintColorAction) hooks.ctxMenu->tintColorAction->setVisible(value == "custom");
      });
      return act;
    };
    hooks.ctxMenu->filterNone = mkFilter("None", "none");
    hooks.ctxMenu->filterBW = mkFilter("Black && White", "bw");
    hooks.ctxMenu->filterSepia = mkFilter("Sepia", "sepia");
    hooks.ctxMenu->filterInvert = mkFilter("Invert", "invert");
    hooks.ctxMenu->filterContour = mkFilter("Contour", "contour");
    hooks.ctxMenu->filterCustom = mkFilter("Custom Tint", "custom");
    // contextMenu.js:518-526
    hooks.ctxMenu->tintColorAction = new QAction("Tint Color…", &w);
    QObject::connect(hooks.ctxMenu->tintColorAction, &QAction::triggered, &w, [this] {
      // Anchor on the toolbar tint swatch; revealDialog falls back when it is hidden.
      const QColor c =
          support::pickColorAnimated(hooks.tools->filterColorValue, &w, "Tint color", hooks.tools->filterColorBtn);
      if (c.isValid()) hooks.applyTintColor(c, true);
    });
  }

}  // namespace stencil::gui
