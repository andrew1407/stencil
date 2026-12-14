#include "MainWindow.hpp"
#include "ActionsBuilder.hpp"
#include "ToolbarBuilder.hpp"
#include "toolbarDrags.hpp"
#include "CanvasWidget.hpp"
#include "Notifications.hpp"
#include "zoomCore.hpp"
#include "modalReveal.hpp"   // cursorOrigin

#include <QApplication>
#include <QCheckBox>
#include <QLabel>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolBar>
#include <QToolButton>
#include <algorithm>
#include <memory>

// The toolbar's image-changing controls dragged onto the canvas: over it each previews its edit on a copy
// of the scene, and only a drop there runs the edit itself, as its click. The selectors' rows drag out of
// their open lists the same way (ToolbarBuilderSelects.cpp).
// Browser twin: browser/js/core/app/dragPreview.js.

namespace stencil::gui {

  namespace {
    using Hooks = ToolbarBuilder::Hooks;
    using Make = std::function<std::shared_ptr<CanvasScene>(CanvasWidget&)>;

    // The copy `make` builds is painted in the scene's place, refitted when the view sat at its fit as a turn's
    // click refits it; leaving puts the zoom and the scroll back where they stood.
    CanvasPreview previewOf(const Hooks* h, Make make) {
      struct Shown {
        QPointer<CanvasWidget> canvas;
        QPointer<QScrollArea> scroll;
        QPoint at;
        double scale = 1.0;
      };
      auto s = std::make_shared<Shown>();
      CanvasPreview p;
      p.show = [h, make, s] {
        if (h->tearingDown() || !h->canvas() || !h->scroll()) return;
        s->canvas = h->canvas();
        s->scroll = h->scroll();
        s->at = {s->scroll->horizontalScrollBar()->value(), s->scroll->verticalScrollBar()->value()};
        s->scale = s->canvas->getScale();
        const bool fitted = h->parts->view.viewAnchor().fit;
        std::shared_ptr<CanvasScene> copy = make(*s->canvas);
        if (!copy || !copy->hasImage()) return;
        const QSize room = s->scroll->viewport()->size(), shown(copy->imageWidth(), copy->imageHeight());
        s->canvas->previewEdit(std::move(copy));
        // The fit EditorView::fitScale takes, for the copy's size.
        if (fitted)
          s->canvas->setScale(core::clampScale(std::min(static_cast<double>(room.width()) / shown.width(),
                                                        static_cast<double>(room.height()) / shown.height()) * 0.95));
      };
      // Also run as a window goes, so only what still stands is touched.
      p.hide = [s] {
        if (!s->canvas || !s->canvas->previewingEdit()) return;
        s->canvas->previewEdit(nullptr);
        if (s->canvas->getScale() != s->scale) s->canvas->setScale(s->scale);
        if (!s->scroll) return;
        s->scroll->horizontalScrollBar()->setValue(s->at.x());
        s->scroll->verticalScrollBar()->setValue(s->at.y());
      };
      return p;
    }

    Make edited(std::function<void(CanvasScene&)> edit) {
      return [edit](CanvasWidget& c) {
        std::shared_ptr<CanvasScene> copy = c.previewCopy();
        if (copy) edit(*copy);
        return copy;
      };
    }

    DragBegin noModal() {
      return [] { return !QApplication::activeModalWidget(); };
    }
  }  // namespace

  void ToolbarBuilder::buildPreviewDrags(const std::function<QToolButton*(QAction*)>& iconFor,
                                         const std::function<DragBegin(QToolButton*)>& begin) {
    const auto canvas = [this]() -> QWidget* { return hooks.scroll(); };
    const auto drag = [&](QAction* act, std::function<void()> apply, Make make) {
      QToolButton* icon = iconFor(act);
      if (icon) installCanvasDrag(icon, begin(icon), canvas, std::move(apply), previewOf(&hooks, std::move(make)));
    };
    const auto trigger = [](QAction* act) { return [act] { if (act->isEnabled()) act->trigger(); }; };
    // The drop is the decision: no confirm, still one undo step and the confirmed clear's notice.
    // Dropped, the lines come back and the click's confirm grows out of the drop point.
    if (QToolButton* eraser = iconFor(hooks.acts->clearAll))
      installCanvasDropAt(eraser, begin(eraser), canvas, [this](const QPoint& at) {
        if (hooks.acts->clearAll->isEnabled())
          askClearAllLines(hooks.canvas()->window(), hooks.canvas(), hooks.notify(), support::cursorOrigin(at));
      }, previewOf(&hooks, edited([](CanvasScene& s) { s.setLines({}); })));
    drag(hooks.acts->rotateRight, trigger(hooks.acts->rotateRight), edited([](CanvasScene& s) { s.rotateImage(true); }));
    // With a line selected Rotate Left arms the line-turn chord instead, so it previews nothing then.
    drag(hooks.acts->rotateLeft, trigger(hooks.acts->rotateLeft), [](CanvasWidget& c) {
      std::shared_ptr<CanvasScene> copy = c.selectionCount() ? nullptr : c.previewCopy();
      if (copy) copy->rotateImage(false);
      return copy;
    });
    drag(hooks.acts->flipImage, trigger(hooks.acts->flipImage), edited([](CanvasScene& s) { s.flipImage(); }));
    drag(hooks.acts->undo, trigger(hooks.acts->undo), [](CanvasWidget& c) { return c.previewCopy(-1); });
    drag(hooks.acts->redo, trigger(hooks.acts->redo), [](CanvasWidget& c) { return c.previewCopy(+1); });

    // Points and Lines: the box or its caption, previewed toggled; the drop is the box's own click.
    for (const auto& pair : {std::pair{hooks.tools->showPointsCheck, hooks.acts->showPoints},
                             std::pair{hooks.tools->showLinesCheck, hooks.acts->showLines}}) {
      QCheckBox* box = pair.first;
      QAction* act = pair.second;
      const bool points = act == hooks.acts->showPoints;
      const Make toggled = [act, points](CanvasWidget& c) {
        std::shared_ptr<CanvasScene> copy = c.previewCopy();
        if (copy && points) copy->setShowPoints(!act->isChecked());
        else if (copy) copy->setShowLines(!act->isChecked());
        return copy;
      };
      const auto click = [box = QPointer<QCheckBox>(box)] { if (box && box->isEnabled()) box->click(); };
      installCanvasDrag(box, noModal(), canvas, click, previewOf(&hooks, toggled));
      if (QWidget* host = box->parentWidget())
        if (auto* caption = host->findChild<QLabel*>(QStringLiteral("toggleCaption"), Qt::FindDirectChildrenOnly))
          installCanvasDrag(caption, noModal(), canvas, click, previewOf(&hooks, toggled));
    }

    wireSelectRowDrags();
  }

  CanvasPreview ToolbarBuilder::editPreview(std::function<std::shared_ptr<CanvasScene>(CanvasWidget&)> make) {
    return previewOf(&hooks, std::move(make));
  }

}  // namespace stencil::gui
