// MainWindow GUI e2e — the Top menu look has a door of its own: Alt+Shift+C (hotkeysConfig.json openToolbarLook) and
// View ▸ Top Menu Look… open it straight from the window, and its Save reaches the window's settings.
// Browser twin: the openToolbarLook handler in js/ui/bindings/keys/hotkeyActions.js.
#include "../../MainWindow.gui.hpp"
#include "../../../src/dialogs/toolbarLook/ToolbarLookDialog.hpp"
#include "../../../src/dialogs/toolbarLook/ToolbarLookBoard.hpp"
#include "toolbarLayout.hpp"

#include <QMenuBar>
#include <QPushButton>

namespace sp = stencil::support;
using stencil::gui::ToolbarLookDialog;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void theTopMenuLookOpensOnItsOwnShortcutAndSaves() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QAction* look = w.keys.actions.value(QStringLiteral("openToolbarLook"));
    QVERIFY2(look, "the hotkey id answers on the desktop too");
    QCOMPARE(look->shortcut(), QKeySequence(QStringLiteral("Alt+Shift+C")));
    bool listed = false;
    for (QAction* menu : w.menuBar()->actions())
      if (menu->menu() && menu->menu()->actions().contains(look)) listed = true;
    QVERIFY2(listed, "a menu lists it, its shortcut beside it");

    bool saved = false, fromAbove = false;
    QTimer::singleShot(0, [&] {
      ToolbarLookDialog* dlg = nullptr;
      QTRY_VERIFY((dlg = qobject_cast<ToolbarLookDialog*>(QApplication::activeModalWidget())));
      fromAbove = !w.parts.popover.hasDialogOrigin();
      dlg->board()->toggleItem("undo");
      QApplication::processEvents();
      auto* save = dlg->findChild<QPushButton*>("toolbarLookSave");
      QVERIFY(save && save->isEnabled());
      save->click();
      saved = true;
    });
    w.activateWindow();
    QTest::keyClick(&w, Qt::Key_C, Qt::AltModifier | Qt::ShiftModifier);
    QVERIFY2(saved, "the shortcut opened the editor");
    QVERIFY2(fromAbove, "no control was pressed: it falls from the window's top centre and rises back (browser toggle(null))");
    bool hidden = false;
    for (const auto& s : sp::parseToolbarLayout(w.settings.toolbarLayout).sections)
      for (const auto& it : s.items) if (it.id == "undo") hidden = it.hidden;
    QVERIFY2(hidden, "its Save reached the window's settings");
    QVERIFY2(!w.buttonForAction(w.acts.undo), "and the top menu");
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.toolbarLookHotkey.gui.moc"
