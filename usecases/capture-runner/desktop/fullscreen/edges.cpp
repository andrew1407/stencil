// fullscreen-edges under usecases/docs/desktop/img: fullscreen in the window with the chat docked on the
// left and unpinned, the pointer at each edge in turn — the right brings the points panel, the left the
// chat, the top the tool rows — and back over the picture between them, each surface leaving again.
// Driven as tests/app/view/MainWindow.fullscreenChat.gui.cpp drives it, through the controller's pointer.
#include "../captureStrip.hpp"

#include "CanvasWidget.hpp"
#include "ChatDock.hpp"
#include "ChatFullscreen.hpp"

#include <QCursor>
#include <QToolButton>

using namespace stencil::gui;

void MainWindowGuiTest::fullscreenEdgesShot(MainWindow& win, const ShotSet& shots) {
  if (!shots.has("fullscreen-edges")) return;
  useProject(win, "cat", "Cat sketch", subject());
  win.canvas->setLines(catLines());
  win.acts.chat->setChecked(true);
  waitUntil([&] { return win.chatDock->isVisible(); }, 2000);
  win.parts.chatDockHost.dockChatTo(Qt::LeftDockWidgetArea);
  pumpFor(400);
  win.parts.fullscreen.toggleFullscreenKind(/*inWindow=*/true);
  pumpFor(600);
  auto* lock = win.chatDock->findChild<QToolButton*>(QStringLiteral("chatFsLock"));
  FullscreenController& fs = win.parts.fullscreen.state;
  if (!fs.active || !lock) {
    std::printf("  fullscreen-edges SKIPPED (%s)\n", fs.active ? "no chat lock" : "no fullscreen");
  } else {
    lock->click();   // unpinned: the chat leaves the canvas and comes in from its edge
    const QPoint mid(win.width() / 2, win.height() / 2);
    const auto away = [&] { return !fs.barsShown && !fs.panelShown && fs.chat->isAway(); };
    fs.pointer = win.mapToGlobal(mid);
    win.parts.fullscreen.fsHoverTick();
    waitUntil(away, 3000);
    fit(win);
    Strip strip(&win, QStringLiteral("fullscreen-edges"));
    // Each move is filmed as it plays, then held once `settled` says the surfaces are where it leaves them.
    const auto hover = [&](QPoint at, const std::function<bool()>& settled) {
      const QPoint global = win.mapToGlobal(at);
      strip.point(global);
      QCursor::setPos(global);
      fs.pointer = global;
      win.parts.fullscreen.fsHoverTick();
      for (int i = 0; i < 8; ++i) {
        pumpFor(60);
        clearToasts(&win);
        strip.frame();
      }
      waitUntil(settled, 3000);
      pumpFor(150);
      clearToasts(&win);
      strip.frame(DWELL);
    };
    hover(mid, away);
    hover(QPoint(win.width() - 3, win.height() / 2), [&] { return fs.panelShown; });
    hover(mid, away);
    hover(QPoint(3, win.height() / 2), [&] { return !fs.chat->isAway() && win.chatDock->isVisible(); });
    hover(mid, away);
    hover(QPoint(win.width() / 2, 3), [&] { return fs.barsShown; });
    hover(mid, away);
    lock->click();
    std::printf("  fullscreen-edges/ (frames)\n");
  }
  fs.pointer.reset();
  if (fs.active) win.parts.fullscreen.toggleFullscreenKind(true);
  pumpFor(600);
  win.acts.chat->setChecked(false);
  pumpFor(300);
}
