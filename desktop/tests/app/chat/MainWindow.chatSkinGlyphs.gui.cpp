// MainWindow GUI e2e — A skin change re-dresses every glyph: after each switch pair, docked or floating, each icon
// button (the chat's header and composer, the panel chevrons, the toolbar) wears the icon and box a window started in
// the landing skin has, as the browser re-renders its icons with the skin (browser js/ui/skin/session.js dressed()).
#include "../../MainWindow.gui.hpp"
#include "skinPrefs.hpp"

#include <QDir>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  static const QStringList& skins() {
    static const QStringList s{"default", "webcore", "aqua", "retrowave", "vice"};
    return s;
  }
  static void wear(MainWindow& win, const QString& skin) {
    auto& t = win.parts.theme;
    if (skin == "webcore" || (skin == "default" && support::isWebcore())) t.toggleWebcore(false);
    else if (skin == "aqua" || (skin == "default" && support::isAqua())) t.toggleAqua(false);
    else if (skin == "retrowave" || (skin == "default" && support::isRetrowave())) t.toggleRetrowave(false);
    else if (skin == "vice" || (skin == "default" && support::isVice())) t.toggleVice(false);
  }
  static bool openChat(MainWindow& win) {
    win.resize(1300, 820);
    win.show();
    if (!QTest::qWaitForWindowExposed(&win)) return false;
    win.refreshActions();   // the Draw faces pin their widest word once shown
    if (!win.chatDock || !win.chatDock->isVisible()) win.acts.chat->trigger();
    return QTest::qWaitFor([&win] { return win.chatDock && win.chatDock->isVisible(); }, 3000);
  }
  // Every shown icon button in the window (the chat's header and composer, the panel chevrons, the toolbar), keyed by
  // name and order: its icon as it draws at its size, and its box.
  static QMap<QString, QImage> glyphs(MainWindow& win) {
    QMap<QString, QImage> out;
    QHash<QString, int> seen;
    for (QAbstractButton* b : win.findChildren<QAbstractButton*>()) {
      if (!b->isVisible() || b->icon().isNull() || b->objectName().isEmpty()) continue;
      const QString key = b->objectName() + '#' + QString::number(seen[b->objectName()]++);
      QImage art = b->icon().pixmap(b->iconSize(), 2.0).toImage().convertToFormat(QImage::Format_ARGB32);
      art.setText(QStringLiteral("box"), QStringLiteral("%1x%2").arg(b->width()).arg(b->height()));
      out.insert(key, art);
    }
    return out;
  }
  static QStringList differ(const QString& pair, const QMap<QString, QImage>& after, const QMap<QString, QImage>& want) {
    QStringList wrong;
    int compared = 0;
    for (auto it = want.cbegin(); it != want.cend(); ++it) {
      const QImage got = after.value(it.key());
      if (got.isNull()) continue;   // shown in one window only (the open-image button under a skin's scene)
      ++compared;
      if (got != *it || got.text("box") != it->text("box"))
        wrong << QStringLiteral("%1: %2 (%3, a fresh start %4)").arg(pair, it.key(), got.text("box"), it->text("box"));
    }
    if (compared == 0) wrong << QStringLiteral("%1: no header button shown in both windows").arg(pair);
    return wrong;
  }

  static void shot(MainWindow& win, const QString& name) {
    const QString dir = qEnvironmentVariable("STENCIL_TIP_SHOTS");
    QWidget* bar = win.chatDock->findChild<QWidget*>(QStringLiteral("chatTitleBar"));
    if (!dir.isEmpty() && bar) bar->grab().save(QDir(dir).filePath(name));
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() { stencil::gui::fileStore::saveSkin({}); }

  // A skin's wider header buttons widen the dock's floor while worn; taken off, the floor is the dock's own again.
  void theDockFloorComesBackAfterVice() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openChat(win));
    QTest::qWait(50);
    const int floor = win.chatDock->minimumWidth();
    for (const char* skin : {"vice", "aqua", "retrowave", "webcore"}) {
      wear(win, skin);
      QTest::qWait(50);
      wear(win, "default");
      QTest::qWait(50);
      QTRY_VERIFY2(win.chatDock->minimumWidth() == floor,
               qPrintable(QStringLiteral("after %1 the dock's floor is %2, not %3").arg(skin).arg(win.chatDock->minimumWidth()).arg(floor)));
    }
    const QString dir = qEnvironmentVariable("STENCIL_TIP_SHOTS");
    if (dir.isEmpty()) return;
    MainWindow fresh(nullptr, /*restoreLast=*/false);
    QVERIFY(openChat(fresh));
    for (MainWindow* at : {&win, &fresh}) {
      at->resizeDocks({at->chatDock}, {1}, Qt::Horizontal);   // squeezed to its floor
      QTest::qWait(50);
      at->chatDock->grab().save(QDir(dir).filePath(at == &win ? "chat-floor-after-vice-desktop.png" : "chat-floor-fresh-desktop.png"));
    }
  }
  void everySwitchRedressesTheChatHeader() { everySwitch(false); }
  void everySwitchRedressesTheFloatingChat() { everySwitch(true); }

 private:
  static void everySwitch(bool floating) {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openChat(win));
    if (floating) win.chatDock->setFloating(true);
    QStringList wrong;
    for (const QString& from : skins())
      for (const QString& to : skins()) {
        if (from == to) continue;
        wear(win, "default");
        wear(win, from);
        wear(win, to);
        QTest::qWait(30);
        const QMap<QString, QImage> after = glyphs(win);
        if (!floating && from == "webcore" && (to == "retrowave" || to == "vice"))
          shot(win, QStringLiteral("chat-header-after-switch-%1-%2-desktop.png").arg(from, to));
        MainWindow fresh(nullptr, /*restoreLast=*/false);   // the landing skin is the process's: a fresh start in it
        if (!openChat(fresh)) { wrong << to + ": the fresh window's chat never opened"; continue; }
        if (floating) fresh.chatDock->setFloating(true);
        QTest::qWait(30);
        wrong << differ(from + " → " + to, after, glyphs(fresh));
      }
    wear(win, "default");
    QVERIFY2(wrong.isEmpty(), qPrintable("stale glyphs after a skin switch:\n  " + wrong.join("\n  ")));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.chatSkinGlyphs.gui.moc"
