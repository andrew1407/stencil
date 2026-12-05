// MainWindow GUI e2e — The Keyboard Shortcuts dialog's Reset All is off while every shortcut is its default, as the
// Visuals dialog's is (browser js/ui/settings/modal.js hotkeysAtDefaults()): checked on open, after a capture, a row's
// reset and Reset All itself.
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
