#pragma once
// The docks around the editor and how they move: the chat dock's placement, slide, float and compact popover,
// the points panel's slide and its grip, the selected-line bar's dust, and the resize edges and toast inset
// that follow them. Browser twin: ui/chat/panel/ and ui/panel/ (the coordinate panel's fold).
#include <QPointer>
#include <QRect>
#include <QSize>
#include <functional>

class QDockWidget;
class QGraphicsOpacityEffect;
class QToolBar;
class QVariantAnimation;
class QWidget;

namespace stencil::gui {

  class MainWindow;
  class DisintegrateOverlay;

  // The selected-line bar's space easing open or shut, ms (browser easeBoxHeight.js BOX_RESIZE_MS).
  inline constexpr int SELECTED_BAR_SLOT_MS = 380;
  class DockEdgeOverlay;

  class DockChrome {
   public:
    explicit DockChrome(MainWindow& w) : w(w) {}

    // Browser parity: each chevron lives where its menu is, NOT in the top toolbar.
    void buildOverlayArrows();
    void syncToastInset();
    void updatePanelReopenButton();
    void positionPanelReopenButton();
    // centralLayout's right inset: the panel-open gap, the reopen chevron's band, or a slide between them.
    void setCanvasRightInset(int right);
    void positionPanelGrip();
    void positionChatEdge();
    // Browser mainContent.js surface flight; panelVeil hides the panel so the motes ARE it.
    QPointer<gui::DisintegrateOverlay> panelSurfaceFlight(bool shouldGather, int ms, int full);
    void releasePanelVeil();
    // Browser panel/selectionBarMotion.js barIn/Out: particles, or a slide / growth in Sliding and Transition.
    void dustSelectedLineBarIn();
    void dustSelectedLineBarOut();
    QPoint selectedLineBarDustPoint(const QRect& barPicture, bool isClosing);
    QRect barHome(const QPoint& editorPoint) const;
    // The bar's space easing open or shut under it (browser selectionBarMotion.js slot); shut, the dock hides.
    void slideSelectedLineSlot(bool open);
    // `done` on `ctx` once the bar's space has shut, at once when none moves; `reopened` instead when a
    // selection brings the bar back first.
    void whenSelectedLineSettled(QObject* ctx, std::function<void()> done, std::function<void()> reopened = {});
    void setInfoGap(bool on);   // the Image Size dock's 8px top margin, dropped while the bar is up
    bool selectedLineClosing() const { return barSlot && barSlotClosing; }
    int selectedLineSpace() const;   // the bar's dock height while it is up and not shutting, else 0
    void fitSelectedLineDock();   // the dock at the bar's own height, unless its space is in motion
    int selectedLineFit() const;   // that height
    void setChatShown(bool shouldShow, bool shouldAnimate);
    void setChatShownAtOnce(bool shouldShow);
    void flyFloatingChat(bool shouldShow);
    void dockChatTo(Qt::DockWidgetArea area);
    QPointer<gui::DisintegrateOverlay> chatSurfaceFlight(Qt::DockWidgetArea area, bool shouldGather, int ms,
                                                         const std::function<void(int)>& pin, int full);
    // `revealFrom` (GLOBAL): where the float grows out of in place of the chat icon (a drop's cursor).
    void toggleChatFloat(const QRect& revealFrom = QRect());
    void openChatCompactNow(QWidget* anchor);
    QRect compactChatRect(QWidget* anchor) const;
    void dropChatVeil();
    void stopChatAnim();
    void restoreChatFloor();   // the dock's own min/max back: a skin's restyle re-lays it at its wider header's floor
    // Sliding: the docked chat, the side panel and the toolbar rows pour their picture out of their toggle and
    // back while their space slides on the same `ms`; false = not Sliding. `shut`: the chat's closed extent.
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
    bool pourPanel(bool shouldShow, int full, int ms);
    QRect panelCard() const;
    bool pourBars(const QList<QToolBar*>& bars, bool shouldShow, int ms);
    void releaseBarsVeils();
    void freezeChatBody(bool isHorizontal);
    void thawChatBody();
    void settleFoldLayout();
    void fitChatOpening();   // a portrait window opens the chat on top, else on the left
    void setChatCompactPopover(bool isOn);
    // Browser FLOAT_DEFAULT, ported to this window's top-left; clamped to its own screen.
    QRect defaultChatFloatRect() const;
    // The edge bands a chat drag drops on, up until `stillDragging` turns false.
    void showChatDockZones(std::function<bool()> stillDragging);
    // Opened on `area`'s edge, or slid there from wherever it shows.
    void openChatDocked(Qt::DockWidgetArea area);
    // Opened or moved as a float with its top-left on `global` (GLOBAL), kept on the window's screen.
    void openChatFloatingAt(const QPoint& global);

    // The canvas ↔ panel handle (browser .panel-resizer): it takes the pointer, so it wears the resize cursor.
    DockEdgeOverlay* panelGrip = nullptr;
    int panelGripStart = 0;   // the panel's width when the handle was grabbed
    // The chat's resize handle, a strip inside the dock's own edge (browser .chat-resizer).
    DockEdgeOverlay* chatEdge = nullptr;
    int chatEdgeStart = 0;   // the dock's extent when the handle was grabbed
    QVariantAnimation* chatAnim = nullptr;
    int chatRestoreExtent[2] = {0, 0};   // the size it reopens at, per axis: [0] a top/bottom height, [1] a side width
    QSize chatNaturalMin;
    QPointer<QGraphicsOpacityEffect> chatVeil;
    QPointer<QGraphicsOpacityEffect> panelVeil;
    QPointer<QVariantAnimation> barSlot;   // the selected-line bar's space in motion
    bool barSlotClosing = false;
    QPointer<QWidget> chatCover, panelCover;   // Sliding's covers (DockChromePour.cpp), dropped with the veils
    // The window as it stood before a fullscreen reveal: what lies under the panel or an unpinned chat coming in over
    // the picture (it keeps its place, OverlayScrollArea), worn by them while their motes or picture land.
    QPixmap fsBefore;
    QList<QPointer<QWidget>> barsCovers;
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
    MainWindow& w;
  };

}  // namespace stencil::gui
