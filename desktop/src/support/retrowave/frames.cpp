#include "frames.hpp"
#include "../skin/framedLook.hpp"
#include "ground.hpp"
#include "rows/rowGlow.hpp"
#include "../skin/skinMetrics.hpp"
#include "../skin/tileRole.hpp"
#include "../modal/ModalBackdrop.hpp"
#include "../drag/iconDrag.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QChildEvent>
#include <QDynamicPropertyChangeEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace stencil::support {

  namespace {
    constexpr int RING_REACH_PX = ModalBackdrop::RING_REACH_PX;
    constexpr int BAND_PX = 26;   // how far a frame's inset light reaches in: a flicker repaints only that band

    // A lamp's --rw-on read in 1/20 steps, so a flicker reuses its cached light.
    double stepped(double on) { return std::round(on * 20) / 20; }
    QRectF tubeBox(const QRect& r) { return QRectF(r).adjusted(0.75, 0.75, -0.75, -0.75); }
    bool isTube(WidgetKind k) { return k == WidgetKind::TILE || k == WidgetKind::FRAME || k == WidgetKind::FIELD; }
    bool isHost(WidgetKind k) { return k == WidgetKind::FRAME || k == WidgetKind::WINDOW; }
    QRect reached(const QRect& r) { return r.adjusted(-RING_REACH_PX, -RING_REACH_PX, RING_REACH_PX, RING_REACH_PX); }
    // `r` less its middle past the inset light's reach.
    QRegion band(const QRect& r) { return QRegion(r).subtracted(QRegion(r.adjusted(BAND_PX, BAND_PX, -BAND_PX, -BAND_PX))); }
    // The properties widgetKindOf, isLitOnHover and isWrapperPart read: only these move a widget in or out of a host's light.
    bool movesLight(const QByteArray& name) {
      return name == "kwChip" || name == "nameAffordance" || name == "stencilPaintedOut" || name == "fsBar";
    }

    // Who paints `w`'s outer light: its frame or window, so the light spills over the rows between as a box-shadow
    // does; with neither above it, its parent.
    QWidget* ringHost(const QWidget* w) {
      if (RetrowaveFrames::kindOf(w) != WidgetKind::FRAME)
        for (QWidget* up = w->parentWidget(); up && !up->isWindow(); up = up->parentWidget())
          if (isHost(RetrowaveFrames::kindOf(up))) return up;
      return w->isWindow() ? nullptr : w->parentWidget();
    }
  }  // namespace

  RetrowaveFrames::RetrowaveFrames(QObject* parent) : QObject(parent) {
    lamps = new RetrowaveLamps(this, {[this](QWidget* w) { repaintTube(w); },
                                      [](QWidget* w) { return isHost(kindOf(w)); }});
    ModalBackdrop::setRing([](QPainter& p, const QRect& box, double level) {   // a dialog's light, on its backdrop
      const RwFace f = rwFace(WidgetKind::WINDOW, RwState(), retrowaveTokensNow());
      p.setRenderHint(QPainter::Antialiasing);
      p.setOpacity(level);
      paintShadows(p, box, f.radius, f.outer);
      p.setPen(QPen(f.ring, 1));
      p.setBrush(Qt::NoBrush);
      p.drawRoundedRect(QRectF(box).adjusted(-0.5, -0.5, 0.5, 0.5), f.radius + 0.5, f.radius + 0.5);
    });
  }

  RetrowaveFrames::~RetrowaveFrames() { lamps->stop(); ModalBackdrop::setRing({}); }

  WidgetKind RetrowaveFrames::kindOf(const QWidget* w) { return widgetKindOf(w); }

  RwState RetrowaveFrames::stateOf(const QWidget* w, WidgetKind kind) const {
    RwState s;
    s.on = w->property(DROP_TARGET_PROPERTY).toBool() ? 1.0 : stepped(lamps->onOf(w));
    s.disabled = !w->isEnabled();
    s.hover = w->underMouse() && !s.disabled;
    const QWidget* focus = QApplication::focusWidget();
    s.focus = focus && (focus == w || w->isAncestorOf(focus));
    if (kind != WidgetKind::TILE) return s;
    if (isNamed(w, {"controlsPill", "modalClosePill"}) || w->property("kwChip").toBool()) s.radius = std::min(16.0, w->height() / 2.0);
    if (w->property("kwChipX").toBool()) s.radius = w->height() / 2.0;
    s.active = isTileChosen(w);
    // Only a primary burns brighter (tiles.css button.primary): the plain theme's accent-filled CTAs and toolbar openers
    // are plain tiles here, as tiles.css puts the browser's back (#settings-btn …).
    s.primary = w->property("primaryCta").toBool();
    s.danger = isTileDanger(w);
    return s;
  }

  void RetrowaveFrames::repaintTube(QWidget* w) const {
    const WidgetKind kind = kindOf(w);
    if (isWrapperPart(w) && w->parentWidget()) {   // its tube is the ground's box: that band of the ground repaints
      const QRect box = wrapperBox(w->parentWidget());
      w->parentWidget()->update(QRegion(reached(box)).subtracted(QRegion(box.adjusted(BAND_PX, BAND_PX, -BAND_PX, -BAND_PX))));
      return;
    }
    if (isHost(kind)) w->update(band(w->rect()));
    else w->update();
    if (QWidget* host = ringHost(w)) host->update(reached(QRect(w->mapTo(host, QPoint(0, 0)), w->size())));
  }

  bool RetrowaveFrames::eventFilter(QObject* o, QEvent* e) {
    if (!o->isWidgetType() || inside.contains(o)) return false;
    auto* w = static_cast<QWidget*>(o);
    switch (e->type()) {
      case QEvent::Paint: {
        const WidgetKind kind = kindOf(w);
        if (kind == WidgetKind::TILE) paintTile(w);
        return wantsOver(w, kind) && paintOver(w, static_cast<QPaintEvent*>(e), kind);
      }
      case QEvent::Enter: case QEvent::Leave: case QEvent::FocusIn: case QEvent::FocusOut:
      case QEvent::EnabledChange: case QEvent::MouseButtonPress: case QEvent::MouseButtonRelease:
        if (const WidgetKind k = kindOf(w); k == WidgetKind::TILE || k == WidgetKind::FIELD || isLitOnHover(w))
          repaintTube(w);
        if (e->type() == QEvent::FocusIn || e->type() == QEvent::FocusOut)
          if (QWidget* up = w->parentWidget(); up && kindOf(up) == WidgetKind::FIELD) repaintTube(up);
        return false;
      case QEvent::ChildAdded: case QEvent::ChildRemoved:
        if (QObject* child = static_cast<QChildEvent*>(e)->child(); child->isWidgetType()) {
          lit.remove(static_cast<QWidget*>(child));
          dropLit(w);
          if (e->type() == QEvent::ChildRemoved)   // a torn-down subtree's hosts, keyed by addresses a new widget may reuse
            for (auto it = lit.begin(); it != lit.end();) it = it->host ? std::next(it) : lit.erase(it);
        }
        return false;
      case QEvent::ParentChange: case QEvent::StyleChange: dropLit(w); return false;
      case QEvent::DynamicPropertyChange:
        if (movesLight(static_cast<QDynamicPropertyChangeEvent*>(e)->propertyName())) dropLit(w);
        if (isGround(w)) applySkinMetrics(w);   // fullscreen: no page gap
        if (w->property("nameAffordance").toBool()) repaintTube(w);   // painted in or out: its light comes or goes
        return false;
      case QEvent::Show: case QEvent::Hide: case QEvent::WindowStateChange:
        if (w->isWindow()) { if (e->type() != QEvent::Hide) lamps->wake(); }
        else if (isTube(kindOf(w)) || isLitOnHover(w)) repaintTube(w);   // its light comes or goes with it, not a stale halo
        return false;
      default: return false;
    }
  }

  // Under its own paint: the tile, its inset light and its tube; its glyph and words are the sheet's, over them.
  void RetrowaveFrames::paintTile(QWidget* w) {
    const RwFace f = rwFace(WidgetKind::TILE, stateOf(w, WidgetKind::TILE), retrowaveTokensNow());
    QPainter p(w);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath body;
    body.addRoundedRect(tubeBox(w->rect()), f.radius, f.radius);
    if (f.fill.isValid()) p.fillPath(body, f.fill);
    paintShadows(p, w->rect(), f.radius, f.inset);
    rwStrokeTube(p, w->rect(), f);
    lamps->offer(w);
  }

  bool RetrowaveFrames::wantsOver(QWidget* w, WidgetKind kind) const {
    return isHost(kind) || isGround(w) || rwIsRowList(w) || w->objectName() == QLatin1String("consoleBox") || !litUnder(w).isEmpty();
  }

  // A host lists only its descendants, so a change at `w` reaches no list but its own and its ancestors'.
  void RetrowaveFrames::dropLit(const QWidget* w) {
    for (; w; w = w->parentWidget()) lit.remove(w);
  }

  const QVector<QPointer<QWidget>>& RetrowaveFrames::litUnder(QWidget* host) const {
    if (const auto it = lit.constFind(host); it != lit.constEnd() && it->host == host) return it->kids;
    QVector<QPointer<QWidget>> kids;
    const QList<QWidget*> under = isHost(kindOf(host)) ? host->findChildren<QWidget*>() : host->findChildren<QWidget*>(Qt::FindDirectChildrenOnly);
    for (QWidget* c : under)   // a name chip lights only hovered: kept, and asked again as it paints
      if (!c->isWindow() && !isWrapperPart(c) && (isTube(kindOf(c)) || hasTextGlow(c) || isLitOnHover(c) || rwHasPartLights(c) ||
                                                    c->objectName().startsWith(QLatin1String("chatCard"))) &&
          ringHost(c) == host) kids << c;
    return lit.insert(host, {host, kids})->kids;
  }

  // The widget's own paint first, then the sky (the ground), its own tube (a frame or window) and its children's light.
  bool RetrowaveFrames::paintOver(QWidget* w, QPaintEvent* e, WidgetKind kind) {
    paintOwnFirst(inside, w, e);
    QPainter p(w);
    p.setRenderHint(QPainter::Antialiasing);
    const RetrowaveTokens& t = retrowaveTokensNow();
    if (isGround(w)) {
      paintRetrowaveSky(p, w->rect(), e->rect(), t);
      paintWrapper(p, w, t, [this](const QWidget* bar) { return stepped(lamps->onOf(bar)); });
    }
    if (isHost(kind)) {
      if (!isWrapperPart(w)) {
        const RwFace f = rwFace(kind, stateOf(w, kind), t);
        const QRect box = frameBoxOf(w);
        paintShadows(p, box, f.radius, f.inset);
        rwStrokeTube(p, box, f);
      }
      lamps->offer(w);
    }
    paintRowLight(p, w, t);
    paintRowGlows(p, w, t);
    if (isNamed(w, {"chatTitleBar"})) lamps->offer(w);   // the chat's title dims and relights with its lamp
    paintCrt(p, w, t);
    paintRings(p, w, e->rect());
    return true;
  }

  // Each framed child's outer light, under the children: a later sibling covers it, as a later box covers a box-shadow.
  void RetrowaveFrames::paintRings(QPainter& p, QWidget* w, const QRect& dirty) const {
    const RetrowaveTokens& t = retrowaveTokensNow();
    for (const QPointer<QWidget>& kid : litUnder(w)) {
      QWidget* child = kid.data();
      if (!child || !child->isVisible()) continue;
      const QPoint at = child->mapTo(w, QPoint(0, 0));
      const QRect box = frameBoxOf(child).translated(at);
      if (!reached(box).intersects(dirty)) continue;   // out of this paint
      const QRect seen = seenIn(child, w);
      p.setClipRect(seen);   // the rings are the paint's last layer: each replaces the last clip
      if (paintPartLights(p, child, at, t) || paintCardGlow(p, child, box, t)) continue;
      const WidgetKind k = kindOf(child);
      const bool words = hasTextGlow(child);
      if (!(isTube(k) || words) || !seen.intersects(box)) continue;
      if (words) { paintTextGlow(p, child, box.topLeft(), t, stepped(lamps->onOf(w))); continue; }
      const RwFace f = rwFace(k, stateOf(child, k), t);
      paintShadows(p, box, f.radius, f.outer);
      if (!f.ring.isValid()) continue;
      p.setBrush(Qt::NoBrush);
      p.setPen(QPen(f.ring, 1));
      p.drawRoundedRect(QRectF(box).adjusted(-0.5, -0.5, 0.5, 0.5), f.radius + 0.5, f.radius + 0.5);
    }
  }

}  // namespace stencil::support
