#include "frames.hpp"

#include "ground.hpp"
#include "../motionPrefs.hpp"
#include "../skinPrefs.hpp"
#include "../skin/skinFont.hpp"
#include "../skin/skinMetrics.hpp"
#include "../skin/widgetKind.hpp"
#include "../vsync/FramePulse.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QPaintEvent>
#include <QPainter>

#include <cmath>

namespace stencil::support {

  namespace {
    constexpr char CAPS[] = "dsCaps";   // set where the skin put a title in capitals, to give its case back
    constexpr int GROUNDS_KEPT = 8;

    bool isTicked(const QWidget* w) {
      return isNamed(w, {"canvasViewport", "modalShell"}) || (isNamed(w, {"mainToolbar"}) && w->property("fsBar").toBool());
    }
    bool isPanelHost(const QWidget* w) { return isPointsPanel(w); }
  }  // namespace

  DestinyFrames::DestinyFrames(QObject* parent) : QObject(parent) {
    ticker = new FrameTicker(this, [this] { tick(); });
  }

  DestinyFrames::~DestinyFrames() {
    ticker->stop();
    dropCapsTitles(CAPS);
  }

  bool DestinyFrames::isDrifting() const { return ticker->isActive(); }

  bool DestinyFrames::eventFilter(QObject* o, QEvent* e) {
    if (!o->isWidgetType() || inside.contains(o)) return false;
    auto* w = static_cast<QWidget*>(o);
    switch (e->type()) {
      case QEvent::Paint:
        if (isGround(w) || isPanelHost(w) || isTicked(w)) return paintOver(w, static_cast<QPaintEvent*>(e));
        if (isInsetTile(w)) return paintInset(w, static_cast<QPaintEvent*>(e));
        return false;
      case QEvent::Polish: case QEvent::Show: case QEvent::FontChange:
        if (isCapsTitle(w)) setCapsTitle(w, true, CAPS);
        return false;
      case QEvent::DynamicPropertyChange:
        if (isGround(w)) applySkinMetrics(w);   // fullscreen: no page gap
        return false;
      case QEvent::ChildAdded: case QEvent::ChildRemoved: case QEvent::Hide:
        for (Ground& g : grounds)
          if (g.w == w || (g.w && g.w->isAncestorOf(w))) g.stale = true;
        return false;
      default: return false;
    }
  }

  // The widget's own paint first, then the skin's under its children.
  bool DestinyFrames::paintOver(QWidget* w, QPaintEvent* e) {
    inside.insert(w);
    QCoreApplication::sendEvent(w, e);
    inside.remove(w);
    QPainter p(w);
    const DestinyTokens& t = destinyTokensNow();
    if (isGround(w)) {
      const bool still = motionReduced();
      paintDestinyGround(p, w->rect(), e->rect(), t, skinDark(), still ? 0 : FramePulse::now());
      paintDestinyPanel(p, wrapperBox(w), t);
      if (!still) track(w);
    } else if (isPanelHost(w)) {
      paintDestinyPanel(p, frameBoxOf(w), t);
    } else {
      paintDestinyTicks(p, w->rect(), t.ruleHi);
    }
    return true;
  }

  // tiles.css: the slot's 1px dark ring inside its rim, 55% black at rest, 45% hot, 50% chosen.
  bool DestinyFrames::paintInset(QWidget* w, QPaintEvent* e) {
    inside.insert(w);
    QCoreApplication::sendEvent(w, e);
    inside.remove(w);
    const auto* b = qobject_cast<const QAbstractButton*>(w);
    const bool chosen = b && b->isChecked(), hot = w->isEnabled() && w->underMouse();
    QPainter p(w);
    p.setPen(QPen(QColor(0, 0, 0, chosen ? 128 : hot ? 115 : 140), 1));
    p.drawRect(QRectF(w->rect()).adjusted(1.5, 1.5, -1.5, -1.5));
    return true;
  }

  void DestinyFrames::track(QWidget* ground) {
    grounds.erase(std::remove_if(grounds.begin(), grounds.end(), [](const Ground& g) { return !g.w; }), grounds.end());
    const bool known = std::any_of(grounds.begin(), grounds.end(), [ground](const Ground& g) { return g.w == ground; });
    if (!known && grounds.size() < GROUNDS_KEPT) grounds.push_back({ground, {}, true});
    ticker->start();
  }

  // Each beat the drift moved a whole pixel, the gaps between the panels repaint; a hidden or stilled ground drops out.
  void DestinyFrames::tick() {
    const QPointF drift = destinySmokeDrift(FramePulse::now());
    const int now = int(std::floor(drift.x())) * 1000 + int(std::floor(drift.y()));
    grounds.erase(std::remove_if(grounds.begin(), grounds.end(), [](const Ground& g) { return !g.w || !g.w->isVisible(); }), grounds.end());
    if (grounds.isEmpty() || motionReduced()) { ticker->stop(); grounds.clear(); return; }
    if (now == step) return;
    step = now;
    for (Ground& g : grounds) {
      QWidget* ground = g.w.data();
      if (ground->window()->isMinimized()) continue;
      if (g.stale) {
        g.panels.clear();
        for (QWidget* c : ground->findChildren<QWidget*>())
          if (isNamed(c, {"canvasViewport"}) || isPointsPanel(c)) g.panels << c;
        g.stale = false;
      }
      QRegion gaps(ground->rect());
      gaps -= wrapperBox(ground).adjusted(1, 1, -1, -1);
      // The points panel's frame is shorter than its widget: the smoke under it is a gap too, or it froze there.
      for (const QPointer<QWidget>& panel : g.panels)
        if (panel && panel->isVisible())
          gaps -= (isPointsPanel(panel) ? frameBoxOf(panel) : panel->rect()).translated(panel->mapTo(ground, QPoint(0, 0))).adjusted(1, 1, -1, -1);
      ground->update(gaps);
    }
  }

}  // namespace stencil::support
