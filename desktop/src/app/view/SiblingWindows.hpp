#pragma once
#include <QList>
#include <vector>

class QString;

class QKeyEvent;

namespace stencil::gui {

  class MainWindow;
  struct Project;

  // Spawning sibling editor windows, and the macOS Dock menu that lists them. Each window is
  // self-owned (WA_DeleteOnClose), so the long-lived Dock menu never dangles one.
  struct SiblingWindows {
    // Every window that has not completed an accepted close; a held close keeps it listed.
    static void noteOpened(MainWindow* w);
    static void noteClosed(MainWindow* w);
    static int openCount();
    static QList<MainWindow*> windows();
    // Closes every window, held ones included (QApplication::closeAllWindows stops at the first
    // refusal); with the quit rule on, the last accepted close ends the app.
    static void closeAll();
    // Cmd+Q on macOS, Ctrl+Q elsewhere — Windows too, where the platform's own Quit sequence is empty.
    static bool isQuitKey(const QKeyEvent* e);
    // Ctrl+W (Cmd+W on macOS) with a modal dialog in front closes that dialog, as Escape would: a modal
    // blocks the window's own Close Window shortcut. True when it did.
    static bool closedDialogOn(const QKeyEvent* e);
    static void setQuitWhenAllClosed(bool on);
    // closeAll, and the same binary started again in the same environment once the app has quit and
    // flushed: only the launch's --theme rides along, no file, link or --src is opened twice.
    static void relaunch();
    static bool relaunchRequested();

    static void openIncognitoWindow();
    static void openProjectsWindow();
    static void openProjectWindowById(const QString& id);
    // Rebuilt from the calling window's projects. A no-op off macOS.
    static void refreshDockMenu(const std::vector<Project>& projects);
  };

}  // namespace stencil::gui
