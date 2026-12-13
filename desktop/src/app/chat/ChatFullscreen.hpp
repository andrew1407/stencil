#pragma once
// The chat's fullscreen pin and reveal: the lock left of the placement arrows, and an unpinned docked chat that
// leaves the canvas whole and comes in from its edge — with the tool rows on top, with the panel on the right,
// alone at the left and bottom (FullscreenController::wantChat). Browser twins: js/ui/chat/fsLock.js and
// js/ui/fullscreen/zones.js.
#include "FullscreenController.hpp"
#include "../../support/theme/theme.hpp"

#include <QDeadlineTimer>
#include <QList>
#include <QObject>
#include <QPointer>
#include <functional>

class QAction;
class QMainWindow;
class QToolButton;

namespace stencil::gui {

  class ChatDock;

  class ChatFullscreen : public QObject {
    Q_OBJECT
   public:
    struct Hooks {
      std::function<void(bool show, bool animate)> setShown;   // the dock's own slide in or out
      std::function<void(Qt::DockWidgetArea)> place;          // re-dock a chat that is away, with no flight
      // The surfaces the chat comes with at `side` (the tool rows on top, the panel on the right), and
      // switching them on or off at once, for the group's one flight.
      std::function<QList<QWidget*>(FsChat::Side)> partners;
      std::function<void(FsChat::Side, bool show)> snapPartners;
      std::function<bool()> reveals;    // Visuals ▸ Reveal panels at the edges: off, no lock and the chat stays
    };
    ChatFullscreen(QMainWindow* window, ChatDock* dock, FullscreenController& fs, QAction* chatAct, Hooks hooks,
                   QObject* parent);

    // The chat as the edge reveal sees it; NONE while it is closed or floats.
    FsChat edge() const;
    // One pointer move in fullscreen (window px), once the rows and the panel decided (`barsMove`, `panelMove`:
    // they change now). The side whose partner it flew with as one picture, which the caller then leaves alone.
    FsChat::Side follow(const QPoint& p, const QSize& win, bool bars, bool panel, bool barsMove, bool panelMove);
    // Fullscreen entered or left, the pin flipped, the chat floated or docked: the lock and the chat follow.
    void sync();
    // An unpinned chat moved to another edge leaves through the edge it was at and waits at the new one; false
    // when the move is an ordinary one.
    bool moveAway(Qt::DockWidgetArea area);
    void restyle(const Palette& pal);
    // Hidden by the reveal: still open, so the chat toggle stays on.
    bool isAway() const { return away; }
    // Unpinned and in, it lies over the canvas (which keeps its place under it) rather than beside it.
    bool overCanvas() const;

   protected:
    // The chat toggle's shortcut while the chat is away brings it in and focuses the composer, instead of closing it.
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    void setAway(bool on, bool animate);
    // The chat and its partners at `side` in or out together, as one picture from the window edge while the motion
    // flies; false without the partner hooks.
    bool flyGroup(FsChat::Side side, bool show);
    void paint();
    bool pointerOnChat() const;
    // Its composer has the focus: the pointer leaving never takes the chat, which goes by the ordinary rule once the
    // focus leaves (browser fullscreen/zones.js composing).
    bool composing() const;
    void composerLeft(QWidget* old, QWidget* now);

    QMainWindow* window;
    QPointer<ChatDock> dock;
    FullscreenController& fs;
    QPointer<QAction> chatAct;
    Hooks hooks;
    QToolButton* lock = nullptr;
    bool pinned = true;   // session-only, as the browser's
    bool away = false;
    bool held = false;    // opened while unpinned: it stays until the pointer has been on it
    bool moving = false;  // leaving for another edge: the old edge's band must not call it back meanwhile
    QDeadlineTimer leaving;   // its exit still playing: no band brings it back meanwhile (FullscreenController::barsGoing)
    QColor text, accent, chip;   // the palette the lock is painted in (restyle)
  };

}  // namespace stencil::gui
