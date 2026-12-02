// The points panel ≤960 (browser animations/responsive.css and collapse.css): stacked under the canvas
// at the editor's full width with no drag handle, folding up to its header (the tabs stay) with the
// chevron pointing up while open and down once folded. Unstacked, its side and width come back.
#include "NarrowLayout.hpp"
#include "PanelSlide.hpp"
#include "SelectionPanel.hpp"
#include "toolbarMetrics.hpp"   // CENTRAL_SIDE_MARGIN
#include "windowMotion.hpp"     // startExtentSlide
#include "../../support/motionPrefs.hpp"
#include "../../support/genie/GenieGhost.hpp"
#include "../../support/motion/DisintegrateOverlay.hpp"

#include <QLayout>
#include <QMainWindow>
#include <QPointer>
#include <QTimer>
#include <QToolButton>
#include <QVariantAnimation>
#include <algorithm>

namespace stencil::gui {

  namespace {
    // The canvas row's insets either side (WindowAssembly::setupCanvasArea), and the page under the card.
    constexpr QMargins STACKED_MARGINS{6, 0, CENTRAL_SIDE_MARGIN, 8};
    constexpr qreal CHEVRON_UP = -90;    // collapse.css ≤960: rotate(-90deg) while shown
    constexpr qreal CHEVRON_DOWN = 90;   // …rotate(90deg) once folded
  }  // namespace

  bool NarrowLayout::foldStacked(bool show, bool animate) {
    if (!stacked || !ui.panel) return false;
    setFolded(!show, animate);
    return true;
  }

  int NarrowLayout::foldedHeight() const {
    const QWidget* title = ui.panel ? ui.panel->titleBarWidget() : nullptr;
    const QMargins m = ui.panel ? ui.panel->contentsMargins() : QMargins();
    return (title ? title->sizeHint().height() : 0) + m.top() + m.bottom();
  }

  // The panel's height with STACKED_MIN_ROWS rows on the open tab: `hint` hugs the rows it has, fixed-height each.
  int NarrowLayout::roomForRows(int hint) const {
    const int h = ui.panel->heightForRows(STACKED_MIN_ROWS, hint);
    return h >= 0 ? h : foldedHeight() + STACKED_MIN_ROWS_H;
  }

  // Open and settled, it grows to its rows (and room for STACKED_MIN_ROWS), never past its share; a taller one stays.
  void NarrowLayout::growToRows() {
    SelectionPanel* p = ui.panel;
    if (!p || !ui.editor || !stacked || folded || foldAnim) return;
    p->invalidateContent();
    const int hint = p->sizeHint().height();
    const int want = std::max(roomForRows(hint), std::min(hint, int(ui.editor->height() * STACKED_SHARE)));
    if (p->height() < want) ui.editor->resizeDocks({p}, {want}, Qt::Vertical);
  }

  void NarrowLayout::stackPanel(bool on) {
    SelectionPanel* p = ui.panel;
    if (!p || !ui.editor || on == stacked) return;
    if (foldAnim) foldAnim->stop();
    if (on) {
      sideArea = ui.editor->dockWidgetArea(p) == Qt::LeftDockWidgetArea ? Qt::LeftDockWidgetArea : Qt::RightDockWidgetArea;
      const bool hidden = p->isHidden();
      sideWidth = !hidden && p->width() > 120 ? p->width() : (hooks.panelWidth ? hooks.panelWidth() : PanelSlide::DEFAULT_WIDTH);
      stacked = true;
      p->setMinimumWidth(0);
      p->setMaximumWidth(QWIDGETSIZE_MAX);
      p->setContentsMargins(STACKED_MARGINS);
      // The panel's rows squeeze, and the canvas gives up the header's floor: the window's own floor stays.
      p->widget()->setMinimumHeight(1);
      if (ui.canvasView)
        ui.canvasView->setMinimumHeight(std::max(1, ui.canvasView->minimumSizeHint().height() - foldedHeight() - 1));
      ui.editor->addDockWidget(Qt::BottomDockWidgetArea, p);
      // Folded the browser's panel stays as its header; the desktop's hidden panel comes back as that.
      if (hidden) p->show();
      setFolded(hidden, false);
      stackedHeight = 0;   // freshly stacked it hugs its rows; the fold above read the side panel's height
    } else {
      const bool wasFolded = folded;
      if (wasFolded) setFolded(false, false);
      stacked = folded = false;
      p->setFoldedHeader(false);
      p->setMinimumHeight(0);
      p->setMaximumHeight(QWIDGETSIZE_MAX);
      p->setContentsMargins(0, 0, PanelSlide::EDGE_GAP, 0);
      p->widget()->setMinimumHeight(0);
      QSizePolicy drop = p->widget()->sizePolicy();
      drop.setRetainSizeWhenHidden(false);
      p->widget()->setSizePolicy(drop);
      if (ui.canvasView) ui.canvasView->setMinimumHeight(0);
      ui.editor->addDockWidget(sideArea, p);
      p->setMinimumWidth(PanelSlide::MIN_WIDTH);
      p->setChevronRest(0);
      p->spinCollapseChevron(0, 0, 0);
      if (hooks.setPanelWidth) hooks.setPanelWidth(sideWidth);
      if (wasFolded) p->hide();
      else {
        ui.editor->resizeDocks({p}, {sideWidth}, Qt::Horizontal);
        const QPointer<SelectionPanel> panel(p);
        const int width = sideWidth;   // the layout settles a pass later, and takes the width again
        QTimer::singleShot(0, this, [this, panel, width] {
          if (panel && !stacked && !panel->isHidden()) ui.editor->resizeDocks({panel.data()}, {width}, Qt::Horizontal);
        });
      }
    }
    if (hooks.panelPlaced) hooks.panelPlaced();
  }

  void NarrowLayout::setFolded(bool fold, bool animate) {
    SelectionPanel* p = ui.panel;
    QWidget* body = p ? p->widget() : nullptr;
    if (!body || !ui.editor) return;
    if (foldAnim) foldAnim->stop();
    if (support::motionReduced()) animate = false;
    if (fold && !folded && body->isVisible() && p->height() > foldedHeight() + 40) stackedHeight = p->height();
    const bool was = folded;
    folded = fold;
    p->setFoldedHeader(fold);
    const int closed = foldedHeight();
    if (!fold) {   // measured shown and uncapped: the folded cap bounds the dock's hint, and its height fell to the floor
      p->setMaximumHeight(QWIDGETSIZE_MAX);
      body->show();
      if (QLayout* l = body->layout()) l->activate();
      if (QLayout* l = p->layout()) l->invalidate();
    }
    // Its first height hugs its rows (browser: the card's own height), up to a share of the editor.
    const int hug = std::min(p->sizeHint().height(), int(ui.editor->height() * STACKED_SHARE));
    const int open = std::max({roomForRows(p->sizeHint().height()), hug, stackedHeight});
    const PanelFoldClocks& clocks = panelFoldClocks();
    const int ms = fold ? clocks.panelOutMs : clocks.panelInMs;
    const qreal rest = fold ? CHEVRON_DOWN : CHEVRON_UP;
    p->spinCollapseChevron(animate && was != fold ? (fold ? CHEVRON_UP : CHEVRON_DOWN) : rest, rest, animate ? ms : 0);
    p->setChevronRest(rest);
    const QPointer<SelectionPanel> panel(p);
    const auto finish = [this, panel, fold, open, closed] {
      if (!panel) return;
      if (fold) {
        // Kept in the dock's layout while hidden, or the dock's width caps at its header's (Qt drops hidden items).
        QSizePolicy keep = panel->widget()->sizePolicy();
        keep.setRetainSizeWhenHidden(true);
        panel->widget()->setSizePolicy(keep);
        panel->widget()->hide();
        panel->setMinimumHeight(0);
        panel->setMaximumHeight(closed);
      } else {
        panel->setMinimumHeight(0);
        panel->setMaximumHeight(QWIDGETSIZE_MAX);
        ui.editor->resizeDocks({panel.data()}, {open}, Qt::Vertical);
        QTimer::singleShot(0, this, [this, panel, open] {
          if (panel && stacked && !folded) ui.editor->resizeDocks({panel.data()}, {open}, Qt::Vertical);
        });
      }
      if (hooks.panelPlaced) hooks.panelPlaced();
    };
    if (!animate || was == fold) { finish(); return; }
    flyFold(fold, open, closed, ms);
    const int from = fold ? p->height() : closed;
    p->setFixedHeight(from);
    foldAnim = startExtentSlide(p, from, fold ? closed : open, ms,
                                [panel](int v) { if (panel) panel->setFixedHeight(v); }, finish, panelSlideEase());
  }

  // The list's picture flies into (fold) or out of the chevron as its height runs (browser panel/coordFold.js
  // flyStacked): grains under the particle modes, a pour under Sliding and Neon; Transition is the height alone.
  void NarrowLayout::flyFold(bool fold, int open, int closed, int ms) {
    SelectionPanel* p = ui.panel;
    QWidget* body = p->widget();
    auto* chevron = p->findChild<QToolButton*>(QStringLiteral("panelCollapseBtn"));
    const bool dust = support::isDustMotionOk();
    if (!chevron || !(dust || support::isSlideMotionOk())) return;
    const QMargins m = p->contentsMargins();
    const QPoint at = p->mapTo(ui.editor, QPoint(0, 0));
    QRect picture(body->mapTo(ui.editor, QPoint(0, 0)), body->size());
    if (!fold) {   // its open box: the panel's bottom stays put, so the list stands `open` above it
      picture = QRect(at.x() + m.left(), at.y() + p->height() - open + closed - m.bottom(),
                      p->width() - m.left() - m.right(), open - closed);
      body->resize(picture.size());
    }
    if (picture.width() < 8 || picture.height() < 8) return;
    const QPixmap snap = body->grab();
    const QPoint home = chevron->mapTo(ui.editor, chevron->rect().center());
    const auto unveil = liftVeil(body, veilBehindDust(body));
    if (dust) {
      const PanelFoldClocks& clocks = panelFoldClocks();
      QWidget* fx = DisintegrateOverlay::overSurface(snap, picture, ui.editor, home, !fold,
                                                     fold ? clocks.dustOutMs : clocks.dustInMs,
                                                     body->palette().color(QPalette::WindowText));
      if (fx) connect(fx, &QObject::destroyed, this, unveil);
      else unveil();
      return;
    }
    if (!support::genie::fly(ui.window, snap, QRect(ui.editor->mapToGlobal(picture.topLeft()), picture.size()),
                             support::genie::originStrip(ui.editor->mapToGlobal(home)), !fold, /*asWindow=*/false, unveil, ms))
      unveil();
  }

}  // namespace stencil::gui
