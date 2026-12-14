#include "dropGlow.hpp"
#include "iconDrag.hpp"
#include "skinPrefs.hpp"
#include "dragDust.hpp"
#include "../skin/SkinLookStrategy.hpp"
#include "../vsync/FramePulse.hpp"

#include <QApplication>
#include <QHash>
#include <QPainter>
#include <QRegion>
#include <algorithm>
#include <array>
#include <utility>
#include <cmath>

namespace stencil::support {

  namespace {
    constexpr int TARGET_PAD = 34;   // px a target's glow stands off it: retrowave's 28px blur over its 6px spread
    constexpr double SETTLE_MS = 1000;   // a still cloud's flight: past the longest shard's life, so it is full
    constexpr int GLOW_RADIUS = 7;
    constexpr double RIM_PAD = 2;    // px the mode's rim stands off the body (browser rimLine.js padPx)
    constexpr int BAND_IN = 14;      // px inside the target a moving look repaints: a mote's lift and a tube's halo

    // browser rimLine.js RIM_LINE, [available, hovered]: widths and blurs px, alphas 0–1, a neon pulse's period ms.
    struct RimTune {
      double width[2], alpha[2], blur[2], periodMs[2], core[2];
    };
    constexpr RimTune OUTLINE_RIM{{2, 3}, {0.75, 1}, {0, 0}, {0, 0}, {0.5, 0.8}};
    constexpr RimTune MOTES_RIM{{2, 3}, {0.75, 1}, {0, 8}, {0, 0}, {0.5, 0.8}};
    constexpr RimTune NEON_RIM{{2.5, 3}, {0.55, 1}, {12, 22}, {2800, 1200}, {0.7, 0.95}};
    constexpr std::array<RimTune, 3> RIMS{OUTLINE_RIM, MOTES_RIM, NEON_RIM};   // by DragLook
    // The glow as wide faint strokes under the line, {share of the blur each side, share of the alpha} (GLOW_PASSES).
    constexpr std::array<std::pair<double, double>, 3> GLOW_PASSES{{{1, 0.14}, {0.6, 0.2}, {0.3, 0.3}}};

    void strokeRim(QPainter& p, const QRectF& b, double r, QColor c, double width, double alpha) {
      c.setAlphaF(std::clamp(alpha, 0.0, 1.0));
      p.setBrush(Qt::NoBrush);
      p.setPen(QPen(c, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      p.drawRoundedRect(b, r, r);
    }

    // The rim in its accent, a glow under it, neon stroked twice so one pass is not too faint off an accent title,
    // and a white core so it still reads round a control filled with the accent; `beat` 0..1 a neon pulse's.
    void paintRim(QPainter& p, const QRectF& b, double radius, const QColor& accent, DragLook look, bool over,
                  double beat) {
      const RimTune& t = RIMS[static_cast<std::size_t>(look)];
      const int i = over ? 1 : 0;
      const double alpha = look == DragLook::NEON ? t.alpha[0] + (t.alpha[1] - t.alpha[0]) * beat : t.alpha[i];
      const double r = std::min({radius, b.width() / 2, b.height() / 2}), w = t.width[i];
      const int strokes = look == DragLook::NEON ? 2 : 1;
      const double blur = t.blur[i] * (0.6 + 0.4 * beat);
      if (blur > 0)
        for (const auto& [reach, share] : GLOW_PASSES) strokeRim(p, b, r, accent, w + 2 * blur * reach, alpha * share);
      for (int k = 0; k < strokes; ++k) strokeRim(p, b, r, accent, w, alpha);
      strokeRim(p, b, r, Qt::white, 1.0, t.core[i] * (0.5 + 0.5 * beat));
    }

    // Keyed by target; an entry leaves with its target, taking the glow along.
    QHash<const QWidget*, QPointer<DropGlow>>& glows() {
      static QHash<const QWidget*, QPointer<DropGlow>> live;
      return live;
    }

    FrameTicker* glowTicker() {
      static QPointer<FrameTicker> ticker;
      if (!ticker) ticker = new FrameTicker(qApp, [] {
        bool any = false;
        for (const QPointer<DropGlow>& g : glows())
          if (g && g->isAnimated()) { g->beat(); any = true; }
        if (!any) ticker->stop();
      });
      return ticker;
    }

  }  // namespace

  bool dropGlowsBeating() { return glowTicker()->isActive(); }

  DropGlow::DropGlow(QWidget* target)
      : QWidget(target->window()), target(target), shape(targetShape(target, GLOW_RADIUS)),
        look(dragLook()) {
    setObjectName(QLatin1String(DROP_GLOW_NAME));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    // Its shards fly on a window-wide layer, as on the browser's one overlay: no margin clips their reach.
    if (look == DragLook::MOTES) shards = new ShardLayer(target->window(), particleStyle());
    track();
    lastBeat = FramePulse::now();
    if (shards && !isAnimated()) settleShards();   // a cloud held still is shown full
  }

  DropGlow::~DropGlow() { delete shards.data(); }

  bool DropGlow::isAnimated() const {
    return target && dragLookMoves() && look != DragLook::OUTLINE;
  }

  int DropGlow::shardsLive() const { return shards ? shards->live() : 0; }

  QRect DropGlow::bodyRect() const { return body; }

  QRectF DropGlow::bodyBox() const { return clipped ? QRectF(body) : QRectF(body) - shape.inset; }

  // The mode's rim stands RIM_PAD off the body, held a px inside the window so the canvas's frame keeps its edge.
  QRectF DropGlow::ringBox() const {
    const QRectF ring = bodyBox().adjusted(-RIM_PAD, -RIM_PAD, RIM_PAD, RIM_PAD);
    return ring & QRectF(QRect(mapFrom(parentWidget(), QPoint(0, 0)), parentWidget()->size())).adjusted(1, 1, -1, -1);
  }

  QPointF DropGlow::centre() const { return QPointF(pos()) + bodyBox().center(); }

  void DropGlow::settleShards() { shards->settle(SETTLE_MS, centre(), bodyBox().size(), over); }

  void DropGlow::beat() {
    if (shards) {
      const qint64 now = FramePulse::now();
      const double dt = std::clamp(static_cast<double>(now - lastBeat), 1.0, 50.0);
      shards->beat(dt, centre(), bodyBox().size(), QPointF(), over);
      lastBeat = now;
    }
    const QRect inner = body.adjusted(BAND_IN, BAND_IN, -BAND_IN, -BAND_IN);
    update(inner.isValid() ? QRegion(rect()) - QRegion(inner) : QRegion(rect()));
  }

  void DropGlow::setOver(bool over) {
    if (this->over == over) return;
    this->over = over;
    if (shards && !isAnimated()) settleShards();
    update();
  }

  void DropGlow::track() {
    if (!target) return;
    // A cell or a header section runs out of its scrolled viewport: the glow lights what of it is seen.
    const QRect r(target->mapTo(parentWidget(), QPoint(0, 0)), target->size());
    QRect seen = r;
    for (const QWidget* w = target->parentWidget(); w && w != parentWidget(); w = w->parentWidget())
      seen &= QRect(w->mapTo(parentWidget(), QPoint(0, 0)), w->size());
    if (seen.isEmpty()) {   // scrolled out of sight: nothing of it to light
      if (shards) shards->hide();
      return hide();
    }
    clipped = seen != r;
    body = QRect(QPoint(TARGET_PAD, TARGET_PAD), seen.size());
    setGeometry(seen.adjusted(-TARGET_PAD, -TARGET_PAD, TARGET_PAD, TARGET_PAD));
    if (isHidden()) show();
    if (shards) {
      if (shards->isHidden()) shards->show();
      if (shards->at() != centre()) shards->place(centre());   // still: no repaint a move
    }
    // Under the drag's ghost, its shards and the glows lit after it: raised past them it trades places with each on
    // every move, and each swap repaints both.
    const QObjectList& stack = parentWidget()->children();
    for (auto above = stack.crbegin(); above != stack.crend() && *above != this; ++above)
      if (!dynamic_cast<const DragGhost*>(*above) && !dynamic_cast<const DropGlow*>(*above) &&
          !dynamic_cast<const ShardLayer*>(*above))
        return raise();
  }

  void DropGlow::paintEvent(QPaintEvent*) {
    if (!target) return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const double radius = shape.radius;
    paintSkinRing(p, bodyBox(), radius);
    const double periodMs = NEON_RIM.periodMs[over ? 1 : 0];
    const double beat = look == DragLook::NEON && isAnimated()
        ? 0.5 - 0.5 * std::cos(2 * M_PI * static_cast<double>(FramePulse::now()) / periodMs) : 1.0;
    paintRim(p, ringBox(), radius + RIM_PAD, dragAccent(target), look, over, beat);
  }

  // A skin's own ring under the mode's rim, as its tiles.css box-shadow sits under the browser's overlay.
  void DropGlow::paintSkinRing(QPainter& p, const QRectF& box, double radius) const {
    // Aqua: the focus glow at 75% and 9px at 55%; under the pointer the gel's 3px edge in a 16px glow.
    if (const SkinDropGlow g = skinDropGlow(); skinTraits().hasGlassChrome && g.ring.isValid()) {
      paintShadow(p, box, radius, g.halo, over ? 3.0 : 2.0, over ? 0.0 : 0.75, over ? 16 : 9, over ? 1.0 : 0.55);
      if (over) paintShadow(p, box, radius, g.ring, 3.0, 1.0, 0, 0);
      return;
    }
    const QColor accent = dragAccent(target);
    if (skinTraits().hasNeonTiles) {   // retrowave tiles.css: a lit ring in a 16px glow spread 2; over it, a white core in a 4px ring, glow 28px spread 6
      if (!over) {
        paintShadow(p, box.adjusted(-2, -2, 2, 2), radius + 2, accent, 0.0, 0.0, 16, 0.8);
        return paintShadow(p, box, radius, accent, 2.0, 1.0, 0, 0);
      }
      paintShadow(p, box.adjusted(-6, -6, 6, 6), radius + 6, accent, 0.0, 0.0, 28, 0.9);
      paintShadow(p, box, radius, accent, 4.0, 1.0, 0, 0);
      return paintShadow(p, box, radius, Qt::white, 2.0, 1.0, 0, 0);
    }
    // vice tiles.css: pink at 60% in a 10px haze at 45%; over it, a 3px pink ring in an 18px glow
    if (const QColor pink = skinLook().ink(SkinLookStrategy::Ink::DROP_GLOW, skinDark()); pink.isValid()) {
      return over ? paintShadow(p, box, radius, pink, 3.0, 1.0, 18, 1.0) : paintShadow(p, box, radius, pink, 2.0, 0.6, 10, 0.45);
    }
  }

  void markDropTarget(QWidget* target, bool on, bool over) {
    if (!target) return;
    if (target->property(DROP_TARGET_PROPERTY).toBool() != on) {   // a skin's tile burns lit while it is a target
      target->setProperty(DROP_TARGET_PROPERTY, on ? QVariant(true) : QVariant());
      target->update();
    }
    if (!on) {
      delete glows().take(target).data();
      return;
    }
    QPointer<DropGlow>& glow = glows()[target];
    if (!glow) {
      glow = new DropGlow(target);
      QObject::connect(target, &QObject::destroyed, glow, [target] { delete glows().take(target).data(); });
    }
    glow->setOver(over);
    glow->track();
    if (glow->isAnimated()) glowTicker()->start();
  }

  void clearDropTargets() {
    const QHash<const QWidget*, QPointer<DropGlow>> lit = glows();
    for (auto it = lit.begin(); it != lit.end(); ++it) {
      // A glow its window already took names a target that may be gone as well.
      if (it.value()) markDropTarget(const_cast<QWidget*>(it.key()), false);
      else glows().remove(it.key());
    }
  }

}  // namespace stencil::support
