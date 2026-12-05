#include "HoverTip.hpp"
#include "CanvasTooltip.hpp"
#include "CanvasWidget.hpp"
#include "fileStore.hpp"

#include <QTimer>

#include <algorithm>

// The canvas hover tooltip: its reveal debounce and the rows it shows.

namespace stencil::gui {

  // Debounced by target (browser tooltip.js scheduleShow); `immediate` skips the wait.
  void HoverTip::scheduleHoverShow(const QString& key, std::function<void()> revealFn,
                                     bool immediate) {
    if (immediate) {
      if (hoverTooltipTimer) hoverTooltipTimer->stop();
      hoverPendingKey.clear();
      hoverPendingReveal = nullptr;
      hoverShownKey = key;
      revealFn();
      return;
    }
    if (hoverShownKey == key) { revealFn(); return; }
    if (hoverPendingKey == key) { hoverPendingReveal = std::move(revealFn); return; }
    // A different target: hide only if one is actually ON SCREEN, else just drop the timer.
    if (!hoverShownKey.isEmpty()) {
      hoverShownKey.clear();
      hooks.tooltip()->dismiss();
    } else if (hoverTooltipTimer) {
      hoverTooltipTimer->stop();
    }
    hoverPendingKey = key;
    hoverPendingReveal = std::move(revealFn);
    if (!hoverTooltipTimer) {
      hoverTooltipTimer = new QTimer(hooks.window);
      hoverTooltipTimer->setSingleShot(true);
      // Same 200 ms wake-up as every other tooltip (main.cpp SH_ToolTip_WakeUpDelay).
      hoverTooltipTimer->setInterval(200);
      QObject::connect(hoverTooltipTimer, &QTimer::timeout, hooks.window, [this] { showPending(); });
    }
    hoverTooltipTimer->start();
  }

  void HoverTip::showPending() {
    hoverShownKey = hoverPendingKey;
    hoverPendingKey.clear();
    auto fn = std::move(hoverPendingReveal);
    hoverPendingReveal = nullptr;
    if (fn) fn();
  }

  void HoverTip::revealPendingNow() {
    if (!hoverTooltipTimer || !hoverTooltipTimer->isActive()) return;
    hoverTooltipTimer->stop();
    showPending();
  }

  // Drops the pending reveal too — an abandoned target must not pop in late.
  void HoverTip::hideHoverTooltip() {
    if (hoverTooltipTimer) hoverTooltipTimer->stop();
    hoverPendingKey.clear();
    hoverPendingReveal = nullptr;
    hoverShownKey.clear();
    hooks.tooltip()->dismiss();
  }

  // Port of tooltip.js applyHover: Alt → hide; Ctrl → cursor coords; else nearest point; else hovered line; else hide.
  void HoverTip::onHoverDetail(double imageX, double imageY,
                                 const QPoint& globalPos,
                                 Qt::KeyboardModifiers mods, bool immediate) {
    if (!hooks.settings->tooltipEnabled || !hooks.canvas()->hasImage()) {
      hideHoverTooltip();
      return;
    }
    if (mods & Qt::AltModifier) {  // Alt held -> hide
      hideHoverTooltip();
      return;
    }
    // Compare view: nothing the "before" half covers can be labelled.
    const auto shown = [this](double x, double y) {
      return !hooks.canvas()->compareReadOnly() || hooks.canvas()->compareShowsEdited(x, y);
    };
    if (!shown(imageX, imageY)) {
      hideHoverTooltip();
      return;
    }
    const auto dims = hooks.page.page();

    // By value: copies outlive this frame in the hover-delay closures. tooltip.js show: Coordinate | X | Y.
    auto rowsForPoint = [this, dims](double px, double py) {
      const auto page = hooks.page.at(px, py);
      // Per-row visibility (contextMenu.js tooltipShowScreen/Page/Coords → tooltip.js show()).
      core::TooltipRowFlags flags;
      flags.showScreen = hooks.settings->tooltipShowScreen;
      flags.showPage = hooks.settings->tooltipShowPage;
      flags.showCoords = hooks.settings->tooltipShowCoords;
      const auto coreRows =
          core::buildTooltipRows({px, py}, page, dims, flags, hooks.page.unit());
      TipTable out;
      out.head = {QStringLiteral("Coordinate"), QStringLiteral("X"), QStringLiteral("Y")};
      for (const auto& r : coreRows)   // the core joins the pair as "x, y"; the table gives each its column
        out.rows.append(QStringList{QString::fromStdString(r.first)} + QString::fromStdString(r.second).split(QStringLiteral(", ")));
      return out;
    };

    // Key is stable regardless of pixel, so the tooltip keeps following without re-waiting. Ctrl or Meta, as the
    // browser's ctrlKey || metaKey: on a Mac Qt names ⌘ Control and the Control key Meta. Or either tapped twice.
    if (((mods & (Qt::ControlModifier | Qt::MetaModifier)) || latchHolds(imageX, imageY)) && !(mods & Qt::ShiftModifier)) {
      scheduleHoverShow(QStringLiteral("coords"), [this, globalPos, imageX, imageY, rowsForPoint] {
        hooks.tooltip()->setTable(rowsForPoint(imageX, imageY));
        hooks.tooltip()->showAt(globalPos);
      }, immediate || latch.isOn());
      return;
    }

    // The browser's app.findNearestPoint then app.findLineAt: HIT radii over the zoom, drawn marks only.
    const pointerTuning::Table& tune = pointerTuning::table();
    const model::ShownMarks marks = hooks.canvas()->shownMarks();
    if (const auto hit = model::firstPointWithin(hooks.canvas()->getLines(), hooks.canvas()->getCurrentLine(), marks,
                                                 imageX, imageY, hooks.canvas()->hitRadius(tune.pointRadiusPx))) {
      const core::Point& nearest = *hit;
      // A point straddling the divider is labelled only where it is drawn.
      if (!shown(nearest.x, nearest.y)) {
        hideHoverTooltip();
        return;
      }
      const double nx = nearest.x, ny = nearest.y;
      const QString key = QStringLiteral("point:%1:%2").arg(nx).arg(ny);
      scheduleHoverShow(key, [this, globalPos, nx, ny, rowsForPoint] {
        hooks.tooltip()->setTable(rowsForPoint(nx, ny));
        hooks.tooltip()->showAt(globalPos);
      }, immediate);
      return;
    }

    const int hitLineIdx =
        model::lineAt(hooks.canvas()->getLines(), marks, imageX, imageY, hooks.canvas()->hitRadius(tune.lineRadiusPx));
    if (hitLineIdx == -1) {
      hideHoverTooltip();
      return;
    }

    // Start/End, or ALL points with Shift (tooltip.js showLine).
    const bool showAll = bool(mods & Qt::ShiftModifier);
    const QString key = QStringLiteral("line:%1:%2").arg(hitLineIdx).arg(showAll);
    scheduleHoverShow(key, [this, globalPos, hitLineIdx, showAll] {
      // Read the lines fresh at reveal time (browser parity) and re-check the index — the line may be gone.
      const core::Lines& fresh = hooks.canvas()->getLines();
      if (hitLineIdx >= int(fresh.size())) return;
      const auto& hitLine = fresh[hitLineIdx];
      if (hitLine.points.empty()) return;
      const auto u = hooks.page.unit();
      const QString ulbl = QString::fromStdString(u.label);
      const auto& pts = hitLine.points;
      const bool every = showAll || pts.size() <= 2;
      TipTable table;
      table.head = {every ? QStringLiteral("#") : QStringLiteral("Point"), QStringLiteral("Pixel"),
                    QStringLiteral("Page (%1)").arg(ulbl)};
      auto fmt = [&](const QString& label, const core::Point& p) {
        const auto page = hooks.page.at(p.x, p.y);
        table.rows.append({label, QStringLiteral("%1, %2 px").arg(qRound(p.x)).arg(qRound(p.y)),
                           QStringLiteral("%1, %2 %3").arg(page.x * u.factor, 0, 'f', 2).arg(page.y * u.factor, 0, 'f', 2).arg(ulbl)});
      };
      if (every) {
        for (std::size_t i = 0; i < pts.size(); ++i) fmt(QString::number(i + 1), pts[i]);
      } else {
        fmt(QStringLiteral("Start"), pts.front());
        fmt(QStringLiteral("End"), pts.back());
        table.hintPoints = int(pts.size());
      }
      hooks.tooltip()->setTable(table);
      hooks.tooltip()->showAt(globalPos);
    }, immediate);
  }

}  // namespace stencil::gui
