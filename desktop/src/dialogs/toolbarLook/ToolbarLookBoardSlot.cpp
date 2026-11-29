#include "ToolbarLookBoard.hpp"
#include "../../support/control/FlowLayout.hpp"

#include <QFrame>
#include <QStyle>
#include <algorithm>

// The gap a drag opens on the board: where in a row of items (or of sections) a drop at the pointer lands,
// and the dashed placeholder standing there while the others move aside. Browser twin: ui/toolbarLook/boardSlot.js.
namespace stencil::gui {

  namespace {
    QWidget* upTo(QWidget* w, const char* name) {
      for (; w; w = w->parentWidget())
        if (w->objectName() == QLatin1String(name)) return w;
      return nullptr;
    }
    FlowLayout* flowOf(QWidget* row) { return row ? dynamic_cast<FlowLayout*>(row->layout()) : nullptr; }
    // The row's items (or sections) in flow order, the one carried `id` aside; the gap is never one.
    QList<QWidget*> realIn(QWidget* row, bool isSections, const QString& id) {
      QList<QWidget*> out;
      FlowLayout* lay = flowOf(row);
      const char* name = isSections ? "tlSection" : "tlItem";
      const char* key = isSections ? "tlSectionId" : "tlItemId";
      for (int i = 0; lay && i < lay->count(); ++i)
        if (QWidget* w = lay->itemAt(i)->widget(); w && w->objectName() == QLatin1String(name) && w->property(key).toString() != id)
          out << w;
      return out;
    }
    void repolish(QWidget* w) { w->style()->unpolish(w); w->style()->polish(w); }
  }  // namespace

  std::optional<ToolbarLookBoard::Spot> ToolbarLookBoard::spotAt(const QPoint& pos, const QString& kind, const QString& id) const {
    QWidget* hit = childAt(pos);
    if (!hit || (gap && (hit == gap || gap->isAncestorOf(hit)))) return std::nullopt;
    const bool isSections = kind == QLatin1String("section");
    if (!isSections && upTo(hit, "tlNew")) return Spot{nullptr, 0, true};
    // Before the first on a lower row, or on the pointer's row the first whose middle is right of it.
    const auto byRows = [&](const QList<QWidget*>& reals) {
      const auto at = std::find_if(reals.begin(), reals.end(), [&](QWidget* w) {
        const QRect r(w->mapTo(this, QPoint()), w->size());
        return pos.y() < r.top() || (pos.y() <= r.bottom() && pos.x() < r.center().x());
      });
      return static_cast<int>(at - reals.begin());
    };
    auto* self = const_cast<ToolbarLookBoard*>(this);
    if (isSections) return Spot{self, byRows(realIn(self, true, id))};
    QWidget* sec = upTo(hit, "tlSection");
    QWidget* row = sec ? sec->findChild<QWidget*>("tlItems") : nullptr;
    if (!row) return std::nullopt;
    const QList<QWidget*> reals = realIn(row, false, id);
    QWidget* over = upTo(hit, "tlItem");
    if (!over || !reals.contains(over)) return Spot{row, byRows(reals)};
    const bool isRightHalf = pos.x() > over->mapTo(this, QPoint(over->width() / 2, 0)).x();
    return Spot{row, static_cast<int>(reals.indexOf(over)) + (isRightHalf ? 1 : 0)};
  }

  support::ToolbarLayout ToolbarLookBoard::layoutFor(const Spot& spot, const QString& kind, const QString& id) const {
    if (spot.isPlus) return kind == QLatin1String("item") ? support::newToolbarSection(layout, id) : layout;
    const auto& secs = layout.sections;
    if (kind == QLatin1String("section")) {
      const int from = static_cast<int>(std::find_if(secs.begin(), secs.end(), [&](const auto& s) { return s.id == id; }) - secs.begin());
      return support::moveToolbarSection(layout, id, spot.index + (from < spot.index ? 1 : 0));
    }
    const QString secId = spot.row && spot.row->parentWidget() ? spot.row->parentWidget()->property("tlSectionId").toString() : QString();
    const auto sec = std::find_if(secs.begin(), secs.end(), [&](const auto& s) { return s.id == secId; });
    if (sec == secs.end()) return layout;
    const auto it = std::find_if(sec->items.begin(), sec->items.end(), [&](const auto& i) { return i.id == id; });
    const int from = it == sec->items.end() ? -1 : static_cast<int>(it - sec->items.begin());
    return support::moveToolbarItem(layout, id, secId, spot.index + (from >= 0 && from < spot.index ? 1 : 0));
  }

  void ToolbarLookBoard::openGap(QWidget* source, const QString& kind) {
    FlowLayout* lay = flowOf(source->parentWidget());
    if (!lay) return;
    markDragging(true);
    gap = new QFrame(source->parentWidget());
    gap->setObjectName(kind == QLatin1String("item") ? "tlPlaceholder" : "tlSectionPlaceholder");
    gap->setFixedSize(source->size());
    slide([&] {
      lay->insertWidget(lay->indexOf(source), gap);
      gap->show();
      source->hide();
      carried = source;
      markTarget();
    });
    if (plusTile && kind != QLatin1String("item")) {   // a section cannot start a new one: the tile steps back
      plusTile->setProperty("idle", true);
      repolish(plusTile);
    }
  }

  std::optional<ToolbarLookBoard::Spot> ToolbarLookBoard::gapSpot() const {
    if (!gap) return std::nullopt;
    if (plusTile && plusTile->property("hot").toBool()) return Spot{nullptr, 0, true};
    const bool isSections = gap->objectName() == QLatin1String("tlSectionPlaceholder");
    FlowLayout* lay = flowOf(gap->parentWidget());
    int index = 0;
    for (int i = 0; lay && i < lay->indexOf(gap); ++i)
      if (QWidget* w = lay->itemAt(i)->widget(); w && w != carried && w->objectName() == QLatin1String(isSections ? "tlSection" : "tlItem")) ++index;
    return Spot{gap->parentWidget(), index};
  }

  void ToolbarLookBoard::moveGap(const Spot& spot) {
    const bool isPlusTurning = plusTile && plusTile->property("hot").toBool() != spot.isPlus;
    const std::optional<Spot> at = gapSpot();
    const bool isGapMoving = gap && !spot.isPlus && flowOf(spot.row) && !(at && at->row == spot.row && at->index == spot.index);
    if (!isPlusTurning && !isGapMoving) return;
    slide([&] {
      if (isPlusTurning) {
        // Only an item over it lights the tile, grown to take it; the gap steps out of the row it last passed.
        plusTile->setProperty("hot", spot.isPlus);
        repolish(plusTile);
        if (gap) gap->setVisible(!spot.isPlus);
      }
      if (isGapMoving) placeGap(spot);
      markTarget();
    });
  }

  void ToolbarLookBoard::placeGap(const Spot& spot) {
    FlowLayout* to = flowOf(spot.row);
    if (FlowLayout* from = flowOf(gap->parentWidget())) delete from->takeAt(from->indexOf(gap));
    const bool isSections = spot.row == this;
    int li = 0;
    for (int seen = 0; li < to->count(); ++li) {
      QWidget* w = to->itemAt(li)->widget();
      if (w == plusTile) break;
      if (w && w != carried && w->objectName() == QLatin1String(isSections ? "tlSection" : "tlItem") && seen++ == spot.index) break;
    }
    to->insertWidget(li, gap);
    gap->show();
  }

  // While a drag runs no section lights under the pointer, nor its caption: only the gap's (browser .tl-dragging-*).
  void ToolbarLookBoard::markDragging(bool isOn) {
    for (QWidget* sec : findChildren<QWidget*>("tlSection")) {
      sec->setProperty("dragging", isOn);
      repolish(sec);
      if (QWidget* title = sec->findChild<QWidget*>("tlSectionTitle"); title && title->property("lit").toBool()) {
        title->setProperty("lit", !isOn && sec->underMouse());
        repolish(title);
      }
    }
  }

  // The section the item's gap stands in wears the accent ring (browser .tl-section:has(.tl-placeholder)).
  void ToolbarLookBoard::markTarget() {
    QWidget* in = gap && gap->isVisibleTo(this) && gap->objectName() == QLatin1String("tlPlaceholder") ? upTo(gap, "tlSection") : nullptr;
    for (QWidget* sec : findChildren<QWidget*>("tlSection"))
      if (sec->property("target").toBool() != (sec == in)) {
        sec->setProperty("target", sec == in);
        repolish(sec);
      }
  }

  void ToolbarLookBoard::closeGap() {
    if (plusTile) {
      plusTile->setProperty("hot", false);
      plusTile->setProperty("idle", false);
      repolish(plusTile);
    }
    if (gap) {
      if (FlowLayout* lay = flowOf(gap->parentWidget())) delete lay->takeAt(lay->indexOf(gap));
      gap->deleteLater();
    }
    if (carried) carried->show();
    gap = nullptr;
    carried = nullptr;
    markTarget();
    markDragging(false);
  }

}  // namespace stencil::gui
