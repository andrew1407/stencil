#include "MainWindow.hpp"
#include "ToolbarBuilder.hpp"
#include "toolbarDrags.hpp"
#include "CanvasWidget.hpp"
#include "SelectionPanel.hpp"
#include "SelectedLineBar.hpp"
#include "ProjectHost.hpp"
#include "colorDrag.hpp"
#include "cssColor.hpp"

#include <QPushButton>
#include <QToolButton>

// The swatches a dragged colour previews on before it lands: the Blank page, the tint, a Lines-table row's chips
// and the selected-line bar's wells each show the colour in place and the picture it makes on the canvas, and
// leaving puts both back. Browser twin: browser/js/ui/drag/colorDragSwatches.js.

namespace stencil::gui {

  namespace {
    using Hooks = ToolbarBuilder::Hooks;
    using LineEdit = std::function<void(core::Line&, const QString& css)>;

    void wearLine(core::Line& l, const QString& css) { wearLineColor(l, css.toStdString()); }
    void wearPoints(core::Line& l, const QString& css) { l.pointColor = css.toStdString(); }
    void wearFill(core::Line& l, const QString& css) { l.fillColor = css.toStdString(); }

    // The canvas copy with line `idx` (the selected one at -1) edited by `edit` in the colour `shown` holds.
    CanvasPreview lineColorPreview(ToolbarBuilder& tb, std::shared_ptr<QColor> shown, int idx, LineEdit edit) {
      return tb.editPreview([shown, idx, edit](CanvasWidget& c) {
        std::shared_ptr<CanvasScene> copy = c.previewCopy();
        const int at = idx >= 0 ? idx : c.getSelectedLineIdx();
        core::Lines lines = copy ? copy->getLines() : core::Lines{};
        if (!copy || at < 0 || at >= static_cast<int>(lines.size())) return copy;
        edit(lines[static_cast<std::size_t>(at)], cssName(*shown));
        copy->setLines(lines);
        return copy;
      });
    }

    // A toolbar swatch hovered: it shows the colour, and `make` the picture that colour makes.
    void previewChip(ToolbarBuilder& tb, const Hooks* h, QToolButton* chip, std::function<QColor()> own,
                     std::function<void(CanvasScene&, const QColor&)> make) {
      auto shown = std::make_shared<QColor>();
      const CanvasPreview p = tb.editPreview([shown, make](CanvasWidget& c) {
        std::shared_ptr<CanvasScene> copy = c.previewCopy();
        if (copy) make(*copy, *shown);
        return copy;
      });
      support::setColorPreview(chip, [h, chip, shown, p](const QColor& c) {
        *shown = c;
        h->updateColorSwatch(chip, c);
        p.show();
      }, [h, chip, own, p] {
        p.hide();
        h->updateColorSwatch(chip, own());
      });
    }
  }  // namespace

  void ToolbarBuilder::previewRowColor(support::ColorSwatch& swatch, int row, bool points) {
    auto shown = std::make_shared<QColor>();
    const CanvasPreview p = lineColorPreview(*this, shown, row, points ? LineEdit(wearPoints) : LineEdit(wearLine));
    const Hooks* h = &hooks;
    swatch.preview = [h, shown, p, row, points](const QColor& c) {
      *shown = c;
      if (SelectionPanel* panel = h->selPanel()) panel->previewLineSwatch(row, points, c);
      p.show();
    };
    swatch.unpreview = [h, p, row, points] {
      p.hide();
      if (SelectionPanel* panel = h->selPanel()) panel->previewLineSwatch(row, points, QColor());
    };
  }

  void ToolbarBuilder::wireColorDrops() {
    const Hooks* h = &hooks;
    // A blank page in the colour: the picture a Blank pick redraws, the lines kept on it.
    previewChip(*this, h, hooks.nameBar->blankColorBtn, [h] { return QColor(h->projectHost->docSource.blankColor); },
                [](CanvasScene& s, const QColor& c) {
                  const core::Lines keep = s.getLines();
                  QImage page(s.imageWidth(), s.imageHeight(), QImage::Format_RGB32);
                  page.fill(c);
                  const core::CropRect whole{0, 0, static_cast<double>(page.width()), static_cast<double>(page.height())};
                  s.loadFromImage(page, whole, 0);
                  s.setBlankPage(true);
                  s.setLines(keep);
                });
    previewChip(*this, h, hooks.tools->filterColorBtn, [h] { return h->tools->filterColorValue; },
                [](CanvasScene& s, const QColor& c) { s.setImageFilter(s.getImageFilter(), c); });
    // The Lines table's "Line" and "Point" titles: every line's line or point colour, from either kind of swatch.
    for (bool points : {false, true}) {
      auto carried = std::make_shared<QColor>();
      const support::ColorArea all = linesColorArea(points, [carried] { return *carried; });
      support::ColorZone z;
      z.wanted = [h, carried, all, points](const QColor& c) {
        *carried = c;
        return h->selPanel() && h->selPanel()->lineHeadZone(points) && all.wanted();   // placed on its title first
      };
      z.show = [carried, all](const QColor& c) { *carried = c; all.show(); };
      z.hide = all.hide;
      z.apply = [carried, all](const QColor& c) { *carried = c; all.apply(); };
      support::installColorZone(hooks.selPanel()->lineHeadZone(points), z);
    }
    SelectedLineBar* bar = hooks.selectedLineBar();
    if (!bar) return;
    for (const auto& [well, edit] : {std::pair{bar->lineWell(), LineEdit(wearLine)},
                                     std::pair{bar->pointWell(), LineEdit(wearPoints)},
                                     std::pair{bar->fillWell(), LineEdit(wearFill)}}) {
      auto shown = std::make_shared<QColor>();
      const CanvasPreview p = lineColorPreview(*this, shown, -1, edit);
      support::setColorPreview(well, [bar, well = well, shown, p](const QColor& c) {
        *shown = c;
        bar->previewWell(well, c);
        p.show();
      }, [bar, well = well, p] {
        p.hide();
        bar->previewWell(well, QColor());
      });
    }
    // The line and point wells onto the canvas: every line takes the selected line's colour, as a row's chip gives its own.
    for (bool points : {false, true})
      support::setColorArea(points ? bar->pointWell() : bar->lineWell(), linesColorArea(points, [h, points] {
        const core::Line* l = h->canvas() ? h->canvas()->selectedLine() : nullptr;
        const std::string css = l ? (points ? core::pointColorOr(*l) : l->color) : std::string();
        return l ? cssColor(css.empty() ? h->settings->defaultColor.toStdString() : css) : QColor();
      }));
  }

}  // namespace stencil::gui
