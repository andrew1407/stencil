#pragma once
// The drop spots a selector's value lights (app/drag/ToolbarBuilderSelects.cpp drags it): the selectors of its
// kind, each showing the value while hovered, and the canvas restyling every line.
// Browser twin: browser/js/ui/drag/value/selectTargets.js.
#include "ToolbarBuilder.hpp"
#include "toolbarDrags.hpp"
#include "dropSpots.hpp"

#include <QString>
#include <functional>
#include <memory>
#include <string>

class QComboBox;

namespace stencil::gui {

  class CanvasWidget;
  class CanvasScene;
  class SearchComboBox;

  // Whether some line is not yet in `style` and lines take edits; the copy with every line in it; every line put
  // in it as one undo step, when some line is not.
  bool restyles(const CanvasWidget* c, const std::string& style);
  std::shared_ptr<CanvasScene> styledCopy(CanvasWidget& c, const std::string& style);
  void restyleAll(CanvasWidget* c, const std::string& style);
  bool lineEditable(const ToolbarBuilder::Hooks* h);   // a line edit lands: no viewer lock, no comparison
  QString rowValue(SearchComboBox* c, int row);         // the data of row `row` of its open list

  // `c` showing `v` while hovered, its own value back on leaving; `apply` its drop, unless it holds `v` already.
  support::DropSpot selectorSpot(QComboBox* c, const QString& v, CanvasPreview preview, std::function<void()> apply);
  std::function<void()> setTo(QComboBox* c, const QString& v);   // `c` set to `v` through its change signal

  // The selectors a line style `v` would change, bar the lifted `source`; the row's `own` takes its `pick`.
  QList<support::DropSpot> styleSpots(ToolbarBuilder& tb, const ToolbarBuilder::Hooks* h, const QString& v,
                                      const QWidget* source, const QComboBox* own, const std::function<void()>& pick);
  // The canvas for a line style that is no toolbar row: lit while there are lines to edit, every line previewed
  // in it, the drop one undo step (none where every line wears it); the toolbar's own style stays.
  QList<support::DropSpot> styleCanvasSpot(ToolbarBuilder& tb, const ToolbarBuilder::Hooks* h, const QString& v);

}  // namespace stencil::gui
