#include "MainWindow.hpp"
#include "ToolbarBuilder.hpp"
#include "toolbarDrags.hpp"
#include "CanvasWidget.hpp"
#include "colorDrag.hpp"
#include "cssColor.hpp"
#include "selectSpots.hpp"

#include <QAnyStringView>
#include <QApplication>
#include <QScrollArea>
#include <algorithm>
#include <memory>

// What recolours every line from the toolbar: the line and point colour chips dropped on the canvas, each
// previewed over the canvas and applied as one undo step (a style's are ToolbarBuilderSelects.cpp).
// Browser twin: browser/js/core/line/toolbarColor.js.

namespace stencil::gui {

  namespace {
    using Hooks = ToolbarBuilder::Hooks;

    bool sameColor(const std::string& a, const std::string& b) {
      return QAnyStringView::compare(QUtf8StringView(a), QUtf8StringView(b), Qt::CaseInsensitive) == 0;
    }

    // The toolbar's line colour, or its point colour ('' = points follow their line), as every line would wear it.
    struct Wear {
      bool points = false;
      std::string color, pointColor;
      bool none = false;   // no colour to wear: a drag from a swatch showing none
      bool differs(const core::Lines& lines) const {
        return !none && std::any_of(lines.begin(), lines.end(), [this](const core::Line& l) {
          return points ? !sameColor(core::pointColorOr(l), pointColor.empty() ? l.color : pointColor)
                        : !sameColor(l.color, color);
        });
      }
      core::Lines on(core::Lines lines) const {
        for (core::Line& l : lines) {
          if (points) l.pointColor = pointColor;
          else wearLineColor(l, color);
        }
        return lines;
      }
    };

    // The canvas as a drop making every line wear `wear`: lit while there are lines that take edits and a colour
    // to wear; one undo step, the selection kept, none where every line wears it already.
    support::ColorArea wearArea(ToolbarBuilder& tb, const Hooks* h, std::function<Wear()> wear) {
      const auto lit = [h, wear] { return lineEditable(h) && !h->canvas()->getLines().empty() && !wear().none; };
      const auto open = [h, wear, lit] { return lit() && wear().differs(h->canvas()->getLines()); };
      support::ColorArea a;
      a.area = [h]() -> QWidget* { return h->scroll(); };
      a.wanted = [lit] { return !QApplication::activeModalWidget() && lit(); };
      const CanvasPreview p = tb.editPreview([wear](CanvasWidget& c) {
        std::shared_ptr<CanvasScene> copy = c.previewCopy();
        if (copy) copy->setLines(wear().on(copy->getLines()));
        return copy;
      });
      a.show = p.show;
      a.hide = p.hide;
      a.apply = [h, wear, open] {
        if (open()) h->canvas()->commitLines(wear().on(h->canvas()->getLines()), /*restyled=*/true);
      };
      return a;
    }
  }  // namespace

  void wearLineColor(core::Line& l, const std::string& color) {
    if (l.pointColor.empty()) l.pointColor = l.color;
    l.color = color;
  }

  support::ColorArea ToolbarBuilder::colorDropArea(bool points) {
    return wearArea(*this, &hooks, [this, points] {
      return Wear{points, hooks.settings->defaultColor.toStdString(), hooks.settings->defaultPointColor.toStdString()};
    });
  }

  support::ColorArea ToolbarBuilder::linesColorArea(bool points, std::function<QColor()> color) {
    return wearArea(*this, &hooks, [color, points] {
      const QColor c = color();
      const std::string css = cssName(c).toStdString();
      return Wear{points, css, css, !c.isValid() || c.alpha() == 0};
    });
  }

}  // namespace stencil::gui
