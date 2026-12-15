#include "MainWindow.hpp"
#include "windowSheets.hpp"
#include "ToolbarBuilder.hpp"
#include "toolbarMetrics.hpp"
#include "../../support/motion/ShimmerOverlay.hpp"
#include "SearchCombo.hpp"
#include "pageFitIcons.hpp"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QToolBar>
#include <QFontDatabase>

#include <algorithm>
#include "../../support/sheets/solidBorders.hpp"

// MainWindow's toolbar assembly: the wrapping run, the formula fields and the row order.

namespace stencil::gui {

  namespace {
    DragWiring::Hooks dragHooks(const ToolbarBuilder::Hooks& h) {
      DragWiring::Hooks d;
      d.acts = h.acts;
      d.nameBar = h.nameBar;
      d.overlays = h.overlays;
      d.parts = h.parts;
      d.projectHost = h.projectHost;
      d.settings = h.settings;
      d.tools = h.tools;
      d.tearingDown = h.tearingDown;
      d.canvas = h.canvas;
      d.notify = h.notify;
      d.scroll = h.scroll;
      d.selectedLineBar = h.selectedLineBar;
      d.selPanel = h.selPanel;
      d.dataExport = h.dataExport;
      d.updateColorSwatch = h.updateColorSwatch;
      d.viewerRefusal = h.viewerRefusal;
      return d;
    }

    // Browser data-cs-group="edit" (customSelectFace.js fitSelectGroup): the filter and the page fit floor at the
    // wider of the two, measured again whenever a skin or font changes either one's hint.
    class WidthGroup : public QObject {
      std::vector<SearchComboBox*> combos;
      bool fitting = false;
     public:
      explicit WidthGroup(std::vector<SearchComboBox*> combos) : QObject(combos.front()), combos(std::move(combos)) {
        for (SearchComboBox* c : this->combos) c->installEventFilter(this);
      }
      bool eventFilter(QObject*, QEvent* e) override {
        const QEvent::Type t = e->type();
        if (!fitting && (t == QEvent::StyleChange || t == QEvent::FontChange || t == QEvent::Polish || t == QEvent::Show)) fit();
        return false;
      }
      void fit() {
        fitting = true;
        int widest = 0;
        for (SearchComboBox* c : combos) c->setWidthFloor(0), widest = std::max(widest, c->sizeHint().width());
        for (SearchComboBox* c : combos) c->setWidthFloor(widest);
        fitting = false;
      }
    };
  }  // namespace

  ToolbarBuilder::ToolbarBuilder(MainWindow& w, Hooks hooks)
      : w(w), hooks(std::move(hooks)), dragWiring(w, dragHooks(this->hooks)),
        nameGroupBuilder(w, {this->hooks.acts, this->hooks.nameBar, this->hooks.projectHost, this->hooks.tools,
                             this->hooks.projectTitle}) {}

  // One wrapping run in the browser's order (toolbar.js); the sub-builders append to the same row
  // and must run in this order.
  void ToolbarBuilder::buildToolbar() {
    buildMainToolbar();
    buildStyleToolbar();
    buildDrawViewToolbar();
    buildPageFormulaToolbar();
    buildImageInfoBar();
    // One hover treatment across every toolbar control, not just the makeToolSection icons.
    for (QToolBar* tb : w.findChildren<QToolBar*>()) {
      for (QToolButton* b : tb->findChildren<QToolButton*>())
        if (b != hooks.tools->logoBtn) installHoverShimmer(b);   // skip the logo (its own art/affordance)
      for (QComboBox* c : tb->findChildren<QComboBox*>()) installHoverShimmer(c);
      for (QAbstractSpinBox* s : tb->findChildren<QAbstractSpinBox*>()) installHoverShimmer(s);
      for (QCheckBox* c : tb->findChildren<QCheckBox*>()) installHoverShimmer(c);   // f(x,y) pill
      for (QLineEdit* le : tb->findChildren<QLineEdit*>())
        if (le != hooks.nameBar->field) installHoverShimmer(le);   // skip the rename field
    }
    // Hand cursor on everything clickable (browser `cursor: pointer`); combos and fields keep
    // Qt's.
    for (QToolBar* tb : w.findChildren<QToolBar*>())
      for (QAbstractButton* b : tb->findChildren<QAbstractButton*>())
        if (!b->testAttribute(Qt::WA_SetCursor))
          b->setCursor(b->isEnabled() ? Qt::PointingHandCursor : Qt::ForbiddenCursor);
    // The buttons only exist now; styleActionIcons already ran with nothing to find.
    hooks.parts->theme.styleDangerToolButtons();
    hooks.parts->theme.installThemeLens();
    hooks.parts->exportMenus.wireExportOptionsPopups();   // before the drags: a button's last filter sees its press first
    dragWiring.buildIconDrags();
    for (QToolButton* b : hooks.tools->imageSection->findChildren<QToolButton*>())   // kept wherever Top menu look moves it
      if (b != hooks.tools->openImageBtn) {
        b->setProperty(NEEDS_IMAGE_PROPERTY, true);
        imageButtons << b;
      }
    arrangeSavedToolbar();   // Visuals ▸ Top menu look, once every control exists
  }

  // The browser's #formula-inputs (toolbar.js), inside the Formula section so they share the
  // pill's row.
  namespace {
    // The browser's fields are 180px; Qt has no preferred width and the mid-row section cannot
    // take slack, so the hint is the width.
    class FormulaField : public QLineEdit {
     public:
      explicit FormulaField(QWidget* parent) : QLineEdit(parent) {}
      QSize sizeHint() const override {
        return QSize(FORMULA_FIELD_W, QLineEdit::sizeHint().height());
      }
    };
  }  // namespace

  void ToolbarBuilder::buildFormulaFields() {
    hooks.tools->formulaGroup = new QWidget(&w);
    // Maximum, not Expanding: Expanding swallowed the row's leftover and left the lone pill
    // floating mid-box once the fields hid.
    hooks.tools->formulaGroup->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
    auto* fl = new QHBoxLayout(hooks.tools->formulaGroup);
    fl->setContentsMargins(0, 0, 0, 0);
    fl->setSpacing(6);   // the browser's gap between the two fields
    const auto makeField = [this](const char* placeholder, const char* tip) {
      auto* e = new FormulaField(hooks.tools->formulaGroup);
      e->setPlaceholderText(placeholder);
      e->setToolTip(tip);
      QFont f = e->font();
      f.setFamily(QFontDatabase::systemFont(QFontDatabase::FixedFont).family());
      e->setFont(f);
      // Elastic between the browser's width and the floor, so a narrow window squeezes instead of
      // overflowing.
      e->setMinimumWidth(FORMULA_FIELD_MIN_W);
      e->setMaximumWidth(FORMULA_FIELD_W);
      e->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
      return e;
    };
    hooks.tools->formulaX = makeField("x(x)=", "Transform formula for x — e.g. x*2 + 1 (empty = identity)");
    hooks.tools->formulaY = makeField("y(y)=", "Transform formula for y — e.g. y/2 (empty = identity)");
    // Icon-only like the browser's #formula-error; named so tests find it without matching on
    // text.
    hooks.tools->formulaError = new QLabel("\u26A0", hooks.tools->formulaGroup);
    hooks.tools->formulaError->setObjectName("formulaError");
    hooks.tools->formulaError->setToolTip("Invalid formula");
    hooks.tools->formulaError->setStyleSheet(stencil::support::solidSheet(support::formulaErrorSheet()));
    hooks.tools->formulaError->setVisible(false);
    // The fields carry the stretch, the tail none: with no tail the excess became spacing and the
    // pair drifted apart.
    fl->addWidget(hooks.tools->formulaX, 1);
    fl->addWidget(hooks.tools->formulaY, 1);
    fl->addWidget(hooks.tools->formulaError);
    fl->addStretch(0);
  }

  QToolBar* ToolbarBuilder::toolRow() const { return w.findChild<QToolBar*>("mainToolbar"); }

  // The addToolBar/addToolBarBreak order fixes the visual row order;
  // tests/app/setup/MainWindow.composition.gui.cpp pins it.
  void ToolbarBuilder::buildMainToolbar() {
    buildHeaderRow();
    buildPageFitCombos();   // before the Edit section takes them
    buildToolSectionsRow();
    // Once seated: a popup built before the section's setParent would show with its row.
    for (QComboBox* combo : {hooks.tools->pageFit, hooks.tools->pageAnchor})
      support::installPageFitGlyphs(static_cast<SearchComboBox*>(combo));
    (new WidthGroup({static_cast<SearchComboBox*>(hooks.tools->imageFilter), static_cast<SearchComboBox*>(hooks.tools->pageFit)}))->fit();
  }

}  // namespace stencil::gui

