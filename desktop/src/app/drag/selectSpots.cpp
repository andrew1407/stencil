#include "selectSpots.hpp"
#include "MainWindow.hpp"
#include "CanvasWidget.hpp"
#include "SearchCombo.hpp"
#include "SelectedLineBar.hpp"

#include <QListView>
#include <QPointer>
#include <QScrollArea>
#include <algorithm>
#include <memory>
#include <utility>

namespace stencil::gui {

  using Hooks = ToolbarBuilder::Hooks;

  // A line with no style draws solid.
  bool restyles(const CanvasWidget* c, const std::string& style) {
    return c && !c->compareReadOnly() && std::any_of(c->getLines().begin(), c->getLines().end(),
                                                     [&style](const core::Line& l) {
                                                       return (l.style.empty() ? "solid" : l.style) != style;
                                                     });
  }
  namespace {
    core::Lines styled(core::Lines lines, const std::string& style) {
      for (core::Line& l : lines) l.style = style;
      return lines;
    }
  }  // namespace
  std::shared_ptr<CanvasScene> styledCopy(CanvasWidget& c, const std::string& style) {
    std::shared_ptr<CanvasScene> copy = c.previewCopy();
    if (copy && restyles(&c, style)) copy->setLines(styled(copy->getLines(), style));
    return copy;
  }
  void restyleAll(CanvasWidget* c, const std::string& style) {
    if (restyles(c, style)) c->commitLines(styled(c->getLines(), style), /*restyled=*/true);
  }
  bool lineEditable(const Hooks* h) {
    const CanvasWidget* c = h->canvas();
    return c && !h->tearingDown() && !c->compareReadOnly() && h->viewerRefusal(false).isEmpty();
  }
  QString rowValue(SearchComboBox* c, int row) {
    return c ? c->popupList()->model()->index(row, 0).data(Qt::UserRole).toString() : QString();
  }

  support::DropSpot selectorSpot(QComboBox* c, const QString& v, CanvasPreview preview, std::function<void()> apply) {
    const QPointer<QComboBox> p = c;
    if (c && c->currentData().toString() == v)   // kept: lit, no preview; its own list, open under a row, just closes
      return support::DropSpot{c, {}, {}, [p] { if (p) p->hidePopup(); }};
    auto was = std::make_shared<int>(-1);
    support::DropSpot d;
    d.glow = c;
    d.show = [p, v, was, preview] {
      if (!p) return;
      *was = p->currentIndex();
      const QSignalBlocker quiet(p.data());
      p->setCurrentIndex(p->findData(v));
      if (preview.show) preview.show();
    };
    d.hide = [p, was, preview] {
      if (preview.hide) preview.hide();
      if (!p || *was < 0) return;
      const QSignalBlocker quiet(p.data());
      p->setCurrentIndex(std::exchange(*was, -1));
    };
    d.apply = [p, v, apply = std::move(apply)] {   // held since: no change, no step
      if (p && p->currentData().toString() == v) p->hidePopup();
      else if (p && apply) apply();
    };
    return d;
  }
  std::function<void()> setTo(QComboBox* c, const QString& v) {
    return [p = QPointer<QComboBox>(c), v] { if (p && p->isEnabled()) p->setCurrentIndex(p->findData(v)); };
  }

  QList<support::DropSpot> styleSpots(ToolbarBuilder& tb, const Hooks* h, const QString& v, const QWidget* source,
                                      const QComboBox* own, const std::function<void()>& pick) {
    QList<support::DropSpot> out;
    QComboBox* tool = h->tools->lineStyle;
    if (tool && tool != source && tool->isEnabled())
      out << selectorSpot(tool, v, {}, tool == own ? pick : setTo(tool, v));
    SelectedLineBar* bar = h->selectedLineBar();
    QComboBox* sel = bar ? bar->styleField() : nullptr;
    if (!sel || sel == source || !sel->isEnabled() || !lineEditable(h) || !h->canvas()->selectedLine())
      return out;
    const std::string style = v.toStdString();
    const CanvasPreview line = tb.editPreview([style](CanvasWidget& c) {
      std::shared_ptr<CanvasScene> copy = c.previewCopy();
      const int at = c.getSelectedLineIdx();
      core::Lines lines = copy ? copy->getLines() : core::Lines{};
      if (!copy || at < 0 || at >= static_cast<int>(lines.size())) return copy;
      lines[static_cast<std::size_t>(at)].style = style;
      copy->setLines(lines);
      return copy;
    });
    out << selectorSpot(sel, v, line, sel == own ? pick : setTo(sel, v));
    return out;
  }

  QList<support::DropSpot> styleCanvasSpot(ToolbarBuilder& tb, const Hooks* h, const QString& v) {
    const std::string style = v.toStdString();
    if (!lineEditable(h) || h->canvas()->getLines().empty()) return {};
    const CanvasPreview all = tb.editPreview([style](CanvasWidget& c) { return styledCopy(c, style); });
    support::DropSpot d;
    d.glow = h->scroll();
    d.show = all.show;
    d.hide = all.hide;
    d.apply = [h, style] {
      if (lineEditable(h)) restyleAll(h->canvas(), style);
    };
    return {d};
  }

}  // namespace stencil::gui
