// MainWindow GUI e2e — The Keyboard Shortcuts dialog's Reset All is off while every shortcut is its default, as the
// Visuals dialog's is (browser js/ui/settings/modal.js hotkeysAtDefaults()): checked on open, after a capture, a row's
// reset and Reset All itself; and a captured combination another row owns is refused however the keys are flagged.
#include "../../MainWindow.gui.hpp"
#include "ShortcutsDialog.hpp"
#include "KeycapChip.hpp"
#include "skinPrefs.hpp"

#include <QDir>

namespace support = stencil::support;
using stencil::gui::ShortcutsDialog;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static QVector<ShortcutsDialog::Entry> entries(const QString& consoleSeq) {
    return {{QStringLiteral("openConsole"), QStringLiteral("Console"), QStringLiteral("Alt+Shift+T"), consoleSeq},
            {QStringLiteral("openInfo"), QStringLiteral("Info"), QStringLiteral("Alt+I"), QStringLiteral("Alt+I")}};
  }
  static QVector<stencil::gui::ComboCell*> cellsOf(ShortcutsDialog& dlg) {
    QVector<stencil::gui::ComboCell*> out;
    for (QWidget* w : dlg.findChildren<QWidget*>())
      if (auto* c = dynamic_cast<stencil::gui::ComboCell*>(w)) out << c;
    return out;
  }
  static QPushButton* resetAllOf(ShortcutsDialog& dlg) {
    for (QPushButton* b : dlg.findChildren<QPushButton*>())
      if (b->text() == QLatin1String("Reset All")) return b;
    return nullptr;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() { stencil::gui::fileStore::saveSkin({}); }

  void resetAllWaitsForAChange() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    ShortcutsDialog dlg(entries(QStringLiteral("Alt+Shift+T")), &win);
    QPushButton* all = resetAllOf(dlg);
    QVERIFY(all);
    QVERIFY2(!all->isEnabled(), "at the defaults there is nothing to reset");
    const auto cells = cellsOf(dlg);
    QCOMPARE(cells.size(), 2);
    cells.first()->onCaptured(QStringLiteral("Ctrl+Shift+K"));
    QVERIFY2(all->isEnabled(), "a rebind makes something to reset");
    QToolButton* rowReset = nullptr;
    for (QToolButton* b : dlg.findChildren<QToolButton*>(QStringLiteral("hotkeyReset")))
      if (!b->isHidden()) rowReset = b;
    QVERIFY(rowReset);
    rowReset->click();
    QVERIFY2(!all->isEnabled(), "the row's reset brings every shortcut home");
  }

  void resetAllIsLiveOnAnOpenWithAnOverride() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    ShortcutsDialog dlg(entries(QStringLiteral("Ctrl+Shift+K")), &win);
    QVERIFY(resetAllOf(dlg)->isEnabled());
  }

  // macOS flags every arrow as a keypad key: the pressed Alt+Shift+Up is the combination another row owns, so it is
  // refused, and a free arrow is kept in its plain spelling (Qt's shortcut map matches either through it).
  void aKeypadFlaggedArrowIsItsPlainCombination() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    const QVector<ShortcutsDialog::Entry> arrows{
        {QStringLiteral("pick"), QStringLiteral("Pick"), QStringLiteral("Alt+I"), QStringLiteral("Alt+I")},
        {QStringLiteral("raise"), QStringLiteral("Raise"), QStringLiteral("Alt+Shift+Up"), QStringLiteral("Alt+Shift+Up")}};
    ShortcutsDialog dlg(arrows, &win);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowActive(&dlg));
    QSignalSpy refused(&dlg, &ShortcutsDialog::conflict);
    stencil::gui::ComboCell* cell = cellsOf(dlg).first();
    const auto press = [&](Qt::KeyboardModifiers mods) {
      cell->setFocus(Qt::MouseFocusReason);
      QTest::keyClick(cell, Qt::Key_Up, mods | Qt::KeypadModifier);
    };
    press(Qt::AltModifier | Qt::ShiftModifier);
    QCOMPARE(refused.size(), 1);
    QVERIFY2(dlg.overrides().isEmpty(), "Raise keeps its arrow and Pick its own key");
    press(Qt::AltModifier);
    QCOMPARE(refused.size(), 1);
    QCOMPARE(dlg.overrides().value(QStringLiteral("pick")), QStringLiteral("Alt+Up"));
  }

  // Vice: the disabled CTA is a dead tile, as the Visuals dialog's is.
  void viceWearsTheDeadTile() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.parts.theme.toggleVice(false);
    ShortcutsDialog dlg(entries(QStringLiteral("Alt+Shift+T")), &win);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    QPushButton* all = resetAllOf(dlg);
    const QImage dead = all->grab().toImage();
    cellsOf(dlg).first()->onCaptured(QStringLiteral("Ctrl+Shift+K"));
    QTest::qWait(30);
    const QImage live = all->grab().toImage();
    const QByteArray dir = qgetenv("STENCIL_TIP_SHOTS");
    if (!dir.isEmpty()) {
      dead.save(QDir(QString::fromUtf8(dir)).filePath("shortcuts-resetall-vice-dead-desktop.png"));
      live.save(QDir(QString::fromUtf8(dir)).filePath("shortcuts-resetall-vice-live-desktop.png"));
    }
    QVERIFY2(dead != live, "the dead tile differs from the live one");
    win.parts.theme.toggleVice(false);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.shortcutsResetAll.gui.moc"
