#include "MainWindow.hpp"
#include "ToolbarBuilder.hpp"
#include "numericInput.hpp"
#include "SearchCombo.hpp"
#include "../../support/control/WrapRow.hpp"     // rows wrap like the browser's, never overflow into "»"

#include <QCheckBox>
#include <QLabel>
#include <QPointer>
#include <QTimer>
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

    // The zoom field stands as tall as the Thickness field in every skin, re-read on a skin swap (browser #zoom-input
    // takes the shared input face, user report): a combo's own height runs a few px short of a spin box's.
    class ZoomFieldHeight : public QObject {
     public:
      ZoomFieldHeight(QWidget* field, QWidget* like) : QObject(field), field(field), like(like) {
        like->installEventFilter(this);
        field->installEventFilter(this);   // a sheet's min-height lands on its own polish: fitted after it
        fit();
      }

     protected:
      bool eventFilter(QObject* obj, QEvent* ev) override {
        const QEvent::Type t = ev->type();
        if (t == QEvent::StyleChange || t == QEvent::FontChange || t == QEvent::Polish || (obj == like && t == QEvent::Resize))
          QTimer::singleShot(0, this, [this] { fit(); });
        return QObject::eventFilter(obj, ev);
      }

     private:
      void fit() {
        if (like) field->setFixedHeight(like->isVisible() ? like->height() : like->sizeHint().height());
      }
      QWidget* field;
      QPointer<QWidget> like;
    };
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
    if (hooks.tools->lineThickness) new ZoomFieldHeight(hooks.zoom(), hooks.tools->lineThickness);
    addWrappedSeparator(row);
    // Built before the section so they can go inside it, or they centre on the toolbar's full
    // height and lose the row's baseline.
    hooks.units->customGroup = new QWidget(&w);
    {
      auto* cl = new QHBoxLayout(hooks.units->customGroup);
      cl->setContentsMargins(2, 0, 0, 0);
      cl->setSpacing(5);   // the section row's own gap
      const auto field = [&](double value, const char* tip) {
        auto* f = new ExprDoubleSpinBox(hooks.units->customGroup);
        f->setRange(0.1, 500.0);  // browser LIMITS custom page bounds
        f->setSingleStep(0.1);
        f->setDecimals(1);
        f->setValue(value);
        f->setToolTip(tip);
        f->setFixedWidth(96);   // pageSections.js width:96px: at 56 the value sat on its left rule (user report)
        return f;
      };
      hooks.units->customW = field(21.0, "Custom page width in the selected units");
      hooks.units->customH = field(29.7, "Custom page height in the selected units");
      // W width × H height, as the browser's (pageSections.js), the captions and the × in its muted 12px.
      const auto caption = [&](const char* text) {
        auto* l = new QLabel(QString::fromUtf8(text), hooks.units->customGroup);
        l->setObjectName(QStringLiteral("pageDimLabel")), l->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);   // a growing × pushed the height field out of its group (user report)
        cl->addWidget(l, 0, Qt::AlignVCenter);
      };
      caption("W");
      cl->addWidget(hooks.units->customW, 0, Qt::AlignVCenter);
      caption("×");
      caption("H");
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

