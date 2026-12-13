#pragma once
// The chat dock's placement and motion: its show and hide slide, Sliding's pour, the float and compact popover,
// moves between edges and the page gap they carry ([chatGapless]). Browser twin: ui/chat/panel/ and
// ui/chat/dock.js.
#include <QPixmap>
#include <QPointer>
#include <QRect>
#include <QSize>
#include <Qt>
#include <functional>

class QAction;
class QDockWidget;
class QGraphicsOpacityEffect;
class QMainWindow;
class QScrollArea;
class QVariantAnimation;
class QWidget;

namespace stencil::gui {

  class ChatDock;
  class DisintegrateOverlay;
  class DockEdgeOverlay;
  class NarrowLayout;
  class FullscreenController;
  struct WindowActions;

  class ChatDockHost {
   public:
    struct Hooks {
      QMainWindow* window = nullptr;
      WindowActions* acts = nullptr;
      std::function<ChatDock*()> chatDock;
      std::function<bool()> tearingDown;
      std::function<NarrowLayout*()> narrow;
      std::function<QScrollArea*()> scroll;
      std::function<FullscreenController*()> fullscreen;
      std::function<QWidget*(QAction*)> buttonForAction;
      std::function<void()> clearPopoverAnchor;
      std::function<void()> settleFoldLayout;
      std::function<void()> positionChatEdge;
      std::function<void()> syncToastInset;
      std::function<DockEdgeOverlay*()> chatEdge;
    };
    explicit ChatDockHost(Hooks hooks) : hooks(std::move(hooks)), w(*this->hooks.window) {}

    // `caret`: a shown chat's composer takes the focus once it lands; fullscreen's edge reveal brings it in without
    // (ChatFullscreen: a focused composer keeps an unpinned chat up).
    void setChatShown(bool shouldShow, bool shouldAnimate, bool caret = true);
    void setChatShownAtOnce(bool shouldShow, bool caret = true);
    void flyFloatingChat(bool shouldShow);
    void dockChatTo(Qt::DockWidgetArea area);
    QPointer<gui::DisintegrateOverlay> chatSurfaceFlight(Qt::DockWidgetArea area, bool shouldGather, int ms,
                                                         const std::function<void(int)>& pin, int full);
    // `revealFrom` (GLOBAL): where the float grows out of in place of the chat icon (a drop's cursor).
    void toggleChatFloat(const QRect& revealFrom = QRect());
    // The chat icon's popover shape (browser chat/panel.js openCompact): the SAME dock, floated by the icon.
    void openChatCompact(QWidget* anchor);
    bool chatCompactShowing() const;
    void openChatCompactNow(QWidget* anchor);
    QRect compactChatRect(QWidget* anchor) const;
    void dropChatVeil();
    void stopChatAnim();
    void restoreChatFloor();   // the dock's own min/max back: a skin's restyle re-lays it at its wider header's floor
    // Sliding: the docked chat pours its picture out of its toggle and back while its space slides on the same `ms`;
    // false = not Sliding. `shut`: the chat's closed extent.
    bool pourDockedChat(bool shouldShow, int ms, const std::function<void(int)>& pin, int full, int shut);
    // Transition: the chat's open picture held to its edge while its space slides; false = not Transition.
    bool revealDockedChat(bool shouldShow, const std::function<void(int)>& pin, int full);
    void pourChatMove(Qt::DockWidgetArea area, const std::function<void()>& place);
    // A move's room, one slide over `ms`: the `leftRoom` px the chat leaves at `from` close as its `full` opens at `to`.
    void slideChatRoom(Qt::DockWidgetArea from, int leftRoom, Qt::DockWidgetArea to, int full, int ms);
    // `px` of room held at the `side` a moved chat left, by an empty dock; released removes it.
    void setMoveRoom(Qt::DockWidgetArea side, int px);
    void releaseMoveRoom();
    // A cover for `surface` in the window's own background: what a pouring chat's space shows.
    QWidget* groundCover(QWidget* surface);
    void freezeChatBody(bool isHorizontal);
    void thawChatBody();
    void fitChatOpening();   // a portrait window opens the chat on top, else on the left
    void setChatCompactPopover(bool isOn);
    // Browser FLOAT_DEFAULT, ported to this window's top-left; clamped to its own screen.
    QRect defaultChatFloatRect() const;
    // Opened on `area`'s edge, or slid there from wherever it shows.
    void openChatDocked(Qt::DockWidgetArea area);
    // Opened or moved as a float with its top-left on `global` (GLOBAL), kept on the window's screen.
    void openChatFloatingAt(const QPoint& global);

    QVariantAnimation* chatAnim = nullptr;
    int chatRestoreExtent[2] = {0, 0};   // the size it reopens at, per axis: [0] a top/bottom height, [1] a side width
    QSize chatNaturalMin;
    QPointer<QGraphicsOpacityEffect> chatVeil;
    QPointer<QWidget> chatCover;   // Sliding's cover, dropped with the veil
    // The window as it stood before a fullscreen reveal: what lies under an unpinned chat coming in over the
    // picture (it keeps its place, OverlayScrollArea), worn by it while its motes land.
    QPixmap fsBefore;
    QPointer<QWidget> chatFrozenBody;   // the chat's body held at its photographed extent under chatCover
    // Always through setChatCompactPopover: the dock must hear it too, or it stays undraggable.
    bool chatCompactPopover = false;
    bool chatPlaced = false;   // the user placed the chat this session: no more opening fit (browser dock.js `chosen`)
    bool chatClosing = false;
    bool chatGapless = false;   // setChatGapless: the window's separator at 0, the gap inside the chat's extent
    QPointer<QDockWidget> moveRoom;   // setMoveRoom's stand-in for the room a moved chat left
    int chatPourRun = 0;   // the pour in the air; a later toggle retires it before it lands
    Qt::DockWidgetArea chatCompactPrevArea = Qt::LeftDockWidgetArea;
    QRect chatFloatRect;
    QRect chatRevealFrom;   // GLOBAL: set only while a drop opens the float, which grows out of it

    std::function<void(int)> chatExtentPin(bool isHorizontal);
    // The chat's whole space on `area`, its dock and the page gap beside it, as one length (px).
    std::function<void(int)> chatSpacePin(Qt::DockWidgetArea area);
    int pageGap() const;   // px between a docked chat and the editor: none in fullscreen, as the browser's
    // Fullscreen with a docked chat shown at `edge`: a surface's motes leave from and land at its foot, never inside it.
    bool chatStandsAt(Qt::DockWidgetArea edge) const;
    void setChatGapless(bool isOn);

    void settleChatHover();

   private:
    ChatDock* chatDock() const { return hooks.chatDock(); }
    bool tearingDown() const { return hooks.tearingDown(); }
    NarrowLayout* narrow() const { return hooks.narrow(); }
    FullscreenController& fullscreen() const { return *hooks.fullscreen(); }
    Hooks hooks;
    QMainWindow& w;
  };

}  // namespace stencil::gui
