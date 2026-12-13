#pragma once
// The docks around the editor and how they move: the points panel's slide and its grip, the toolbar rows' pour,
// the selected-line bar's dust, the chat's resize edge and drop bands, and the toast inset that follows them.
// The chat dock's own motion is ChatDockHost. Browser twin: ui/panel/ (the coordinate panel's fold).
#include <QPointer>
#include <QRect>
#include <QSize>
#include <functional>
#include <utility>

class QDockWidget;
class QGraphicsOpacityEffect;
class QMainWindow;
class QScrollArea;
class QToolBar;
class QVariantAnimation;
class QVBoxLayout;
class QWidget;

namespace stencil::gui {

  class CardSlide;
  class ChatDock;
  class ChatDockHost;
  class DisintegrateOverlay;
  class FullscreenMode;
  class NarrowLayout;
  class Notifications;
  class SelectedLineBar;
  class SelectionPanel;
  struct HotkeyTable;
  struct PaintedTheme;
  struct PanelSlide;
  struct Settings;
  struct ToolbarControls;
  struct WindowActions;
  struct WindowOverlays;

  // The selected-line bar's space easing open or shut, ms (browser easeBoxHeight.js BOX_RESIZE_MS).
  inline constexpr int SELECTED_BAR_SLOT_MS = 380;
  class DockEdgeOverlay;

  class DockChrome {
   public:
    struct Hooks {
      QMainWindow* window = nullptr;   // the shell whose docks these are
      WindowActions* acts = nullptr;
      HotkeyTable* keys = nullptr;
      WindowOverlays* overlays = nullptr;
      PaintedTheme* painted = nullptr;
      PanelSlide* panelSlide = nullptr;
      Settings* settings = nullptr;
      ToolbarControls* tools = nullptr;
      ChatDockHost* chatDockHost = nullptr;
      FullscreenMode* fullscreen = nullptr;
      std::function<bool()> showCovered;   // a logo show holds the chrome
      std::function<bool()> tearingDown;
      std::function<QVBoxLayout*()> centralLayout;
      std::function<ChatDock*()> chatDock;
      std::function<QMainWindow*()> editor;
      std::function<NarrowLayout*()> narrow;
      std::function<Notifications*()> notify;
      std::function<QScrollArea*()> scroll;
      std::function<SelectedLineBar*()> selectedLineBar;
      std::function<QDockWidget*()> selectedLineDock;
      std::function<SelectionPanel*()> selPanel;
      std::function<void(bool animate)> spinControlsPill;
    };
    explicit DockChrome(Hooks hooks) : w(*hooks.window), hooks(std::move(hooks)) {}

    // The side panel's show/hide slide (DockChromePlace.cpp).
    void slidePanel(bool show, bool animate);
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
    // Sliding: the side panel and the toolbar rows pour their picture out of their toggle and back while their
    // space slides on the same `ms`; false = not Sliding.
    bool pourPanel(bool shouldShow, int full, int ms);
    QRect panelCard() const;
    // Transition: the open card's picture slides with the dock's moving edge (cardSlide.hpp); false = not Transition.
    bool slidePanelCard(bool shouldShow, int full, int from);
    void rideCardSlide(int width);   // placed for the dock at `width`, each frame of the slide
    bool pourBars(const QList<QToolBar*>& bars, bool shouldShow, int ms);
    void releaseBarsVeils();
    void settleFoldLayout();
    // The edge bands a chat drag drops on, up until `stillDragging` turns false.
    void showChatDockZones(std::function<bool()> stillDragging);

    // The canvas ↔ panel handle (browser .panel-resizer): it takes the pointer, so it wears the resize cursor.
    DockEdgeOverlay* panelGrip = nullptr;
    int panelGripStart = 0;   // the panel's width when the handle was grabbed
    // The chat's resize handle, a strip inside the dock's own edge (browser .chat-resizer).
    DockEdgeOverlay* chatEdge = nullptr;
    int chatEdgeStart = 0;   // the dock's extent when the handle was grabbed
    QPointer<QGraphicsOpacityEffect> panelVeil;
    QPointer<QVariantAnimation> barSlot;   // the selected-line bar's space in motion
    bool barSlotClosing = false;
    QPointer<CardSlide> cardSlide;
    int cardAnchor = 0;   // the dock's still edge, editor x: its right when docked right, else its left
    int cardOff = 0;      // the card's left edge from the dock's moving edge, measured inward
    bool cardRight = true;
    QPointer<QWidget> panelCover;   // Sliding's cover (DockChromePour.cpp), dropped with the veil
    // The window as it stood before a fullscreen reveal: what lies under the panel coming in over the picture
    // (it keeps its place, OverlayScrollArea), worn by it while its motes or picture land.
    QPixmap fsBefore;
    QList<QPointer<QWidget>> barsCovers;

   private:
    QMainWindow& w;
    Hooks hooks;
  };

}  // namespace stencil::gui
