#pragma once
// Dragging a row out of an open list onto a target (a toolbar selector's item onto the image), over
// support/drag/iconDrag: the list stays open, over the target the row previews, released there it is
// picked, and anywhere else, on Escape or with the list gone it is put back. Other spots (a selector of
// its kind) glow beside the target, each previewing and taking the row as dropSpots' do.
// Browser twin: browser/js/ui/drag/listItemDrag.js.
#include "dropSpots.hpp"
#include <functional>

class QAbstractItemView;

namespace stencil::support {

  struct ListItemDragHooks {
    std::function<QWidget*()> target;    // the drop area, glowing while the drag lasts; null: none this drag
    std::function<void()> start;         // the row is taken: a pending hover preview stands down
    std::function<void(int row)> enter;  // the pointer came onto the target
    std::function<void()> leave;         // it went off again, or the drag ended there without a pick
    std::function<void(int row)> drop;   // released on the target
    std::function<QList<DropSpot>(int row)> spots;   // asked as the row lifts; a null target lights none
  };

  // `ghostHost`'s window carries the ghost, as the list's own (a popup) ends at its edge.
  void installListItemDrag(QAbstractItemView* list, QWidget* ghostHost, ListItemDragHooks hooks);

}  // namespace stencil::support
