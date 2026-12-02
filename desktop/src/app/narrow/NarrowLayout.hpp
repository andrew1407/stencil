#pragma once
// The window's narrow steps over its width (browser css/animations/responsive.css, collapse.css and
// chat/touch.css): ≤960 the points panel stacks under the canvas and folds up and down, ≤680 the
// toolbar tightens and an open chat is a centred modal over a backdrop, ≤460 the controls shrink.
#include "../../support/narrow/widthSteps.hpp"

#include <QObject>
#include <QPointer>
#include <QRect>
#include <functional>

class QMainWindow;
class QShortcut;
class QToolBar;
class QVariantAnimation;
class QWidget;

namespace stencil::gui {

  class ChatDock;
  class SelectionPanel;

  class NarrowLayout : public QObject {
   public:
    struct Widgets {
      QMainWindow* window = nullptr;
      QMainWindow* editor = nullptr;   // the shell the points panel docks in
      SelectionPanel* panel = nullptr;
      ChatDock* chat = nullptr;
      QToolBar* toolRow = nullptr;
      QWidget* canvasView = nullptr;   // the canvas' scroll area, under which the panel stacks
    };
    struct Hooks {
      std::function<bool()> fullscreen;   // fullscreen runs its own reveals: the window counts as wide
      std::function<int()> panelWidth;    // the side width the panel reopens at (PanelSlide::restoreWidth)
      std::function<void(int)> setPanelWidth;
      std::function<void()> panelPlaced;   // the grip, the reopen chevron and the canvas inset follow it
      std::function<void()> closeChat;     // the backdrop's press and Escape, through the chat toggle
      std::function<void()> dropChatPopover;   // the compact flag off before the chat changes shape
      std::function<void(Qt::DockWidgetArea)> redockChat;   // docked at `area`, at its remembered extent
      // A docked chat's width floor: its own (false), or CHAT_NARROW_MIN_W, so the window can reach 680 past it.
      std::function<void(bool)> squeezeChat;
    };
    // Open under the canvas, the panel has room for at least this many table rows (user report: one point, one row).
    static constexpr int STACKED_MIN_ROWS = 3;
    // …or, with no table to measure, this much under its header.
    static constexpr int STACKED_MIN_ROWS_H = 64;
    // The most of the editor's height its first, row-hugging height takes.
    static constexpr double STACKED_SHARE = 0.4;
    // Under 960 a side chat gives way to here: the editor's floor plus its own 260 kept the window over 680.
    static constexpr int CHAT_NARROW_MIN_W = 200;

    NarrowLayout(const Widgets& widgets, Hooks hooks);
    ~NarrowLayout() override;

    support::WidthStep step() const { return current; }
    bool panelStacked() const { return stacked; }
    bool panelFolded() const { return folded; }
    bool chatModal() const;
    // setPanelShown's branch while the panel is stacked: false = not stacked, the side slide runs.
    bool foldStacked(bool show, bool animate);
    // The chat formed as the modal before it opens or moves; its rect over the window (GLOBAL).
    void formChatModal();
    QRect chatModalRect() const;
    // Back to the wide layout (the side panel, the chat's own placement): before fullscreen and a save.
    void settleWide();
    // Re-reads the window's width (a resize does it on its own).
    void refresh();

   protected:
    bool eventFilter(QObject* obj, QEvent* event) override;

   private:
    void apply(support::WidthStep to);
    void applyToolbar(bool tight);
    void stackPanel(bool on);
    void setFolded(bool fold, bool animate);
    int foldedHeight() const;
    int roomForRows(int hint) const;
    void growToRows();
    void flyFold(bool fold, int open, int closed, int ms);
    void releaseChatModal();
    void syncScrim();

    Widgets ui;
    Hooks hooks;
    support::WidthStep current = support::WidthStep::WIDE;
    bool stacked = false;
    bool folded = false;
    Qt::DockWidgetArea sideArea = Qt::RightDockWidgetArea;
    int sideWidth = 0;   // the user's side width when it stacked
    int stackedHeight = 0;   // the open stacked height, kept across a fold
    QPointer<QVariantAnimation> foldAnim;
    bool chatFormed = false;   // the chat is the modal; its own placement below
    bool chatWasFloating = false;
    Qt::DockWidgetArea chatArea = Qt::LeftDockWidgetArea;
    QRect chatFloatRect;
    QPointer<QWidget> scrim;
    QPointer<QShortcut> escape;
  };

}  // namespace stencil::gui
