#include "sizeDrag.hpp"
#include "../control/lineLimits.hpp"
#include <QPointer>
#include <QTableWidget>
#include <algorithm>
#include <memory>

namespace stencil::support {

  namespace {
    struct Provider {
      QPointer<QObject> owner;
      SizeSpots spots;
    };
    QList<Provider>& providers() {
      static QList<Provider> registry;
      return registry;
    }

    // Every spot the owners answer that can take a drop now; a zone made for one that cannot goes at once.
    std::optional<SpotLift> liftOf(QWidget* source, const std::optional<SizeValue>& v) {
      if (!v) return std::nullopt;
      providers().removeIf([](const Provider& p) { return !p.owner; });
      SpotLift out;
      for (const Provider& p : providers()) out.spots << reachableSpots(p.spots(*v, source), source);
      out.chip = valueChip(source->window(), QStringLiteral("%1 px").arg(v->value), QStringLiteral("sizeDragChip"));
      return out;
    }
  }  // namespace

  int clampSize(int value, SizeKind kind) {
    const lineLimits::Table& t = lineLimits::table();
    return kind == SizeKind::THICKNESS ? std::clamp(value, t.thickMin, t.thickMax)
                                       : std::clamp(value, t.pointMin, t.pointMax);
  }

  void addSizeSpots(QObject* owner, SizeSpots spots) {
    if (owner) providers() << Provider{owner, std::move(spots)};
  }

  void installSizeDrag(QWidget* source, std::function<std::optional<SizeValue>()> read) {
    if (!source) return;
    installIconDrag(source, spotDragHooks(source, [source, read] { return liftOf(source, read()); }));
  }

  void installSizeDragCells(QTableWidget* table, std::function<std::optional<SizeValue>(int, int)> at) {
    if (!table) return;
    QWidget* port = table->viewport();
    auto pressed = std::make_shared<std::optional<SizeValue>>();
    IconDragHooks h = spotDragHooks(port, [port, pressed] { return liftOf(port, *pressed); });
    h.grab = [table, port, pressed, at](const QPoint& global) {
      const QModelIndex idx = table->indexAt(port->mapFromGlobal(global));
      *pressed = idx.isValid() ? at(idx.row(), idx.column()) : std::nullopt;
      if (!*pressed) return QRect();
      const QRect cell = table->visualRect(idx);
      return QRect(port->mapToGlobal(cell.topLeft()), cell.size());
    };
    installIconDrag(port, std::move(h));
  }

}  // namespace stencil::support
