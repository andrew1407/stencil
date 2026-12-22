#pragma once
#include <QDeadlineTimer>
#include <QList>
#include <QPoint>
#include <QRect>
#include <QSize>
#include <algorithm>
#include <climits>
#include <cmath>
#include <deque>
#include <optional>

class QToolBar;
class QVariantAnimation;

namespace stencil::gui {

  class ChatFullscreen;

  // A docked chat as the edge reveal sees it (app/chat/ChatFullscreen): its side, its box in window px, whether
  // it stays (pinned) or comes in from its edge, and whether it is on screen now.
  struct FsChat {
    enum class Side { NONE, LEFT, RIGHT, TOP, BOTTOM };
    Side side = Side::NONE;
    QRect rect;
    bool pinned = true;
    bool shown = false;
  };

  // Fullscreen state plus its edge-band and scale arithmetic; nothing here owns a Qt object.
  class FullscreenController {
   public:
    // isFullScreen() is unreliable on macOS, so the mode tracks its own flag.
    bool active = false;
    // The kind: the window keeps its frame and size (browser 'window'), else it takes the screen ('screen').
    bool inWindow = false;
    bool wasToolbars = true;   // toggle states captured on entry, restored on exit
    bool wasPanel = true;
    // Read these, never isVisible(): an animated hide stays visible until the slide ends.
    std::optional<QPoint> pointer;   // a test's pointer (GLOBAL) in place of QCursor, where the platform cannot warp it
    bool barsShown = false;
    bool panelShown = false;
    // A surface leaving is out of reach until its exit has played: hovered back mid-way, it blinked in and went.
    QDeadlineTimer barsLeaving, panelLeaving;
    bool barsGoing() const { return !barsShown && !barsLeaving.hasExpired(); }
    bool panelGoing() const { return !panelShown && !panelLeaving.hasExpired(); }
    // The tool rows the edge reveal slides, cached on entry. The reveal follows the pointer's
    // moves; `tickQueued` folds a move's copies (one per ancestor) into one pass.
    QList<QToolBar*> bars;
    bool tickQueued = false;
    bool tickAfterDrag = false;   // a tick waits for the live icon drag's drop
    ChatFullscreen* chat = nullptr;   // the chat's pin and its reveal; owned by the window
    // The screen states asked of the platform whose echo has not landed, oldest first.
    std::deque<bool> asked;
    void noteAsk(bool screen) {
      asked.push_back(screen);
      if (asked.size() > ASK_CAP) asked.pop_front();
    }
    // The platform says the window does (`screen`) or does not take the screen: true when that is an ask's echo,
    // dropped with every older ask it overtook; false (and every ask void) when the system switched on its own.
    bool takeEcho(bool screen) {
      const auto at = std::find(asked.begin(), asked.end(), screen);
      if (at == asked.end()) { asked.clear(); return false; }
      asked.erase(asked.begin(), at + 1);
      return true;
    }
    QVariantAnimation* zoomAnim = nullptr;
    QSize zoomFromViewport;               // viewport size captured before the show/showNormal
    int zoomWaits = 0;                    // ticks spent waiting for the new geometry

    // On macOS the screen's top strip belongs to the auto-revealing system menu bar, so the band starts below it.
#ifdef Q_OS_MACOS
    static constexpr int REVEAL_TOP = 26;
#else
    static constexpr int REVEAL_TOP = 0;
#endif
    // Every edge's reveal band (browser fullscreen/triggers.js FS_TRIGGER_PX).
    static constexpr int EDGE_REVEAL_PX = 10;
    // The top's is wider (browser FS_TOP_TRIGGER_PX): near the edge the system's own menu bar comes first (user report).
    static constexpr int TOP_REVEAL_PX = 30;

    // Keep-zones are the revealed widgets plus a grace, so a cursor still ON them never leaves.
    static int toolbarKeepBand(int toolbarBottom) { return std::max(toolbarBottom + 24, 150); }
    static int panelKeepBand(int winWidth, int panelWidth) {
      return std::max(winWidth / 3, panelWidth + 140);
    }

    // `p` in window coordinates; `panelWidth` 0 while hidden. Asked separately because the bars move first.
    // The revealed panel's tab row sits inside the band, and the rows would push it out from under the cursor
    // (the browser's strip is an overlay): from over the panel, the rows never start to reveal.
    // `canvasLeft..canvasRight`: the canvas's own columns (window px); a docked chat beside them or
    // the revealed panel never starts a reveal (browser fullscreen/triggers.js canvasSpan). `edgeTop`: where the
    // band starts — below a pinned chat docked on top, else the top edge (REVEAL_TOP on the screen).
    bool wantBars(const QPoint& p, int toolbarBottom, bool isOverPanel = false,
                  int canvasLeft = INT_MIN, int canvasRight = INT_MAX, int edgeTop = REVEAL_TOP) const {
      if (!barsShown && (isOverPanel || p.x() < canvasLeft || p.x() > canvasRight)) return false;
      // Below a pinned top chat the keep zone's floor starts at its foot: from the window top, a row not laid out yet
      // (bottom 0) left a pointer under the chat outside it, and the rows came and went for ever (user report).
      const int floor = edgeTop > REVEAL_TOP ? edgeTop + toolbarKeepBand(0) : 0;
      return barsShown ? (p.y() < std::max(toolbarKeepBand(toolbarBottom), floor))
                       : (p.y() >= edgeTop && p.y() < edgeTop + TOP_REVEAL_PX);
    }
    // `areaRight`: the right edge of the canvas, or of the panel once it shows (a chat docked past it reveals nothing).
    // `overChat`: the pointer is on a chat docked beside the panel, which holds a shown panel up and reveals none.
    bool wantPanel(const QPoint& p, const QSize& win, int panelWidth, int areaRight = -1, bool overChat = false) const {
      if (panelShown && overChat) return true;
      const int right = areaRight < 0 ? win.width() : areaRight;
      if (p.x() > right) return false;
      return panelShown ? (p.x() > right - panelKeepBand(win.width(), panelWidth))
                        : (p.x() > right - EDGE_REVEAL_PX);
    }
    // An unpinned chat comes with its edge's group (the rows on top, the panel on the right) and alone at the
    // left and bottom: from a band at its window edge, staying while the pointer is on it.
    static bool wantChat(const QPoint& p, const QSize& win, const FsChat& c, bool bars, bool panel) {
      switch (c.side) {
        case FsChat::Side::TOP: return bars;
        case FsChat::Side::RIGHT: return panel;
        // The band keeps it as well as its own box: a chat sliding in from 0 wide is not under the pointer yet, and
        // leaving it there hid it at once, to come again from the band (the flapping, narrowed chat).
        case FsChat::Side::LEFT: return p.x() < EDGE_REVEAL_PX || (c.shown && c.rect.contains(p));
        case FsChat::Side::BOTTOM: return p.y() > win.height() - EDGE_REVEAL_PX || (c.shown && c.rect.contains(p));
        case FsChat::Side::NONE: break;
      }
      return false;
    }

    // Cursor outside the window: skipped, not counted as a leave.
    static bool cursorInside(const QPoint& p, const QSize& win) {
      return p.x() >= 0 && p.y() >= 0 && p.x() <= win.width() && p.y() <= win.height();
    }

    // Empty when the ratio is degenerate or invisibly close to 1; the caller polls again for now == from.
    static std::optional<double> handoffRatio(const QSize& from, const QSize& now) {
      if (!from.isValid() || from.isEmpty() || now.isEmpty()) return std::nullopt;
      const double r = std::min(double(from.width()) / now.width(),
                                double(from.height()) / now.height());
      if (r < 0.05 || r > 20.0 || std::abs(r - 1.0) < 0.01) return std::nullopt;
      return r;
    }
    static constexpr size_t ASK_CAP = 8;   // a platform that drops echoes leaves no more than this behind
    static constexpr int ZOOM_WAIT_LIMIT = 12;   // bounded, so a WM that never resizes just skips
  };

}  // namespace stencil::gui
