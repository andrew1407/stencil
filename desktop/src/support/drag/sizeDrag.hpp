#pragma once
// Dragging a line thickness or a point size out of a number field or a table's number cell: past the press
// slop a chip of the number rides beside the pointer, every spot that would change glows, and the one it
// is released on takes it. The spots come from their owners, asked as each drag starts.
// Browser twin: browser/js/ui/drag/value/numberDrag.js.
#include "dropSpots.hpp"

class QTableWidget;

namespace stencil::support {

  enum class SizeKind { THICKNESS, POINT_SIZE };

  struct SizeValue {
    int value = 0;   // px
    SizeKind kind = SizeKind::THICKNESS;
    int row = -1, column = -1;   // the table cell it was lifted from; -1 for a field
  };

  // `value` held to the LIMITS of `kind` (lineLimits: thickMin..thickMax, pointMin..pointMax).
  int clampSize(int value, SizeKind kind);

  // The spots `v` would change, each already bound to the value it would take; `source` is what is dragged.
  using SizeSpots = std::function<QList<DropSpot>(const SizeValue& v, const QWidget* source)>;
  void addSizeSpots(QObject* owner, SizeSpots spots);   // asked while `owner` lives

  void installSizeDrag(QWidget* source, std::function<std::optional<SizeValue>()> read);
  // A table whose cells hold numbers: `at` answers a cell's, nullopt where a press there drags nothing.
  void installSizeDragCells(QTableWidget* table, std::function<std::optional<SizeValue>(int row, int column)> at);

}  // namespace stencil::support
