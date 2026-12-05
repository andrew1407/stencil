#include "MainWindow.hpp"
#include "ToolbarBuilder.hpp"
#include "CanvasWidget.hpp"
#include "numericInput.hpp"
#include "SearchCombo.hpp"
#include "../../support/control/WrapRow.hpp"     // rows wrap like the browser's, never overflow into "»"
#include "../../support/control/lineLimits.hpp"
#include "../../support/control/dblReset.hpp"
#include "colorDrag.hpp"
#include "defaultVisuals.hpp"
#include "modalReveal.hpp"

#include <QLabel>
#include <QToolButton>

// MainWindow's toolbar assembly: the Line · Point sections and the style wiring.

namespace stencil::gui {

  void ToolbarBuilder::buildStyleToolbar() {
    QToolBar* row = toolRow();
    hooks.tools->styleToolbar = row;

    // toolbar.js:40 #lineColor
    hooks.tools->lineColorBtn = new QToolButton(&w);
    hooks.tools->lineColorBtn->setToolTip("Line color");
    hooks.updateColorSwatch(hooks.tools->lineColorBtn, hooks.tools->lineColorValue);

    // toolbar.js #point-color. Empty means inherit (core pointColorOr), so the swatch shows the
    // effective colour.
    hooks.tools->pointColorBtn = new QToolButton(&w);
    hooks.tools->pointColorBtn->setToolTip("Point color");
    hooks.updateColorSwatch(hooks.tools->pointColorBtn, hooks.parts->styleControls.effectiveDefaultPointColor());

    // toolbar.js:41-42, min/max from LIMITS; each keeps an inline caption like the browser's LINE /
    // POINT clusters.
    const support::lineLimits::Table& limits = support::lineLimits::table();
    hooks.tools->lineThickness = new ExprSpinBox(&w);
    hooks.tools->lineThickness->setRange(limits.thickMin, limits.thickMax);
    hooks.tools->lineThickness->setValue(2);
    hooks.tools->lineThickness->setToolTip("Line thickness");
    hooks.tools->lineThickness->setMaximumWidth(56);
    hooks.tools->lineThickness->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    hooks.tools->pointSize = new ExprSpinBox(&w);
    hooks.tools->pointSize->setRange(limits.pointMin, limits.pointMax);
    hooks.tools->pointSize->setValue(4);
    hooks.tools->pointSize->setToolTip("Point size");
    hooks.tools->pointSize->setMaximumWidth(56);
    hooks.tools->pointSize->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    // toolbar.js:43-47; data carries the canonical value.
    hooks.tools->lineStyle = new SearchComboBox(&w, /*searchable=*/false);
    hooks.tools->lineStyle->addItem("Solid", "solid");
    hooks.tools->lineStyle->addItem("Dashed", "dashed");
    hooks.tools->lineStyle->addItem("Dotted", "dotted");
    hooks.tools->lineStyle->setToolTip("Line style");

    addWrappedSeparator(row);
    addWrapped(row, makeToolSection("Line", {}, {
        new QLabel(" Color ", &w), hooks.tools->lineColorBtn,
        new QLabel(" Thickness ", &w), hooks.tools->lineThickness, hooks.tools->lineStyle }));
    addWrappedSeparator(row);
    addWrapped(row, makeToolSection("Point", {}, {
        new QLabel(" Color ", &w), hooks.tools->pointColorBtn,
        new QLabel(" Size ", &w), hooks.tools->pointSize }));
    // No trailing separator (browser: toolbar.js syncWrappedSeparators hides exactly that one).

    // Flip the canvas mode only; the drawModeChanged handler echoes back the label/tooltip.
    QObject::connect(hooks.tools->drawModeBtn, &QToolButton::clicked, &w, [this] {
      const auto next = hooks.canvas()->getDrawMode() == CanvasWidget::DrawMode::RECT
                            ? CanvasWidget::DrawMode::LINE
                            : CanvasWidget::DrawMode::RECT;
      hooks.canvas()->setDrawMode(next);
      hooks.persistSettings();
    });
    // drawingApp.js syncDrawModeUI ~1125.
    QObject::connect(hooks.canvas(), &CanvasWidget::drawModeChanged, &w,
                     [this](CanvasWidget::DrawMode mode) {
                       // Glyph + word cross over together (support/theme/faceSwap.hpp), like Start/Stop.
                       hooks.parts->theme.syncDrawModeFace(mode == CanvasWidget::DrawMode::RECT, true);
                     });

    // drawingApp.js:155; a double-click puts the canonical default back (browser dblReset.js 'line-color').
    // A new line colour never recolours the points: still following it ('' defaultPointColor), they
    // keep the colour they were showing (browser SettingsController.setColor).
    const auto applyLineColor = [this](const QColor& c) {
      if (hooks.settings->defaultPointColor.isEmpty()) hooks.settings->defaultPointColor = hooks.settings->defaultColor;
      hooks.tools->lineColorValue = c;
      hooks.updateColorSwatch(hooks.tools->lineColorBtn, c);
      hooks.settings->defaultColor = c.name(QColor::HexRgb);
      hooks.parts->styleControls.onLineStyleControlChanged();
    };
    support::wireColorChip(hooks.tools->lineColorBtn, [this, applyLineColor] {
      const QColor c =
          support::pickColorAnimated(hooks.tools->lineColorValue, &w, "Line color", hooks.tools->lineColorBtn);
      if (c.isValid()) applyLineColor(c);
    }, [applyLineColor] { applyLineColor(QColor(defaultVisuals::table().color)); });
    // A pick is the points' own colour, even the line's: a later line colour leaves it (browser parity).
    const auto applyPointColor = [this](const QColor& c) {
      hooks.settings->defaultPointColor = c.name(QColor::HexRgb);
      hooks.updateColorSwatch(hooks.tools->pointColorBtn, hooks.parts->styleControls.effectiveDefaultPointColor());
      hooks.parts->styleControls.onLineStyleControlChanged();
    };
    support::wireColorChip(hooks.tools->pointColorBtn, [this, applyPointColor] {
      const QColor c = support::pickColorAnimated(hooks.parts->styleControls.effectiveDefaultPointColor(), &w,
                                                  "Point color", hooks.tools->pointColorBtn);
      if (c.isValid()) applyPointColor(c);
    }, [this, applyPointColor] { applyPointColor(hooks.tools->lineColorValue); });   // the line's colour, as its own
    // A chip dragged onto another hands it its colour, which lands through that chip's own pick.
    support::installColorDrag(hooks.tools->lineColorBtn, {[this] { return hooks.tools->lineColorValue; }, applyLineColor});
    support::installColorDrag(hooks.tools->pointColorBtn,
                              {[this] { return hooks.parts->styleControls.effectiveDefaultPointColor(); }, applyPointColor});
    support::installColorDrag(hooks.tools->filterColorBtn, {[this] { return hooks.tools->filterColorValue; },
                                                       [this](const QColor& c) { hooks.applyTintColor(c, true); }});
    // drawingApp.js:156-178
    QObject::connect(hooks.tools->lineThickness, QOverload<int>::of(&QSpinBox::valueChanged), &w,
                     [this](int v) {
                       hooks.settings->defaultThickness = v;
                       if (hooks.ctxMenu->thickSpin) {  // keep the context-menu spinbox in sync (two-way)
                         QSignalBlocker b(hooks.ctxMenu->thickSpin);
                         hooks.ctxMenu->thickSpin->setValue(v);
                       }
                       hooks.parts->styleControls.onLineStyleControlChanged();
                     });
    QObject::connect(hooks.tools->pointSize, QOverload<int>::of(&QSpinBox::valueChanged), &w,
                     [this](int v) {
                       hooks.settings->defaultPointSize = v;
                       if (hooks.ctxMenu->pointSpin) {  // keep the context-menu spinbox in sync (two-way)
                         QSignalBlocker b(hooks.ctxMenu->pointSpin);
                         hooks.ctxMenu->pointSpin->setValue(v);
                       }
                       hooks.parts->styleControls.onLineStyleControlChanged();
                     });
    QObject::connect(hooks.tools->lineStyle, QOverload<int>::of(&QComboBox::currentIndexChanged),
                     &w, [this](int) {
                       hooks.parts->styleControls.applyLineStyle(hooks.tools->lineStyle->currentData().toString());
                     });

    // drawingApp.js:228-238; shared with the context menu.
    QObject::connect(hooks.tools->imageFilter, QOverload<int>::of(&QComboBox::currentIndexChanged),
                     &w, [this](int) {
                       hooks.applyImageFilter(hooks.tools->imageFilter->currentData().toString(), true);
                     });
    // Hover-preview repaints only; leaving without a pick reverts (searchCombo setPreview, browser
    // twin).
    static_cast<SearchComboBox*>(hooks.tools->imageFilter)->setPreview([this](const QString& mode) {
      hooks.canvas()->setImageFilter(mode, hooks.tools->filterColorValue);
    });
    // drawingApp.js:240-249
    support::wireColorChip(hooks.tools->filterColorBtn, [this] {
      const QColor c =
          support::pickColorAnimated(hooks.tools->filterColorValue, &w, "Tint color", hooks.tools->filterColorBtn);
      if (c.isValid()) hooks.applyTintColor(c, true);
    }, [this] { hooks.applyTintColor(QColor(Settings().filterColor), true); });   // browser editorState filterColor
  }
}  // namespace stencil::gui

