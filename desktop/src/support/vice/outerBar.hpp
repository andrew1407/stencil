#pragma once
// The points and lines tables' scrollbar under vice: out past the table's rim in the card's padding, from below its
// head to its foot, on no track (browser css/vice/ground.css: the table's scroller wraps it, the 8px bar beside it).

class QTableView;

namespace stencil::support {
  // While `on` the view's own bar is off and an outer one, tied to it, stands beside the view; off, it is put back.
  void viceOuterBar(QTableView* view, bool on);
}
