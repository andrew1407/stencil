// The skins photographed for a side-by-side with the browser's own (STENCIL_DOCS_MODE=skins): aqua's window by day
// and night and its expiry notice, and retrowave's window, folded header, docked chat, menus, hovered mark, dialogs,
// canvas readout and open formula fields at the browser comparison's 1000×620. Into <STENCIL_DOCS_FRAMES>/skins,
// never the docs; STENCIL_DOCS_SKINS_ALL adds every other retrowave window.
#include "../captureShared.hpp"

#include "CanvasTooltip.hpp"
#include "ChatDock.hpp"
#include "ExpirationDialog.hpp"
#include "iconSet.hpp"

#include <QCheckBox>
#include <QDateTime>
#include <QMenu>
#include <QToolButton>
#include <QtTest/QTest>

#include <utility>
#include <vector>

using stencil::gui::MainWindow;

namespace {
  void type(MainWindow& win, const QString& word) {
    QTest::keyClicks(QApplication::focusWidget() ? QApplication::focusWidget() : static_cast<QWidget*>(&win), word);
  }
  bool shown(MainWindow& win) {
    win.resize(1000, 760);
    win.show();
    return QTest::qWaitForWindowExposed(&win);
  }

  // The `cls` window `act` opens over `win`, handed to `look` once its reveal has run, then closed.
  void withDialog(MainWindow& win, QAction* act, const char* cls, std::function<void(QWidget*)> look) {
    QTimer::singleShot(900, &win, [look, cls] {
      for (QWidget* top : QApplication::topLevelWidgets())
        if (top->isVisible() && top->inherits(cls)) {
          look(top);
          static_cast<QDialog*>(top)->reject();
        }
    });
    act->trigger();
  }
  void grabDialog(MainWindow& win, QAction* act, const char* cls, const QString& path) {
    withDialog(win, act, cls, [path](QWidget* top) { top->grab().save(path); });
  }
  // Whatever window `act` opens over `win`, photographed once its reveal has run, then closed.
  void grabOpened(MainWindow& win, QAction* act, const QString& path) {
    QTimer::singleShot(900, &win, [&win, path] {
      for (QWidget* top : QApplication::topLevelWidgets())
        if (top != &win && top->isVisible() && top->isWindow() && top->width() > 120 && !top->inherits("QMenu")) {
          top->grab().save(path);
          if (auto* d = qobject_cast<QDialog*>(top)) d->reject(); else top->close();
          return;
        }
    });
    act->trigger();
    QTest::qWait(1600);
  }
}  // namespace

void MainWindowGuiTest::aquaComparison(const QString& dir) {
  MainWindow win(nullptr, /*restoreLast=*/false);
  if (!shown(win)) return;
  win.settings.themeMode = QStringLiteral("light");
  win.settings.motionMode = QStringLiteral("slide");
  win.settings.accentColor = QStringLiteral("blue");
  win.applySettings(win.settings, /*persist=*/true);
  type(win, QStringLiteral("somefruitcompany"));
  QTest::qWait(900);
  win.grab().save(dir + "/aqua-light.png");
  const qint64 now = QDateTime::currentMSecsSinceEpoch();
  stencil::gui::ExpirationDialog dlg(QStringLiteral("somefruitcompany"), now + 7LL * 86400000, QString(), false, now, &win);
  dlg.show();
  QTest::qWait(900);
  dlg.grab().save(dir + "/aqua-expiry.png");
  dlg.close();
  win.parts.theme.toggleTheme();
  QTest::qWait(900);
  win.grab().save(dir + "/aqua-dark.png");
  type(win, QStringLiteral("somefruitcompany"));
}

void MainWindowGuiTest::retrowaveComparison(const QString& dir) {
  MainWindow win(nullptr, /*restoreLast=*/false);
  if (!shown(win)) return;
  win.resize(1000, 620);   // the browser comparison's viewport
  type(win, QStringLiteral("retrowave"));
  QTest::qWait(1500);
  win.grab().save(dir + "/d-main.png");
  stencil::gui::themedIcon("more", QColor("#ab4cff"), 15).pixmap(QSize(15, 15), 4).save(dir + "/d-more-glyph.png");
  if (win.acts.toolbars) {   // the header with the controls folded away
    win.acts.toolbars->trigger();
    QTest::qWait(900);
    win.grab(QRect(0, 0, win.width(), 140)).save(dir + "/d-header-folded.png");
    win.acts.toolbars->trigger();
    QTest::qWait(900);
  }
  if (win.chatDock) {   // the docked chat, its suggestions up
    win.chatDock->show();
    win.chatDock->appendUnreachable(QStringLiteral("Anthropic API (Claude): no API key for this session."), QStringLiteral("hi"));
    QTest::qWait(600);
    for (QToolButton* b : win.chatDock->findChildren<QToolButton*>())
      if (b->property("chatMoreCard").isValid()) { b->show(); QTest::qWait(100); b->grab().save(dir + "/d-chat-more.png"); }
    win.grab().save(dir + "/d-chat.png");
    win.chatDock->hide();
    QTest::qWait(300);
  }
  for (const char* name : {"chatMoreMenu", "chatMenuMoreMenu"})
    if (auto* m = win.findChild<QMenu*>(QLatin1String(name))) {
      m->popup(win.mapToGlobal(QPoint(300, 300)));
      QTest::qWait(400);
      m->setActiveAction(m->actions().value(1));
      QTest::qWait(100);
      m->grab().save(dir + "/d-" + name + ".png");
      m->hide();
    }
  QEvent enter(QEvent::Enter);   // the hovered mark, its light fully up
  QApplication::sendEvent(win.tools.logoBtn, &enter);
  QTest::qWait(400);
  win.grab(QRect(win.tools.logoBtn->mapTo(&win, QPoint(-40, -40)), QSize(200, 120))).save(dir + "/d-logo-hover.png");
  QEvent leave(QEvent::Leave);
  QApplication::sendEvent(win.tools.logoBtn, &leave);
  grabDialog(win, win.acts.settings, "stencil::gui::SettingsDialog", dir + "/d-settings.png");
  grabDialog(win, win.acts.projects, "stencil::gui::ProjectsDialog", dir + "/d-projects.png");
  grabDialog(win, win.acts.pair, "stencil::gui::PairDialog", dir + "/d-pair.png");
  if (qEnvironmentVariableIsSet("STENCIL_DOCS_SKINS_ALL"))
    for (const auto& [act, name] : std::vector<std::pair<QAction*, QString>>{
             {win.acts.open, "open"}, {win.acts.connect, "connect"}, {win.acts.keywords, "keywords"},
             {win.acts.description, "description"}, {win.acts.links, "links"}, {win.acts.info, "info"},
             {win.acts.shortcuts, "shortcuts"}, {win.acts.assistantSettings, "assistant"}, {win.acts.crop, "crop"},
             {win.acts.console, "console"}, {win.acts.accent, "accent"}})
      if (act) grabOpened(win, act, dir + "/d-" + name + ".png");
  withDialog(win, win.acts.pair, "stencil::gui::PairDialog", [&win, dir](QWidget*) { win.grab().save(dir + "/d-behind.png"); });
  win.overlays.tooltip->setTable({{"Coordinate", "X", "Y"},
                                  {{"Pixel", "479", "41"}, {"Page (in)", "7.74", "0.66"}, {"To edge (in)", "8.80", "11.03"}}});
  win.overlays.tooltip->showAt(win.mapToGlobal(QPoint(300, 520)));
  QTest::qWait(900);
  win.overlays.tooltip->grab().save(dir + "/d-tooltip.png");
  win.overlays.tooltip->dismiss();
  win.tools.allowFormulas->setChecked(true);
  QTest::qWait(1500);
  win.grab().save(dir + "/d-formula.png");
  win.tools.allowFormulas->setChecked(false);
  QTest::qWait(900);
  win.parts.theme.toggleTheme();
  QTest::qWait(900);
  win.grab().save(dir + "/d-main-light.png");
  type(win, QStringLiteral("retrowave"));
}

void MainWindowGuiTest::skinComparison() {
  const QString dir = framesDir() + QStringLiteral("/skins");
  QDir().mkpath(dir);
  aquaComparison(dir);
  retrowaveComparison(dir);
  std::printf("  skins → %s\n", qPrintable(dir));
}
