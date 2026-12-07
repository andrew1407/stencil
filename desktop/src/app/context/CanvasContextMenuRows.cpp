// The rest of the canvas context menu's persistent actions, and syncing them to the editor before
// the menu opens. The build chain starts in CanvasContextMenu.cpp.
#include "MainWindow.hpp"
#include <QScrollArea>
#include "CanvasContextMenu.hpp"
#include "CanvasTooltip.hpp"
#include "CanvasWidget.hpp"
#include "Notifications.hpp"
#include "MenuRowReveal.hpp"
#include <QActionGroup>
#include <QCheckBox>
#include <QButtonGroup>
#include <QSpinBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QWidgetAction>

namespace stencil::gui {

  void CanvasContextMenu::buildDrawNowActions() {
    // contextMenu.js ctx-draw-line/ctx-draw-rect: two fixed actions, each with its own outline glyph (browser parity).
    hooks.ctxMenu->drawLineNow = new QAction("Draw Line", &w);
    QObject::connect(hooks.ctxMenu->drawLineNow, &QAction::triggered, &w, [this] {
      if (!hooks.canvas()->hasImage()) {
        hooks.notify()->error("Load an image first");
        return;
      }
      hooks.canvas()->setDrawMode(CanvasWidget::DrawMode::LINE);
      hooks.canvas()->startDrawingMode();  // continues the selected line if one is set
      hooks.notify()->info("Drag to draw a line");
    });

    hooks.ctxMenu->drawRectNow = new QAction("Draw Rectangle", &w);
    QObject::connect(hooks.ctxMenu->drawRectNow, &QAction::triggered, &w, [this] {
      if (!hooks.canvas()->hasImage()) {
        hooks.notify()->error("Load an image first");
        return;
      }
      hooks.canvas()->setDrawMode(CanvasWidget::DrawMode::RECT);
      hooks.canvas()->startDrawingMode();  // continues the selected line if one is set
      hooks.notify()->info("Drag to draw a rectangle");
    });
  }

  void CanvasContextMenu::buildContextTooltipActions() {
    // contextMenu.js:96-107, 546-557. Real QCheckBoxes in QWidgetActions so a click flips them WITHOUT dismissing the menu.
    // The enable toggle mirrors the View-menu acts.tooltip.
    addContextCheckRow("Show Tooltips", hooks.settings->tooltipEnabled, hooks.ctxMenu->tooltipEnableCheck, hooks.ctxMenu->tooltipEnable);
    QObject::connect(hooks.ctxMenu->tooltipEnableCheck, &QCheckBox::toggled, &w, [this](bool on) {
      hooks.settings->tooltipEnabled = on;
      {
        QSignalBlocker b(hooks.acts->tooltip);
        hooks.acts->tooltip->setChecked(on);  // keep the View-menu item in lock-step
      }
      hooks.persistSettings();
      if (!on)
        hooks.overlays->tooltip->hide();
      else if (!QApplication::activePopupWidget())
        hooks.view->onHovered(hooks.view->lastHoverX, hooks.view->lastHoverY);  // re-show at the current hover (not while the menu's up)
    });
    // Binding `backing` to the settings field keeps the toggles in sync with the source of truth.
    auto mkRowToggle = [this](const QString& text, bool& backing,
                                           QCheckBox*& box, QWidgetAction*& act) {
      addContextCheckRow(text, backing, box, act);
      QObject::connect(box, &QCheckBox::toggled, &w, [this, &backing](bool on) {
        backing = on;
        hooks.persistSettings();
        // Showing the tooltip window while the menu is up would steal the popup's grab and dismiss it.
        if (!QApplication::activePopupWidget()) hooks.view->onHovered(hooks.view->lastHoverX, hooks.view->lastHoverY);
      });
    };
    mkRowToggle("Page (cm)", hooks.settings->tooltipShowPage, hooks.ctxMenu->ttPageCheck, hooks.ctxMenu->ttPage);
    mkRowToggle("Screen (px)", hooks.settings->tooltipShowScreen, hooks.ctxMenu->ttScreenCheck, hooks.ctxMenu->ttScreen);
    mkRowToggle("To Edge (cm)", hooks.settings->tooltipShowCoords, hooks.ctxMenu->ttCoordsCheck, hooks.ctxMenu->ttCoords);

    // contextMenu.js:84-100. Twins of the toolbar formula widgets — edits here drive those, so the validate/apply/persist pipeline runs unchanged.
    addContextCheckRow("Allow Formulas", hooks.settings->allowFormulas, hooks.ctxMenu->allowFormulas, hooks.ctxMenu->allowFormulasAct);
    QObject::connect(hooks.ctxMenu->allowFormulas, &QCheckBox::toggled, &w, [this](bool on) {
      hooks.tools->allowFormulas->setChecked(on);   // the canonical toolbar handler does settings/persist/apply
      revealMenuRows({hooks.ctxMenu->formulaXAct, hooks.ctxMenu->formulaYAct}, on);
    });
    auto mkFormulaRow = [this](const QString& label, const QString& placeholder,
                                             QLineEdit*& edit, QWidgetAction*& act) {
      auto* lay = makeContextMenuRow(act, 2, 4);
      auto* host = lay->parentWidget();
      lay->addWidget(new QLabel(label, host));
      edit = new QLineEdit(host);
      edit->setPlaceholderText(placeholder);
      edit->setFixedWidth(150);
      lay->addStretch(1);
      lay->addWidget(edit);
    };
    mkFormulaRow("x(x)=", "e.g. x + 9", hooks.ctxMenu->formulaX, hooks.ctxMenu->formulaXAct);
    mkFormulaRow("y(y)=", "e.g. (y-7)*4", hooks.ctxMenu->formulaY, hooks.ctxMenu->formulaYAct);
    // Mirror into the canonical toolbar inputs (guarded against a feedback loop).
    QObject::connect(hooks.ctxMenu->formulaX, &QLineEdit::textChanged, &w, [this](const QString& t) {
      if (hooks.tools->formulaX->text() != t) hooks.tools->formulaX->setText(t);
    });
    QObject::connect(hooks.ctxMenu->formulaY, &QLineEdit::textChanged, &w, [this](const QString& t) {
      if (hooks.tools->formulaY->text() != t) hooks.tools->formulaY->setText(t);
    });
  }

  void CanvasContextMenu::buildUnitActions() {
    // Units: cm | mm | inches; the custom page spinboxes stay backed by cm internally.
    auto* unitGroup = new QActionGroup(&w);
    unitGroup->setExclusive(true);
    auto mkUnit = [this, unitGroup](const QString& text, const QString& code) {
      auto* a = new QAction(text, &w);
      a->setCheckable(true);
      a->setChecked(hooks.settings->units == code);
      unitGroup->addAction(a);
      QObject::connect(a, &QAction::toggled, &w, [this, code](bool on) {
        if (on) hooks.view->applyUnits(code);
      });
      return a;
    };
    hooks.units->unitCm = mkUnit("Centimeters (cm)", "cm");
    hooks.units->unitMm = mkUnit("Millimeters (mm)", "mm");
    hooks.units->unitIn = mkUnit("Inches (in)", "in");
  }

  // Mirrors browser/js/ui/contextMenu/contextMenu.js grouping, reusing the shared QActions.
  void CanvasContextMenu::showContextMenuFromKeyboard() {
    if (!hooks.scroll()) return;
    const QWidget* vp = hooks.scroll()->viewport();
    const QRect vpGlobal(vp->mapToGlobal(QPoint(0, 0)), vp->size());
    const QPoint cursor = QCursor::pos();
    showContextMenu(vpGlobal.contains(cursor) ? cursor : vpGlobal.center());
  }

  // Live-sync the submenu state before exec — contextMenu.js:239-297 syncState().
  void CanvasContextMenu::syncContextActions() {
    const bool hasImg = hooks.canvas()->hasImage();
    const bool hasLines = !hooks.canvas()->allLines().empty();
    hooks.fullscreen->syncFullscreenTip();

    // contextMenu.js:254-264
    hooks.exportMenus->syncExportActions();
    hooks.acts->pasteImage->setEnabled(true);  // dispatch notifies "Load an image first"
    hooks.acts->copyLayout->setEnabled(hasLines);
    hooks.acts->downloadJson->setEnabled(hasLines);
    hooks.acts->pasteLayout->setEnabled(hasImg);
    hooks.acts->uploadJson->setEnabled(hasImg);
    hooks.acts->saveProjectFile->setEnabled(hasImg);

    // contextMenu.js:274-276; blocked so seeding doesn't re-fire handlers.
    {
      QSignalBlocker bm(hooks.ctxMenu->pointSpin), bt(hooks.ctxMenu->thickSpin);
      hooks.ctxMenu->pointSpin->setValue(hooks.settings->defaultPointSize);
      hooks.ctxMenu->thickSpin->setValue(hooks.settings->defaultThickness);
    }
    for (QAction* a : hooks.ctxMenu->lineStyleGroup->actions())
      a->setChecked(a->data().toString() == hooks.settings->defaultStyle);

    // contextMenu.js:278-282
    for (QAbstractButton* b : hooks.ctxMenu->filterButtons->buttons()) {
      QSignalBlocker bl(b);   // seeding the check state must not re-fire applyImageFilter
      b->setCursor(Qt::PointingHandCursor);   // submenu.css .ctx-radio-item: cursor: pointer (user report)
      b->setChecked(b->property("filterValue").toString() == hooks.settings->imageFilter);
    }
    hooks.ctxMenu->tintColorAction->setVisible(hooks.settings->imageFilter == "custom");

    // contextMenu.js:289-293; blocked so seeding doesn't re-fire the toggle handlers.
    {
      QSignalBlocker be(hooks.ctxMenu->tooltipEnableCheck), bp(hooks.ctxMenu->ttPageCheck), bs(hooks.ctxMenu->ttScreenCheck), bc(hooks.ctxMenu->ttCoordsCheck);
      hooks.ctxMenu->tooltipEnableCheck->setChecked(hooks.settings->tooltipEnabled);
      hooks.ctxMenu->ttPageCheck->setChecked(hooks.settings->tooltipShowPage);
      hooks.ctxMenu->ttScreenCheck->setChecked(hooks.settings->tooltipShowScreen);
      hooks.ctxMenu->ttCoordsCheck->setChecked(hooks.settings->tooltipShowCoords);
    }

    // contextMenu.js:294-297; blocked so seeding doesn't re-apply.
    {
      QSignalBlocker ba(hooks.ctxMenu->allowFormulas), bx(hooks.ctxMenu->formulaX), by(hooks.ctxMenu->formulaY);
      hooks.ctxMenu->allowFormulas->setChecked(hooks.settings->allowFormulas);
      hooks.ctxMenu->formulaX->setText(hooks.settings->formulaX);
      hooks.ctxMenu->formulaY->setText(hooks.settings->formulaY);
    }
    hooks.ctxMenu->formulaXAct->setVisible(hooks.settings->allowFormulas);
    hooks.ctxMenu->formulaYAct->setVisible(hooks.settings->allowFormulas);
  }

}  // namespace stencil::gui
