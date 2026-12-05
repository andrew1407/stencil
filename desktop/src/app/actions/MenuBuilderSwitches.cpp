// The desktop-only switches the browser's Visuals has no row for, each placed after its neighbour in
// the menus buildMenus() made: File ▸ Autosave, View ▸ Use System Menu Bar, Project ▸ Open In Targets…;
// and the menu bar's move when that switch or the Visual settings' Menu bar row changes.
#include "MainWindow.hpp"
#include "MenuBuilder.hpp"
#include "SiblingWindows.hpp"
#include "menuReveal.hpp"
#include "modalChrome.hpp"

#include <QGuiApplication>
#include <QMenu>
#include <QMenuBar>
#include <QSignalBlocker>
#include <QTimer>

namespace stencil::gui {

  namespace {
    QMenu* menuOf(QAction* a) {
      for (QObject* o : a->associatedObjects())
        if (auto* menu = qobject_cast<QMenu*>(o)) return menu;
      return nullptr;
    }

    void placeAfter(QAction* anchor, QAction* a) {
      QMenu* menu = menuOf(anchor);
      if (!menu) return;
      const QList<QAction*> rows = menu->actions();
      const int at = rows.indexOf(anchor);
      menu->insertAction(at + 1 < rows.size() ? rows[at + 1] : nullptr, a);
    }

    // Qt moves a bar at runtime on macOS; a Linux bar exported over DBus (xcb, wayland) re-registers
    // with the global menu unreliably, so it moves on a relaunch. Offscreen and minimal host none.
    bool movesLive() {
#ifdef Q_OS_LINUX
      const QString qpa = QGuiApplication::platformName();
      return qpa == QLatin1String("offscreen") || qpa == QLatin1String("minimal");
#else
      return true;
#endif
    }
  }  // namespace

  void MenuBuilder::addDesktopSwitches() {
    ActionsBuilder& build = hooks.parts->actionsBuilder;
    hooks.acts->autosave = build.newAction("Autosave", QString());
    hooks.acts->nativeMenuBar = build.newAction("Use System Menu Bar", QString());
    hooks.acts->openInTargets = build.newAction("Open In Targets…", QString());
    hooks.setActionTip(hooks.acts->autosave, "Automatically save the session as you edit");
    hooks.setActionTip(hooks.acts->nativeMenuBar,
        "On: the menu bar goes where your desktop puts it (the macOS menu bar, or a GNOME/Unity app menu). "
        "Off: it stays inside the window.");
    hooks.setActionTip(hooks.acts->openInTargets, "Where Open In… hands a project off: the browser app URL and the Telegram bot");

    // Each persists at once, as Show Points does; a menu re-reads them as it opens, so a change
    // another window made is what it shows.
    const auto sync = [this] {
      for (auto [act, on] : {std::pair{hooks.acts->autosave, hooks.settings->autosave},
                             std::pair{hooks.acts->nativeMenuBar, hooks.settings->nativeMenuBar}}) {
        const QSignalBlocker quiet(act);
        act->setChecked(on);
      }
    };
    for (QAction* a : {hooks.acts->autosave, hooks.acts->nativeMenuBar}) a->setCheckable(true);
    sync();
    QObject::connect(hooks.acts->autosave, &QAction::toggled, &w, [this](bool on) {
      hooks.settings->autosave = on;
      hooks.persistSettings();
      if (on) hooks.scheduleAutosave();
    });
    QObject::connect(hooks.acts->nativeMenuBar, &QAction::toggled, &w, [this](bool on) {
      Settings s = *hooks.settings;
      s.nativeMenuBar = on;
      hooks.applySettings(s, true);
    });
    QObject::connect(hooks.acts->openInTargets, &QAction::triggered, &w, [this] { hooks.parts->dialogs.openInTargets(); });

    placeAfter(hooks.acts->saveSession, hooks.acts->autosave);
#ifndef Q_OS_WIN
    placeAfter(hooks.acts->settings, hooks.acts->nativeMenuBar);   // Windows has no global menu bar
#endif
    placeAfter(hooks.acts->openIn, hooks.acts->openInTargets);
    for (QAction* anchor : {hooks.acts->saveSession, hooks.acts->settings})
      if (QMenu* menu = menuOf(anchor)) QObject::connect(menu, &QMenu::aboutToShow, &w, sync);
  }

  void MenuBuilder::placeMenuBar(bool asked) {
#ifdef Q_OS_WIN
    Q_UNUSED(asked);
#else
    if (hooks.settings->nativeMenuBar == placedFor) return;
    placedFor = hooks.settings->nativeMenuBar;
    if (hooks.acts->nativeMenuBar) {
      const QSignalBlocker quiet(hooks.acts->nativeMenuBar);
      hooks.acts->nativeMenuBar->setChecked(placedFor);
    }
    // A window not shown yet places its bar as it is built, on every platform.
    if (!(barMovesLive ? barMovesLive() : movesLive()) && w.isVisible()) {
      if (asked && !relaunchOffered && placedFor != barNative) {
        relaunchOffered = true;
        QTimer::singleShot(0, &w, [this] { offerRelaunch(); });
      }
      return;
    }
    QMenuBar* bar = w.menuBar();
    bar->setNativeMenuBar(placedFor);
    barNative = placedFor;
    // Qt shows a bar it takes back into the window; fullscreen keeps it folded until its exit.
    if (hooks.parts->fullscreen.state.active && !bar->isNativeMenuBar()) bar->setVisible(false);
    for (QAction* top : bar->actions())
      if (QMenu* menu = top->menu()) support::rearmMenuBarReveal(*menu, *bar);
#endif
  }

  void MenuBuilder::offerRelaunch() {
    ConfirmSpec spec;
    spec.title = MainWindow::tr("Menu bar");
    spec.titleIcon = QStringLiteral("refresh-cw");
    spec.message = MainWindow::tr("Relaunch Stencil now to move the menu bar?");
    spec.confirmLabel = MainWindow::tr("Relaunch now");
    spec.confirmIcon = QStringLiteral("refresh-cw");
    spec.cancelLabel = MainWindow::tr("Later");
    const bool now = confirmModal(&w, spec);
    relaunchOffered = false;
    if (now && hooks.settings->nativeMenuBar != barNative) SiblingWindows::relaunch();
  }

}  // namespace stencil::gui
