#include "MainWindow.hpp"
#include "ToolbarBuilder.hpp"
#include "numericInput.hpp"
#include "SearchCombo.hpp"
#include "../../support/control/WrapRow.hpp"     // rows wrap like the browser's, never overflow into "»"

#include <QCheckBox>
#include <QLabel>
#include <QToolButton>

// MainWindow's toolbar assembly: the third row and the style/formula wiring.

namespace stencil::gui {

  namespace {
    // The "%" beside the zoom field (browser: the span after #zoom-input).
    QLabel* zoomPctLabel(QWidget* parent) {
      auto* l = new QLabel(QStringLiteral("%"), parent);
      l->setObjectName(QStringLiteral("zoomPctLabel"));
      return l;
    }
  }  // namespace

  void ToolbarBuilder::buildPageFormulaToolbar() {
    QToolBar* row = toolRow();

    // Mirrors View ▸ Units; data carries the canonical code, both route through applyUnits().
    hooks.units->unitCombo = new SearchComboBox(&w, /*searchable=*/false);
    for (const char* u : {"cm", "mm", "in"}) hooks.units->unitCombo->addItem(u, u);
    hooks.units->unitCombo->setToolTip("Display units (cm / mm / inches)");   // its own caption
    QObject::connect(hooks.units->unitCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), &w,
                     [this](int) { hooks.parts->view.applyUnits(hooks.units->unitCombo->currentData().toString()); });
    addWrappedSeparator(row);
    // The browser's .zoom-controls, Fit first (browser twin: #zoom-fit); the steppers are the same
    // actions the View menu and Alt+↑/↓ drive.
    addWrapped(row,
        makeToolSection("Zoom", { hooks.acts->zoomOut, hooks.acts->zoomIn }, { hooks.zoom(), zoomPctLabel(&w) }, { hooks.tools->zoomFitBtn }));
    addWrappedSeparator(row);
    // Built before the section so they can go inside it, or they centre on the toolbar's full
    // height and lose the row's baseline.
    hooks.units->customGroup = new QWidget(&w);
    {
      auto* cl = new QHBoxLayout(hooks.units->customGroup);
      cl->setContentsMargins(2, 0, 0, 0);
      cl->setSpacing(5);   // the section row's own gap
      hooks.units->customW = new ExprDoubleSpinBox(hooks.units->customGroup);
      hooks.units->customW->setRange(0.1, 500.0);  // browser LIMITS custom page bounds
      hooks.units->customW->setSingleStep(0.1);
      hooks.units->customW->setDecimals(1);
      hooks.units->customW->setValue(21.0);
      hooks.units->customW->setToolTip("Custom page width in the selected units");
      // Compact like the browser's width:96px (toolbar.js), trimmed so SETTINGS always fits after
      // DATA.
      hooks.units->customW->setMaximumWidth(76);
      // Ignored + an explicit minimum makes 56 the floor: a spin box's own minimumSizeHint (89) is
      // one the toolbar layout cannot go under.
      hooks.units->customW->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
      hooks.units->customW->setMinimumWidth(56);
      hooks.units->customH = new ExprDoubleSpinBox(hooks.units->customGroup);
      hooks.units->customH->setRange(0.1, 500.0);
      hooks.units->customH->setSingleStep(0.1);
      hooks.units->customH->setDecimals(1);
      hooks.units->customH->setValue(29.7);
      hooks.units->customH->setToolTip("Custom page height in the selected units");
      hooks.units->customH->setMaximumWidth(76);
      hooks.units->customH->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
      hooks.units->customH->setMinimumWidth(56);
      cl->addWidget(hooks.units->customW, 0, Qt::AlignVCenter);
      cl->addWidget(new QLabel("×", hooks.units->customGroup), 0, Qt::AlignVCenter);
      cl->addWidget(hooks.units->customH, 0, Qt::AlignVCenter);
      // No unit suffix (browser twin): the units combo already says cm / mm / in.
    }
    hooks.units->customGroup->setVisible(false);   // revealed by the "custom" page size
    // One named section, no inline captions (browser twin): each combo spells its own answer out.
    addWrapped(row, makeToolSection("Page", {}, { hooks.units->pageSize, hooks.units->unitCombo, hooks.units->customGroup }));

    hooks.tools->allowFormulas = new QCheckBox("𝑓(x,y)", &w);
    // Accent pill toggle (theme.cpp QCheckBox#formulaPill), matching the browser toolbar.
    hooks.tools->allowFormulas->setObjectName("formulaPill");
    hooks.tools->allowFormulas->setToolTip("Transform page coordinates with a formula f(x,y)");
    // Content-sized: a stretchable pill swallowed the row's leftover width while its click rect
    // stayed at the left.
    hooks.tools->allowFormulas->setSizePolicy(QSizePolicy::Fixed, hooks.tools->allowFormulas->sizePolicy().verticalPolicy());
    // f(x,y) is its own fenced section (the browser writes a .ctrl-sep). makeToolSection gives every
    // control one height and Qt::AlignVCenter, like the browser's flex row.
    buildFormulaFields();
    addWrappedSeparator(row);
    // Content-sized, no expanding tail: the browser packs sections left and leaves the slack at
    // the end of the row.
    QWidget* formulaSection = makeToolSection("Formula", {}, { hooks.tools->allowFormulas, hooks.tools->formulaGroup });
    formulaSection->setSizePolicy(QSizePolicy::Maximum, formulaSection->sizePolicy().verticalPolicy());
    addWrapped(row, formulaSection);
    addWrappedSeparator(row);
    // The console, the script, then copy, the two file moves down, then up (browser twin: toolbar.js Data row).
    addWrapped(row, makeToolSection("Data",
                                   {hooks.acts->console, hooks.acts->script, hooks.acts->copyLayout, hooks.acts->downloadJson, hooks.acts->uploadJson, hooks.acts->clearProject}));
    addWrappedSeparator(row);
    // The browser's last cluster in order; every button drives the existing QAction. acts.accent is
    // the logo's own popover, no toolbar icon.
    hooks.tools->settingsSection = makeToolSection(
        "Settings", {hooks.acts->incognito, hooks.acts->fullscreen, hooks.acts->theme, hooks.acts->shortcuts, hooks.acts->settings, hooks.acts->info});
    addWrapped(row, hooks.tools->settingsSection);
    hooks.tools->formulaGroup->setVisible(false);   // revealed by the pill (setFormulaFieldsVisible)
  }
}  // namespace stencil::gui

