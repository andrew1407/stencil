#include "MainWindow.hpp"
#include "ToolbarBuilder.hpp"
#include "toolbarDrags.hpp"
#include "CanvasWidget.hpp"
#include "SearchCombo.hpp"
#include "SelectedLineBar.hpp"
#include "listItemDrag.hpp"
#include "selectSpots.hpp"

#include <QListView>
#include <QPointer>
#include <QScrollArea>
#include <memory>

// A selector's value dragged: a row out of its open list (its ghost riding) or the closed selector itself (a
// chip of its label), onto the canvas or a selector of its kind. A line style lands on the toolbar's Line style
// (the style a new line takes, no undo step), the bar's Style (that line, one step) or the canvas (every line,
// one step); a filter or compare row on its own selector. Browser twins: ui/drag/value/selectTargets.js, selectDrag.js.

namespace stencil::gui {

  namespace {
    using Hooks = ToolbarBuilder::Hooks;

    // A row of a filter or compare list onto the canvas previews and picks as the list's own hover and click
    // do; onto its own selector, when the row differs, the same.
    void wireItemDrag(const Hooks* h, QComboBox* box) {
      auto* combo = static_cast<SearchComboBox*>(box);
      const QPointer<SearchComboBox> c = combo;
      support::ListItemDragHooks d;
      d.target = [h]() -> QWidget* { return h->scroll(); };
      d.start = [c] { if (c) c->previewRow(-1); };
      d.enter = [c](int row) { if (c) c->previewRow(row); };
      d.leave = [c] { if (c) c->previewRow(-1); };
      d.drop = [c](int row) {   // the setting already the row's: the list closes, nothing picked or stepped
        if (c && c->currentData().toString() == rowValue(c, row)) c->hidePopup();
        else if (c) c->pickRow(row);
      };
      d.spots = [c](int row) -> QList<support::DropSpot> {
        const QString v = rowValue(c, row);
        if (!c || !c->isEnabled()) return {};
        CanvasPreview p;
        p.show = [c, row] { if (c) c->previewRow(row); };
        p.hide = [c] { if (c) c->previewRow(-1); };
        return {selectorSpot(c, v, p, [c, row] { if (c) c->pickRow(row); })};
      };
      support::installListItemDrag(combo->popupList(), combo, std::move(d));
    }

    // The closed selector lifts its current value as a chip of its label; an open list lifts nothing.
    void liftSelector(ToolbarBuilder& tb, const Hooks* h, QComboBox* box, bool style) {
      auto* combo = static_cast<SearchComboBox*>(box);
      combo->setLiftable(true);
      const QPointer<SearchComboBox> c = combo;
      support::installIconDrag(combo, support::spotDragHooks(combo, [&tb, h, c, style]()
                                                                        -> std::optional<support::SpotLift> {
        const QWidget* list = c ? c->popupWindow() : nullptr;
        if (!c || !c->isEnabled() || c->currentIndex() < 0 || (list && list->isVisible())) return std::nullopt;
        const QString v = c->currentData().toString();
        QList<support::DropSpot> spots;
        if (style) spots = styleSpots(tb, h, v, c, nullptr, {}) + styleCanvasSpot(tb, h, v);
        else if (h->canvas() && h->canvas()->hasImage())   // the picture wears it already: a drop takes nothing
          spots << support::DropSpot{h->scroll(), {}, {}, setTo(c, v)};
        support::SpotLift out;
        out.spots = support::reachableSpots(spots, c);
        out.chip = support::valueChip(c->window(), c->currentText(), QStringLiteral("selectDragChip"));
        return out;
      }));
    }

    // A Line style row onto the canvas: the toolbar and every line show it, leaving puts both back, and a drop
    // picks it as a click does and then restyles every line, one undo step; onto a style selector, as selectorSpot.
    void wireToolbarStyleRows(ToolbarBuilder& tb, const Hooks* h) {
      auto* combo = static_cast<SearchComboBox*>(h->tools->lineStyle);
      const QPointer<SearchComboBox> c = combo;
      struct Shown {
        std::string style;
        int was = -1;   // the face's index before it showed the row, -1 = not showing
      };
      auto s = std::make_shared<Shown>();
      const CanvasPreview lines = tb.editPreview([s](CanvasWidget& w) { return styledCopy(w, s->style); });
      // Also run as the window goes: a combo being torn down is left alone.
      const auto face = [h, c](int idx) {
        if (!c || idx < 0 || h->tearingDown()) return;
        const QSignalBlocker quiet(c.data());
        c->setCurrentIndex(idx);
      };
      const auto off = [s, lines, face] {
        if (s->was < 0) return;
        lines.hide();
        face(s->was);
        s->was = -1;
      };
      support::ListItemDragHooks d;
      d.target = [h]() -> QWidget* { return h->scroll(); };
      d.enter = [c, s, lines, face](int row) {
        if (!c) return;
        s->style = rowValue(c, row).toStdString();
        s->was = c->currentIndex();
        face(c->findData(QString::fromStdString(s->style)));
        lines.show();
      };
      d.leave = off;
      d.drop = [h, c, off](int row) {
        off();
        if (!c) return;
        const std::string style = rowValue(c, row).toStdString();
        if (c->currentData().toString().toStdString() == style) c->hidePopup();
        else c->pickRow(row);
        if (!h->tearingDown()) restyleAll(h->canvas(), style);
      };
      d.spots = [&tb, h, c](int row) {
        return c ? styleSpots(tb, h, rowValue(c, row), nullptr, c, [c, row] { if (c) c->pickRow(row); })
                 : QList<support::DropSpot>{};
      };
      support::installListItemDrag(combo->popupList(), combo, std::move(d));
    }

    // The bar's Style rows: onto the canvas only while some line would change, the toolbar's style untouched.
    void wireBarStyleRows(ToolbarBuilder& tb, const Hooks* h, SearchComboBox* combo) {
      const QPointer<SearchComboBox> c = combo;
      support::ListItemDragHooks d;
      d.start = [c] { if (c) c->previewRow(-1); };
      d.spots = [&tb, h, c](int row) {
        if (!c) return QList<support::DropSpot>{};
        const QString v = rowValue(c, row);
        return styleSpots(tb, h, v, nullptr, c, [c, row] { if (c) c->pickRow(row); }) + styleCanvasSpot(tb, h, v);
      };
      support::installListItemDrag(combo->popupList(), combo, std::move(d));
    }
  }  // namespace

  void ToolbarBuilder::wireSelectRowDrags() {
    for (QComboBox* box : {hooks.tools->imageFilter, hooks.tools->compareCombo}) wireItemDrag(&hooks, box);
    wireToolbarStyleRows(*this, &hooks);
  }

  void ToolbarBuilder::wireSelectDrags() {
    SelectedLineBar* bar = hooks.selectedLineBar();
    auto* barStyle = bar ? static_cast<SearchComboBox*>(bar->styleField()) : nullptr;
    if (barStyle) wireBarStyleRows(*this, &hooks, barStyle);
    for (QComboBox* box : {hooks.tools->lineStyle, static_cast<QComboBox*>(barStyle)})
      if (box) liftSelector(*this, &hooks, box, true);
    for (QComboBox* box : {hooks.tools->imageFilter, hooks.tools->compareCombo})
      if (box) liftSelector(*this, &hooks, box, false);
  }

}  // namespace stencil::gui
