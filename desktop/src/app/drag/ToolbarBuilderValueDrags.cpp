#include "MainWindow.hpp"
#include "ToolbarBuilder.hpp"
#include "toolbarDrags.hpp"
#include "CanvasWidget.hpp"
#include "SelectionPanel.hpp"
#include "SelectedLineBar.hpp"
#include "selectSpots.hpp"
#include "sizeDrag.hpp"

#include <QLineEdit>
#include <QPointer>
#include <QScrollArea>
#include <QSpinBox>
#include <QTableWidget>
#include <cmath>

// A line thickness or a point size dragged from the toolbar's fields, a Lines-table row's number cells or the
// selected-line bar's fields onto any other of them, a table title or the canvas: each spot shows the number,
// the canvas the result, and a drop applies it, one undo step (a toolbar field sets the default, as typing does).
// Browser twin: browser/js/ui/drag/value/numberTargets.js.

namespace stencil::gui {

  namespace {
    using Hooks = ToolbarBuilder::Hooks;
    using support::DropSpot;
    using support::SizeKind;
    using support::SizeValue;

    SizeKind kindOf(bool point) { return point ? SizeKind::POINT_SIZE : SizeKind::THICKNESS; }
    double& sizeOf(core::Line& l, SizeKind k) { return k == SizeKind::THICKNESS ? l.thickness : l.pointSize; }
    double sizeOf(const core::Line& l, SizeKind k) { return k == SizeKind::THICKNESS ? l.thickness : l.pointSize; }

    // Line `only` (every line at -1) set to `px` of `kind`; whether any of them was not at it yet.
    bool resized(core::Lines& lines, SizeKind kind, int px, int only = -1) {
      bool moved = false;
      for (int i = 0; i < static_cast<int>(lines.size()); ++i)
        if ((only < 0 || i == only) && sizeOf(lines[i], kind) != px) {
          sizeOf(lines[i], kind) = px;
          moved = true;
        }
      return moved;
    }

    QLineEdit* fieldOf(QSpinBox* spin) { return spin ? spin->findChild<QLineEdit*>() : nullptr; }

    CanvasPreview sizedPreview(ToolbarBuilder& tb, SizeKind kind, int px, int only = -1) {
      return tb.editPreview([kind, px, only](CanvasWidget& c) {
        std::shared_ptr<CanvasScene> copy = c.previewCopy();
        core::Lines lines = copy ? copy->getLines() : core::Lines{};
        if (copy && resized(lines, kind, px, only)) copy->setLines(lines);
        return copy;
      });
    }

    // Every line at `px` of `kind`, over the canvas or a title: lit while there are lines; a drop where every
    // line is at it already changes nothing.
    void addAllLines(QList<DropSpot>& out, ToolbarBuilder& tb, const Hooks* h, QWidget* glow, SizeKind kind, int px) {
      if (!glow || h->canvas()->getLines().empty()) return;
      const CanvasPreview p = sizedPreview(tb, kind, px);
      out << DropSpot{glow, p.show, p.hide, [h, kind, px] {
                        core::Lines now = h->canvas()->getLines();
                        if (lineEditable(h) && resized(now, kind, px)) h->canvas()->commitLines(now, /*restyled=*/true);
                      }};
    }

    // Each row on screen, both number cells: that line's thickness or point size, whichever kind was dragged.
    void addRows(QList<DropSpot>& out, ToolbarBuilder& tb, const Hooks* h, const SizeValue& v) {
      SelectionPanel* panel = h->selPanel();
      QTableWidget* table = panel ? panel->linesTable() : nullptr;
      const core::Lines& lines = h->canvas()->getLines();
      if (!table || !table->isVisible()) return;
      const QRect seen = table->viewport()->rect();
      for (int row = 0; row < static_cast<int>(lines.size()) && row < table->rowCount(); ++row)
        for (bool point : {false, true}) {
          const QRect cell = table->visualRect(table->model()->index(row, SelectionPanel::lineSizeColumn(point)));
          const SizeKind kind = kindOf(point);
          const int px = support::clampSize(v.value, kind);
          const bool source = v.row == row && v.column == SelectionPanel::lineSizeColumn(point);
          if (!cell.intersects(seen) || source) continue;
          if (sizeOf(lines[static_cast<std::size_t>(row)], kind) == px) {   // kept: at it already
            out << DropSpot{support::dropZone(table->viewport(), cell), {}, {}, {}, /*transient=*/true};
            continue;
          }
          const CanvasPreview p = sizedPreview(tb, kind, px, row);
          const QPointer<SelectionPanel> shown = panel;
          out << DropSpot{support::dropZone(table->viewport(), cell),
                          [shown, row, point, px, p] { if (shown) shown->previewLineSize(row, point, px); p.show(); },
                          [shown, row, point, p] { p.hide(); if (shown) shown->previewLineSize(row, point, -1); },
                          [h, row, kind, px] {
                            core::Lines now = h->canvas()->getLines();
                            if (!lineEditable(h) || !resized(now, kind, px, row)) return;   // already at it: no step
                            if (kind == SizeKind::THICKNESS) h->canvas()->setSelectedLineThickness(px, row);
                            else h->canvas()->setSelectedLinePointSize(px, row);
                          },
                          /*transient=*/true};
        }
    }

    // A number field other than the source shows the number it would take; `line` previews the selected
    // line beside it (the bar's), else it is a default for new lines (the toolbar's).
    void addField(QList<DropSpot>& out, ToolbarBuilder& tb, QSpinBox* spin, SizeKind kind, const SizeValue& v,
                  const QWidget* source, int line = -1) {
      const int px = support::clampSize(v.value, kind);
      if (!spin || !spin->isEnabled() || fieldOf(spin) == source) return;
      if (spin->value() == px) {   // kept: lit, no preview, its drop takes nothing
        out << DropSpot{spin, {}, {}, {}};
        return;
      }
      const int was = spin->value();
      const QPointer<QSpinBox> s = spin;
      const CanvasPreview p = line >= 0 ? sizedPreview(tb, kind, px, line) : CanvasPreview{};
      const auto shows = [s](int value) {
        if (!s) return;
        const QSignalBlocker quiet(s.data());
        s->setValue(value);
      };
      out << DropSpot{spin, [shows, px, p] { shows(px); if (p.show) p.show(); },
                      [shows, was, p] { if (p.hide) p.hide(); shows(was); },
                      [s, px] { if (s) s->setValue(px); }};
    }
  }  // namespace

  void ToolbarBuilder::wireValueDrags() {
    const auto field = [](QSpinBox* spin, SizeKind kind) {
      support::installSizeDrag(fieldOf(spin), [s = QPointer<QSpinBox>(spin), kind]() -> std::optional<SizeValue> {
        return s ? std::optional<SizeValue>(SizeValue{s->value(), kind}) : std::nullopt;
      });
    };
    SelectedLineBar* bar = hooks.selectedLineBar();
    for (const auto& [spin, kind] : {std::pair{hooks.tools->lineThickness, SizeKind::THICKNESS},
                                     std::pair{hooks.tools->pointSize, SizeKind::POINT_SIZE},
                                     std::pair{bar ? bar->thicknessField() : nullptr, SizeKind::THICKNESS},
                                     std::pair{bar ? bar->pointSizeField() : nullptr, SizeKind::POINT_SIZE}})
      field(spin, kind);
    const Hooks* h = &hooks;
    support::installSizeDragCells(hooks.selPanel()->linesTable(), [h](int row, int column) -> std::optional<SizeValue> {
      const CanvasWidget* c = h->canvas();
      if (!c || row >= static_cast<int>(c->getLines().size())) return std::nullopt;   // the "No lines yet." row
      const core::Line& l = c->getLines()[static_cast<std::size_t>(row)];
      for (bool point : {false, true})
        if (column == SelectionPanel::lineSizeColumn(point)) {
          const int px = static_cast<int>(std::lround(point ? l.pointSize : l.thickness));
          return SizeValue{px, kindOf(point), row, column};
        }
      return std::nullopt;
    });
    support::addSizeSpots(&w, [this, h](const SizeValue& v, const QWidget* source) {
      QList<DropSpot> out;
      if (h->tearingDown()) return out;
      addField(out, *this, h->tools->lineThickness, SizeKind::THICKNESS, v, source);
      addField(out, *this, h->tools->pointSize, SizeKind::POINT_SIZE, v, source);
      if (!lineEditable(h)) return out;
      SelectedLineBar* bar = h->selectedLineBar();
      if (const int sel = h->canvas()->getSelectedLineIdx(); bar && sel >= 0) {
        addField(out, *this, bar->thicknessField(), SizeKind::THICKNESS, v, source, sel);
        addField(out, *this, bar->pointSizeField(), SizeKind::POINT_SIZE, v, source, sel);
      }
      addRows(out, *this, h, v);
      for (bool point : {false, true})
        addAllLines(out, *this, h, h->selPanel()->lineHeadZone(point), kindOf(point),
                    support::clampSize(v.value, kindOf(point)));
      addAllLines(out, *this, h, h->scroll(), v.kind, support::clampSize(v.value, v.kind));
      return out;
    });
  }

}  // namespace stencil::gui
