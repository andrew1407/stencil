#include "listItemDrag.hpp"
#include "dragOverlays.hpp"
#include "iconDrag.hpp"

#include <QAbstractItemView>
#include <QApplication>
#include <QPainter>
#include <QPointer>
#include <memory>
#include <utility>

namespace stencil::support {

  namespace {
    // The row as the open list shows it: the menu's ground and the row's own state under its words, over the
    // menu's colour made opaque, so a see-through menu still hides what the ghost rides over.
    QPixmap rowFace(QAbstractItemView* list, const QRect& cell) {
      QWidget* menu = list->window();
      const QPixmap shown = menu->grab(QRect(list->viewport()->mapTo(menu, cell.topLeft()), cell.size()));
      QPixmap face(shown.size());
      face.setDevicePixelRatio(shown.devicePixelRatio());
      QColor ground = list->parentWidget()->palette().color(QPalette::Window);
      ground.setAlpha(255);
      face.fill(ground);
      QPainter(&face).drawPixmap(0, 0, shown);
      return face;
    }

    bool inside(const QWidget* area, const QWidget* under) {
      return area && under && (under == area || area->isAncestorOf(under));
    }

    // One drag's state; a list destroyed mid-drag takes its ghost and glow down and puts the value back.
    struct ItemDrag {
      ListItemDragHooks hooks;
      QPointer<QAbstractItemView> list;
      QPointer<QWidget> host, lit;
      QPointer<DragGhost> ghost;
      int row = -1;
      QRect held;   // GLOBAL: the row the press took
      bool over = false;
      SpotHover spots;

      ~ItemDrag() { finish(); }
      void finish() {
        delete ghost.data();
        if (lit) markDropTarget(lit, false);
        lit.clear();
        if (over && hooks.leave) hooks.leave();
        over = false;
        spots.clear();
      }
    };
  }  // namespace

  void installListItemDrag(QAbstractItemView* list, QWidget* ghostHost, ListItemDragHooks hooks) {
    if (!list || !ghostHost) return;
    QWidget* port = list->viewport();
    auto s = std::make_shared<ItemDrag>();
    s->hooks = std::move(hooks);
    s->list = list;
    s->host = ghostHost;
    IconDragHooks h;
    h.ghost = false;   // drawn in the host's window: a popup's own ends at its edge
    h.grab = [s, port](const QPoint& global) {
      const QModelIndex idx = s->list ? s->list->indexAt(port->mapFromGlobal(global)) : QModelIndex();
      if (!idx.isValid() || !(idx.flags() & Qt::ItemIsEnabled)) return QRect();
      s->row = idx.row();
      const QRect cell = s->list->visualRect(idx);
      return s->held = QRect(port->mapToGlobal(cell.topLeft()), cell.size());
    };
    h.start = [s, port](const QPoint& from, const QPoint& global) {
      if (!s->host || !s->list || s->row < 0) return false;
      s->lit = s->hooks.target ? s->hooks.target() : nullptr;
      if (s->lit) markDropTarget(s->lit, true);
      if (s->hooks.spots) s->spots.lit = reachableSpots(s->hooks.spots(s->row), port);
      for (const DropSpot& d : s->spots.lit) markDropTarget(d.glow, true);
      const QRect cell(port->mapFromGlobal(s->held.topLeft()), s->held.size());
      s->ghost = new DragGhost(s->host, from - s->held.topLeft(), rowFace(s->list, cell), /*row=*/true);
      s->ghost->follow(global);
      if (s->hooks.start) s->hooks.start();
      return true;
    };
    h.move = [s](const IconDragPoint& p) {
      if (s->ghost) s->ghost->follow(p.global);
      const int spot = s->spots.at(p.global);
      const bool on = spot < 0 && inside(s->lit, p.target);
      if (s->lit) markDropTarget(s->lit, true, on);
      if (!on && s->over && s->hooks.leave) s->hooks.leave();   // the canvas's preview goes before a spot's shows
      s->spots.hover(spot);
      if (on && !s->over && s->hooks.enter) s->hooks.enter(s->row);
      s->over = on;
    };
    // A turn after the release: the widget it named may be gone, so the target is read again.
    h.drop = [s](const IconDragPoint& p) {
      const int spot = s->spots.at(p.global);
      const std::function<void()> apply = spot >= 0 ? s->spots.lit[spot].apply : nullptr;
      const bool on = spot < 0 && inside(s->lit, QApplication::widgetAt(p.global));
      if (on) s->over = false;   // the pick commits what the preview showed
      s->finish();
      if (apply) apply();
      if (on && s->hooks.drop) s->hooks.drop(s->row);
    };
    h.cancel = [s] { s->finish(); };
    installIconDrag(port, std::move(h));
  }

}  // namespace stencil::support
