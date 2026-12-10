#pragma once
// The points table's columns, chevron metrics and row delegate, private to the SelectionPanel*.cpp TUs.
#include <QResizeEvent>
#include <QScrollBar>
#include <QHBoxLayout>
#include <QTimer>
#include <QHeaderView>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTabWidget>
#include <algorithm>
#include <set>
#include <utility>
#include <QAbstractItemView>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QPainter>
#include <QPen>
#include <QStyledItemDelegate>
#include <QStyleOptionViewItem>
#include "../../support/skinPrefs.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "../../support/vice/inks.hpp"

namespace stencil::gui {

  // One for one with the browser's coordinates table (mainContent.js <thead>).
  enum PointCol { COL_INDEX = 0, COL_X, COL_Y, COL_PAGE_X, COL_PAGE_Y, COL_DEL, COL_COUNT };
  // …and with its lines table, the same widget so the two tabs read as one panel: the line's name,
  // colour and thickness, its points' colour and size, its point count, its eye and its bin.
  enum LineCol {
    LCOL_INDEX = 0, LCOL_NAME, LCOL_COLOR, LCOL_THICK, LCOL_POINT, LCOL_SIZE, LCOL_PTS, LCOL_EYE, LCOL_DEL,
    LCOL_COUNT
  };
  // A row the CANVAS selected; the view's own selection is the current row, what Delete acts on.
  inline constexpr int SELECTED_ROLE = Qt::UserRole + 1;
  // On a Lines row's name cell: the line's own name ('' = unnamed, shown as a muted "Line N").
  inline constexpr int NAME_ROLE = Qt::UserRole + 2;
  // On a Lines row's index cell: its line is hidden, so the row is dimmed.
  inline constexpr int HIDDEN_ROLE = Qt::UserRole + 3;
  inline constexpr int HOVERED_ROLE = Qt::UserRole + 4;   // the row under the pointer, here or on the canvas

  // Also the floating re-open chevron's (mainWindow PANEL_TOGGLE_BOX).
  inline constexpr int TOGGLE_BOX = 28;
  inline constexpr int TOGGLE_GLYPH = 16;

  // The Lines tab's fixed columns (browser .lines-table colgroup): the chips, the numbers, the count,
  // the eye and the bin; the name takes the rest.
  inline constexpr int LINE_COL_CHIP = 26;
  inline constexpr int LINE_COL_NUM = 30;
  inline constexpr int LINE_COL_PTS = 34;
  inline constexpr int LINE_COL_BTN = 26;

  // Browser .coordinates-table rows: one text line, td padding 6px above and below, a 1px rule.
  inline void fitTableRows(QTableWidget* t) {
    t->ensurePolished();
    t->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    t->verticalHeader()->setDefaultSectionSize(t->fontMetrics().height() + 13);
    t->updateGeometry();
  }

  // As tall as the OPEN page: a QTabWidget sizes to its tallest one, which left the card slack.
  class OpenPageTabs : public QTabWidget {
   public:
    using QTabWidget::QTabWidget;
    QSize sizeHint() const override {
      const QWidget* w = currentWidget();
      return w ? QSize(QTabWidget::sizeHint().width(), w->sizeHint().height()) : QTabWidget::sizeHint();
    }
    QSize minimumSizeHint() const override {
      const QWidget* w = currentWidget();
      return w ? QSize(QTabWidget::minimumSizeHint().width(), w->minimumSizeHint().height())
               : QTabWidget::minimumSizeHint();
    }
  };

  // A table no taller than its rows: a scroll area's own minimum is its scrollbars' length,
  // which outgrew the one-row empty message and left a blank band under it.
  class FitTable : public QTableWidget {
   public:
    using QTableWidget::QTableWidget;
    QSize minimumSizeHint() const override {
      const QSize base = QTableWidget::minimumSizeHint();
      return {base.width(), qMin(base.height(), sizeHint().height())};
    }

   protected:
    // A new row outruns the panel's relayout: the bar waits until the table has its room (or, capped, 150 ms),
    // else it flashes on a list that fits.
    void updateGeometries() override {
      const bool grew = rowCount() > rowsSeen;
      rowsSeen = rowCount();
      if (grew && isVisible() && !verticalScrollBar()->isVisible() && verticalScrollBarPolicy() == Qt::ScrollBarAsNeeded) {
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        QTimer::singleShot(150, this, [this] { releaseBar(); });
      }
      QTableWidget::updateGeometries();
    }
    void resizeEvent(QResizeEvent* e) override {
      QTableWidget::resizeEvent(e);
      if (height() >= sizeHint().height()) releaseBar();
    }

   private:
    void releaseBar() {
      if (verticalScrollBarPolicy() == Qt::ScrollBarAlwaysOff) setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    }
    int rowsSeen = 0;
  };

  // Every row out, its cell widgets through removeCellWidget: rows removed under them leave the
  // widgets in the view's persistent-editor set, and a later editor at a freed address skips Escape.
  // Rows whose widgets come with the table; a longer table makes the rest as they are shown, so its
  // cost follows the rows on screen (and LAZY_MARGIN either side, for a scroll's next frame).
  inline constexpr int LAZY_ROWS = 200;
  inline constexpr int LAZY_MARGIN = 20;

  // Both lists run newest first (browser panel/tableWindow.js newestAt): logical row i stays item i, so every
  // signal, edit and hover keeps its index, and the vertical header shows the rows bottom-up.
  inline void showNewestFirst(QTableWidget* t) {
    QHeaderView* h = t->verticalHeader();
    const int n = t->rowCount();
    {
      const QSignalBlocker quiet(h);   // the view relays itself out once below, not once per move (20k rows: 6 s)
      if (n > 1 && h->sectionsMoved() && h->visualIndex(0) == 0) h->reset();   // rebuilt in order: swap, never n moves
      if (!h->sectionsMoved())
        for (int v = 0; v < n / 2; ++v) h->swapSections(v, n - 1 - v);
      else
        for (int v = 0; v < n; ++v)   // rows added since: each new one moves to the top
          if (const int at = h->visualIndex(n - 1 - v); at != v) h->moveSection(at, v);
    }
    t->doItemsLayout();
  }

  // The rows `t` shows (logical, as a span of indices), widened by LAZY_MARGIN; first > last when it has none.
  // A viewport of height 0 (its tab not the one shown) shows the top only.
  inline std::pair<int, int> shownRows(const QTableWidget* t) {
    const int n = t->rowCount();
    const QHeaderView* head = t->verticalHeader();
    const int h = t->viewport()->height();
    const int top = head->visualIndexAt(0);
    const int bottom = h > 0 ? head->visualIndexAt(h - 1) : top;
    const int a = head->logicalIndex(top < 0 ? 0 : top), b = head->logicalIndex(bottom < 0 ? n - 1 : bottom);
    return {std::max(0, std::min(a, b) - LAZY_MARGIN), std::min(n - 1, std::max(a, b) + LAZY_MARGIN)};
  }

  inline void clearRowWidgets(QTableWidget* table, int r) {
    for (int c = 0; c < table->columnCount(); ++c)
      if (table->cellWidget(r, c)) table->removeCellWidget(r, c);
  }
  inline void clearRows(QTableWidget* table) {
    for (int r = 0; r < table->rowCount(); ++r) clearRowWidgets(table, r);
    table->setRowCount(0);
  }

  // A long table keeps widgets only on the rows `shown` names and LAZY_MARGIN more either side, so a
  // scroll back and forth does not remake them; `made` lists the rows that have them.
  inline void dropRowWidgetsOutside(QTableWidget* table, std::set<int>& made, std::pair<int, int> shown) {
    const int lo = shown.first - LAZY_MARGIN;
    const int hi = shown.second + LAZY_MARGIN;
    for (auto it = made.begin(); it != made.end();) {
      if (*it >= lo && *it <= hi && *it < table->rowCount()) { ++it; continue; }
      if (*it < table->rowCount()) clearRowWidgets(table, *it);
      it = made.erase(it);
    }
  }

  // A cell widget held at the cell's centre (browser td text-align/vertical-align center); a
  // bare one is stretched, or pinned to the top once its QSS caps its height.
  inline QWidget* centeredCell(QWidget* child, QWidget* parent) {
    auto* cell = new QWidget(parent);
    auto* lay = new QHBoxLayout(cell);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->addWidget(child, 0, Qt::AlignCenter);
    return cell;
  }

  inline constexpr QColor VICE_FOCUS_RING{0xe6, 0xb8, 0x00};   // rows.css .row-focused: #e6b800

  // A selected row is a flat accent outline; hover tint + text come from QSS. The Lines tab
  // marks its rows with SELECTED_ROLE, because there the canvas owns the selection.
  class PointRowDelegate : public QStyledItemDelegate {
   public:
    explicit PointRowDelegate(QObject* parent, int lastColumn = COL_COUNT - 1)
        : QStyledItemDelegate(parent), lastColumn(lastColumn) {}

    void paint(QPainter* p, const QStyleOptionViewItem& opt,
               const QModelIndex& idx) const override {
      // The selection fill is transparent via QSS; only the outline is stroked here.
      const bool vice = support::skinTraits().hasWholeRowPick;
      const auto* view = qobject_cast<const QAbstractItemView*>(opt.widget);
      // vice marks the whole row as the browser's <tr> is, the # cell and the bin's included (tiles.css).
      const bool rowPickedAny = vice && view && view->selectionModel() && view->selectionModel()->rowIntersectsSelection(idx.row(), idx.parent());
      const bool lit = idx.siblingAtColumn(1).data(HOVERED_ROLE).toBool();
      QStyleOptionViewItem cell(opt);
      if (rowPickedAny) cell.state |= QStyle::State_Selected;
      else if (lit && vice) p->fillRect(opt.rect, support::viceTokensNow().legend);
      // A hover rule's background stands in for the row's wash: the wash goes under it, as a td's over its tr.
      else if (lit && (opt.state & QStyle::State_MouseOver)) p->fillRect(opt.rect, idx.data(Qt::BackgroundRole).value<QBrush>());
      QStyledItemDelegate::paint(p, cell, idx);
      // A skin without the picked ring marks a picked row with its fill alone; rows.css .row-focused's gold, kept by vice.
      const bool picked = support::skinTraits().hasPickedRowRing && ((cell.state & QStyle::State_Selected) || idx.data(SELECTED_ROLE).toBool());
      if (!picked && !lit) return;
      const auto [hot, hotPx] = support::skinLook().rowRing();
      // The window's accent: the table's own Highlight is the QSS's transparent selection.
      const QColor accent = (opt.widget ? opt.widget->window()->palette() : opt.palette).color(QPalette::Highlight);
      const QColor ring = picked ? (vice ? VICE_FOCUS_RING : accent) : hot.isValid() ? hot : accent;
      const int w = picked ? 2 : hotPx;
      const QRect r = opt.rect;
      p->fillRect(QRect(r.left(), r.top(), r.width(), w), ring);
      p->fillRect(QRect(r.left(), r.bottom() - w + 1, r.width(), w), ring);
      if (idx.column() == 0) p->fillRect(QRect(r.left(), r.top(), w, r.height()), ring);
      if (idx.column() == this->lastColumn) p->fillRect(QRect(r.right() - w + 1, r.top(), w, r.height()), ring);
    }

    // A cell widget (the row's bin) takes the whole cell: the base insets it by the QSS
    // ::item padding, which clipped the bin and its hover ring. Real editors keep that inset.
    void updateEditorGeometry(QWidget* w, const QStyleOptionViewItem& opt,
                              const QModelIndex& idx) const override {
      const auto* view = qobject_cast<const QAbstractItemView*>(opt.widget);
      if (view && view->indexWidget(idx) == w) w->setGeometry(opt.rect);
      else QStyledItemDelegate::updateEditorGeometry(w, opt, idx);
    }

   private:
    int lastColumn;
  };

}  // namespace stencil::gui
