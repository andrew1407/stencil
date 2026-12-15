#pragma once
#include <QPoint>
#include <QPointer>
#include <QWidget>
#include <functional>
#include <optional>

#include "toolbarLayout.hpp"

class QFrame;
class QLabel;

// The Top menu look board: a working copy of the layout, rebuilt after every change. A click excludes or
// restores, the pencil renames, a drag moves an item or a section, and the ＋ tile grows a new section.
// Browser twin: ui/toolbarLook/board.js + boardDrag.js.
namespace stencil::gui {

  class FlowLayout;

  class ToolbarLookBoard : public QWidget {
    Q_OBJECT
   public:
    explicit ToolbarLookBoard(QWidget* parent = nullptr);
    ~ToolbarLookBoard() override;   // a drag cut short gives the cursor back
    void setLayoutData(const support::ToolbarLayout& layout);
    const support::ToolbarLayout& layoutData() const { return layout; }

    // Where a drop of `kind` ("item" | "section") `id` at `pos` (board coordinates) lands: a row — a section's
    // items, or the board's sections — and the place in it, the dragged one aside; or the ＋ tile.
    struct Spot {
      QWidget* row = nullptr;
      int index = 0;
      bool isPlus = false;
    };
    std::optional<Spot> spotAt(const QPoint& pos, const QString& kind, const QString& id) const;
    // The layout a drop at `spot` makes. Public with spotAt for the headless test.
    support::ToolbarLayout layoutFor(const Spot& spot, const QString& kind, const QString& id) const;
    void toggleItem(const QString& id);
    void toggleSection(const QString& id);
    void showWhole(const QString& sectionId);   // the section and everything in it shown (a double click)
    void recolor(const QString& sectionId, const QString& color);   // the title's colour; empty = the theme's (ToolbarLookBoardHead.cpp)

    // Left out, faded as the browser's .tl-off: a section to 55%, an icon a little less so, to 70%.
    static constexpr double SECTION_OFF_OPACITY = 0.55;
    static constexpr double ITEM_OFF_OPACITY = 0.7;

   signals:
    void changed(const support::ToolbarLayout& layout);
    void refused(const QString& why);   // a locked item or its section asked to hide

   protected:
    bool eventFilter(QObject* obj, QEvent* event) override;
    void mouseMoveEvent(QMouseEvent* e) override;      // a drag the board holds the mouse for
    void mouseReleaseEvent(QMouseEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;         // Escape puts a drag back
    bool event(QEvent* e) override;                    // a drag whose release can no longer come goes back
    void changeEvent(QEvent* e) override;   // a theme flip re-tints the glyphs

   private:
    void render();
    const support::ToolbarLayoutSection* sectionData(const QString& id) const;   // null when the layout has none
    void commit(const support::ToolbarLayout& next);
    QWidget* buildSection(const support::ToolbarLayoutSection& sec);
    QWidget* buildPlus();   // the ＋ tile (ToolbarLookBoardPlus.cpp)
    void setPlusState(bool hot, bool idle);
    QWidget* buildItem(const support::ToolbarLayoutSection& sec, const support::ToolbarLayoutItem& it);
    QWidget* buildHead(const support::ToolbarLayoutSection& sec, QWidget* frame);   // caption, pencil, palette, reset
    void rename(const QString& sectionId, QWidget* header);
    void pickColor(const QString& sectionId, QWidget* chip);
    // The parts' events, in eventFilter's order (ToolbarLookBoardDrag.cpp): true when one is taken.
    bool endRenameAway(QWidget* w, QEvent* event);
    bool cancelRename(QWidget* w, QEvent* event);
    bool passHover(QWidget* w, QEvent* event);
    bool showWholeOnDouble(QWidget* w, QEvent* event);
    bool trackPointer(QWidget* w, QEvent* event);
    void refreshPointer();   // after a rebuild: what is under a still pointer is hovered, with its cursor
    void startDrag(QWidget* source);
    void followPointer(const QPoint& global);
    void endDrag(bool drop);
    // The dashed gap standing where the carried one would land (ToolbarLookBoardSlot.cpp).
    void openGap(QWidget* source, const QString& kind);
    void moveGap(const Spot& spot);
    void placeGap(const Spot& spot);
    void markTarget();
    void markDragging(bool isOn);
    void closeGap();
    std::optional<Spot> gapSpot() const;
    // Runs `mutate`, then glides every item and section from where it stood (ToolbarLookBoardMotion.cpp).
    void slide(const std::function<void()>& mutate);
    // A toggle restyles the widgets standing, never rebuilds them: the one under the pointer keeps its hover and cursor.
    void restyle(const QString& toggled);
    void wearState(QWidget* item, bool isOff, bool isSectionOff);
    void ease(QWidget* w, double to, bool animate);
    QList<QWidget*> movers() const;
    void settle();

    support::ToolbarLayout layout;
    FlowLayout* flow = nullptr;
    QPointer<QFrame> gap;          // the placeholder while a drag runs
    QPointer<QWidget> carried;     // the item or section being dragged, hidden meanwhile
    QPointer<QWidget> plusTile;    // the ＋ tile: beckons while an item is carried, lit while one is over it
    QPointer<QWidget> pressed;      // the item or section a press may start dragging
    QPointer<QWidget> pressedVia;   // the widget that took that press, whose moves are watched
    QPoint pressAt;
    QPointer<QLabel> ghost;        // the carried picture, while a drag runs
    QPointer<QWidget> renaming;    // the open name field, while a section is renamed
    QPoint grabOffset;             // where in it the pointer holds it
    QString dragKind, dragId;      // "item" | "section", and which
  };

}  // namespace stencil::gui
