#include "SiblingWindows.hpp"
#include "MainWindow.hpp"

#include <QApplication>
#include <QDialog>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMenu>
#include <QSet>
#include <QTimer>

// Spawning sibling windows, the open-window registry the quit rule reads, and the macOS Dock
// menu they share.

namespace stencil::gui {

  namespace {
    QSet<MainWindow*>& openWindows() {
      static QSet<MainWindow*> windows;
      return windows;
    }
    bool quitWhenAllClosed = false;
    bool relaunchAfterQuit = false;
  }  // namespace

  void SiblingWindows::noteOpened(MainWindow* w) { openWindows().insert(w); }

  void SiblingWindows::noteClosed(MainWindow* w) {
    if (!openWindows().remove(w) || !openWindows().isEmpty() || !quitWhenAllClosed) return;
    QTimer::singleShot(0, qApp, &QCoreApplication::quit);
  }

  int SiblingWindows::openCount() { return openWindows().size(); }

  QList<MainWindow*> SiblingWindows::windows() { return QList<MainWindow*>(openWindows().begin(), openWindows().end()); }

  void SiblingWindows::setQuitWhenAllClosed(bool on) { quitWhenAllClosed = on; }

  bool SiblingWindows::isQuitKey(const QKeyEvent* e) {
    return e && QKeySequence(e->keyCombination()) == QKeySequence(Qt::CTRL | Qt::Key_Q);
  }

  bool SiblingWindows::closedDialogOn(const QKeyEvent* e) {
    if (!e || QKeySequence(e->keyCombination()) != QKeySequence(Qt::CTRL | Qt::Key_W)) return false;
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (dialog) dialog->reject();
    return dialog != nullptr;
  }

  void SiblingWindows::relaunch() {
    relaunchAfterQuit = true;
    closeAll();
  }

  bool SiblingWindows::relaunchRequested() { return relaunchAfterQuit; }

  void SiblingWindows::closeAll() {
    if (openWindows().isEmpty()) { if (quitWhenAllClosed) qApp->quit(); return; }
    for (MainWindow* w : QList<MainWindow*>(openWindows().begin(), openWindows().end())) w->close();
  }

  // Each opens a self-owned top-level window, independent of the window that triggered it.
  void SiblingWindows::openIncognitoWindow() {
    // restoreLast=false → a brand-new empty editor.
    auto* win = new MainWindow(nullptr, /*restoreLast=*/false);
    win->setAttribute(Qt::WA_DeleteOnClose);
    if (win->incognitoAction()->isEnabled())
      win->incognitoAction()->setChecked(true);  // no image yet → toggle allowed
    win->show();
  }

  void SiblingWindows::openProjectsWindow() {
    auto* win = new MainWindow();
    win->setAttribute(Qt::WA_DeleteOnClose);
    win->show();
    QTimer::singleShot(0, win, [win] { win->projects().flows.openProjects(); });
  }

  void SiblingWindows::openProjectWindowById(const QString& id) {
    auto* win = new MainWindow();
    win->setAttribute(Qt::WA_DeleteOnClose);
    win->show();
    if (!win->projects().loadProjectIntoCanvas(id)) win->close();
  }

  // Connected to qApp so the lambdas outlive the window that built the menu. A no-op off macOS.
  void SiblingWindows::refreshDockMenu([[maybe_unused]] const std::vector<Project>& projects) {
#ifdef Q_OS_MACOS
    // Last setAsDockMenu wins; owned by the app, not any window, so a closing window never dangles it.
    static QMenu* sDockMenu = nullptr;
    if (!sDockMenu) {
      sDockMenu = new QMenu();  // app-lifetime; owned by neither window
      sDockMenu->setAsDockMenu();
    }
    sDockMenu->clear();
    QObject::connect(sDockMenu->addAction("New Incognito Editor"), &QAction::triggered,
            qApp, [] { openIncognitoWindow(); });
    QObject::connect(sDockMenu->addAction("Open Projects…"), &QAction::triggered, qApp,
            [] { openProjectsWindow(); });

    // Most recently updated first; each opens in its own window.
    std::vector<Project> recents = projects;
    std::sort(recents.begin(), recents.end(), [](const Project& a, const Project& b) {
      return a.meta.updatedAt > b.meta.updatedAt;
    });
    constexpr std::size_t MAX_RECENTS = 8;
    if (recents.size() > MAX_RECENTS) recents.resize(MAX_RECENTS);
    if (!recents.empty()) {
      sDockMenu->addSeparator();
      for (const auto& pr : recents) {
        const QString id = QString::fromStdString(pr.meta.id);
        const QString name = QString::fromStdString(pr.meta.name);
        QObject::connect(sDockMenu->addAction(name), &QAction::triggered, qApp,
                [id] { openProjectWindowById(id); });
      }
    }
#endif
  }

}  // namespace stencil::gui
