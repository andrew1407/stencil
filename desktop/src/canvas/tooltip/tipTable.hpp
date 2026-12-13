#pragma once
// The canvas hover tooltip's content, laid out and painted as the browser's .tooltip-table (css/components/
// controls.css): a collapsed 1px grid, 8px 12px cells, a bold header row and bold row labels, and tooltip.js
// showLine's "Hold Shift for all N points" under it. Browser twin: js/ui/tip/tooltip.js show / showLine.
#include "tipLook.hpp"

#include <QRect>
#include <QStringList>
#include <QVector>

class QPainter;

namespace stencil::gui {

  struct TipTable {
    QStringList head;            // the <th> row
    QVector<QStringList> rows;   // each body row's cells, its first a bold label
    int hintPoints = 0;          // > 0: the Shift hint for that many points follows the table
    bool operator==(const TipTable& o) const { return head == o.head && rows == o.rows && hintPoints == o.hintPoints; }
  };

  struct TipLayout {
    QMargins shadow;         // room round the box for its box-shadow
    QRect box;               // the tooltip's box, in the widget
    QRect table;             // the grid's outer lines included
    QVector<int> cols;       // each column's width between grid lines
    int rowH = 0;            // a row's height between grid lines
    QRect hint;              // empty without a hint
    QSize size() const { return box.size().grownBy(shadow); }
    // A cell's rect between its grid lines; row 0 is the header.
    QRect cell(int row, int col) const;
  };

  TipLayout layoutTipTable(const TipTable& t, const TipLook& look);
  // How many body rows a box `height` tall holds under `t`'s header and hint (at least one).
  qsizetype tipRowsRoom(const TipTable& t, const TipLook& look, int height);
  // The last row of a trimmed table: it counts the `left` rows left out.
  QStringList tipMoreRow(qsizetype left);
  // `t` with the body rows a box `height` tall holds: past that the last row counts the ones left out.
  TipTable fitTipRows(TipTable t, const TipLook& look, int height);
  void paintTipTable(QPainter& p, const TipLayout& lay, const TipTable& t, const TipLook& look);

}  // namespace stencil::gui
