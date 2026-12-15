#include "ThemeSwapOverlay.hpp"
#include "../genie/GenieGhost.hpp"   // genie::OPEN_MS, genie::outline
#include "../genie/neonFrame.hpp"
#include "../genie/neonPaint.hpp"
#include "../vsync/FramePulse.hpp"
#include "../vsync/GroundBeat.hpp"   // GroundBeat::isInForce
#include "../vsync/OpaquePaint.hpp"

#include <utility>

namespace stencil::gui {

  // nullptr when there is nothing worth animating — callers then just restyle. `origin`
  // (host coords) is the control that was used; null/off-window falls back to the centre.
  ThemeSwapOverlay* ThemeSwapOverlay::capture(QWidget* host, QPoint origin) {
    if (!host || !host->isVisible() || host->width() < 2 || host->height() < 2) return nullptr;
    const QPixmap snap = host->grab();
    if (snap.isNull()) return nullptr;
    auto* fx = new ThemeSwapOverlay(host, snap);
    if (host->rect().contains(origin)) fx->origin = origin;
    return fx;
  }


  // Call AFTER the restyle, so the new palette is what shows through.
  void ThemeSwapOverlay::start() {
    if (support::motionReduced()) { deleteLater(); return; }
    land();
    setGeometry(parentWidget()->rect());
    // The restyle has run; its relayouts are flushed so the photograph is the window as it now stands.
    QCoreApplication::sendPostedEvents(nullptr, QEvent::PolishRequest);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    // A moving ground (a skin's sea or wave) shows live through the hole: a photograph of it froze it for the wipe (user
    // report). Elsewhere the new look is photographed once, so Qt paints nothing under the cover each frame.
    if (!support::GroundBeat::isInForce()) fresh = parentWidget()->grab();
    else parentWidget()->update();   // nothing photographs it now: the new look's ground paints, and so joins the beat
    setOpaque(!fresh.isNull());
    raise();
    show();
    const QPointF c = origin.x() >= 0 ? QPointF(origin) : QRectF(rect()).center();
    // Off-centre origins need a bigger radius, or the far corner never gets repainted.
    full = std::hypot(std::max(c.x(), width() - c.x()),
                       std::max(c.y(), height() - c.y()));
    // The overlay outlives the snapshot by the wake so the last motes get their whole life.
    const int total = wipeMs() + (dust ? dustLifeMs() : 0);
    // A plain clock stepped once per display refresh (support/vsync); the wipe and the dust both read it.
    clock.start();
    const double scale = support::motionScale();
    auto* tick = new support::FrameTicker(this, [this, total, scale] {
      timeMs = std::min(double(total), clock.nsecsElapsed() / 1e6 / scale);
      if (timeMs >= wipeMs() && !fresh.isNull()) { fresh = QPixmap(); setOpaque(false); }
      if (fresh.isNull() && !dust && timeMs < wipeMs()) {
        const QRegion hole = holeAt(timeMs / wipeMs(), origin.x() >= 0 ? origin : rect().center());
        veiled = window();
        support::GroundBeat::reveal(veiled, hole.translated(mapTo(veiled, QPoint(0, 0))));
        // Neon's light spans the window, so it repaints whole; a sky ticking between its frames
        // would repaint it again over the sky's rect, so the sky stays veiled to the hole too.
        update(shape == Shape::NEON ? QRegion(rect()) : hole.xored(shownHole));
        shownHole = hole;
      } else {
        if (veiled) support::GroundBeat::unveil(std::exchange(veiled, nullptr));
        // The WHOLE overlay repaints each frame: widgets UNDERNEATH repaint after the restyle and would
        // surface through a ring-only repaint. A clipped pixmap blit is cheap; a per-frame PATH clip is not.
        update();
      }
      if (timeMs >= total) deleteLater();
    });
    // Neon repaints the whole window a frame, yet stays on every beat: held to half rate, each frame came a third
    // beat late (paint plus its flush outran two), 25 ms apart against 16 at full rate.
    if (shape == Shape::NEON) {
      neonLook = std::make_shared<const support::genie::NeonLook>(
          support::genie::neonLook(support::particleAccent(), 10.0, support::isParticleDark()));
      neonBuffers = std::make_shared<support::genie::light::Buffers>();
    }
    tick->start();
  }

  void ThemeSwapOverlay::paintEvent(QPaintEvent*) {
    if (snap.isNull()) return;
    QPainter p(this);
    // The hole is a QRegion, not a QPainterPath: path clipping is rasterised per frame
    // over the whole window and stuttered; region clipping is spans. Antialiasing off.
    const QPoint c = origin.x() >= 0 ? origin : rect().center();
    if (timeMs < wipeMs()) {
      const QRegion hole = holeAt(std::min(1.0, timeMs / wipeMs()), c);
      if (!fresh.isNull()) {
        p.setClipRegion(hole);
        p.drawPixmap(0, 0, fresh);
      }
      p.setClipRegion(QRegion(rect()).subtracted(hole));
      p.drawPixmap(0, 0, snap);
      if (shape == Shape::NEON) { p.setClipping(false); paintNeonFront(p, QPointF(c), timeMs / wipeMs()); }
    }
    if (!dust) return;
    // Clip inside the circle. Grains are ~5px discs blitted from the sprite cache (dustKit.hpp MoteSprites).
    p.setClipping(false);
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    DustMote mote;
    for (int i = 0; i < DUST_MOTES; i++) {
      if (!dustMoteAt(i, timeMs, QPointF(c), full, QSizeF(size()), &mote, style)) continue;
      // Painted from the departing palette by mix and hash (browser spawnSwapDust).
      const support::StyleFrame sf = support::styleFrame(style, mote.life, mote.life, mote.w, mote.len, timeMs);
      const double mix = style == support::ParticleStyle::DUST ? support::dustMix(mote.w, mote.accent) : sf.mix;
      QColor col = support::tintedStop(dustAccent, dustShade, mix, support::tintOf(mote.w), dustDark);
      col.setAlphaF(std::clamp(mote.alpha * sf.glow, 0.0, 1.0));
      sprites.draw(p, QPointF(mote.x + sf.sx, mote.y + sf.sy), mote.size / 2 * sf.scale, col,
                    support::grainShape(style, mote.w), mote.heading);
    }
    p.setOpacity(1.0);
  }

  // Opaque, Qt paints nothing under the overlay; see-through, the live window shows wherever it leaves bare.
  void ThemeSwapOverlay::setOpaque(bool on) {
    setAttribute(Qt::WA_TranslucentBackground, !on);
    support::setOpaquePaint(this, on);
    setAttribute(Qt::WA_NoSystemBackground, true);
    update();
  }

  int ThemeSwapOverlay::wipeMs() const {
    if (shape == Shape::NEON) return support::genie::windowFlightMs(true);
    return shape == Shape::GENIE ? support::genie::OPEN_MS : swapMs();
  }

  // Where the new palette shows at wipe-time `t` (0..1); a torn polygon still clips as cheap spans.
  QRegion ThemeSwapOverlay::holeAt(double t, const QPoint& c) const {
    if (shape == Shape::WIPE) return QRegion(0, 0, qRound(width() * swapEase(t)), height());
    if (shape == Shape::NEON) {   // lit from the left, or from the top when taller than wide (browser neonSwapSide)
      const double lit = support::genie::neonLit(t);
      return height() > width() ? QRegion(0, 0, width(), qRound(height() * lit)) : QRegion(0, 0, qRound(width() * lit), height());
    }
    if (shape == Shape::GENIE) {
      // A theme change pours out of the control through the nearest edge; an accent change comes down from the
      // whole top edge to the bottom. On the window flight's out-sine (browser themeSwapShape.js swapGeniePolygon).
      using support::genie::Side;
      const std::pair<double, Side> gaps[4] = {{double(c.y()), Side::UP}, {double(height() - c.y()), Side::DOWN},
                                               {double(c.x()), Side::LEFT}, {double(width() - c.x()), Side::RIGHT}};
      const Side side = fromTop ? Side::UP : std::min_element(std::begin(gaps), std::end(gaps),
                                         [](const auto& a, const auto& b) { return a.first < b.first; })->second;
      const QRectF source = fromTop ? QRectF(0.0, 0.0, width(), 1.0) : QRectF(c.x() - 12.0, c.y() - 12.0, 24.0, 24.0);
      // Out-sine for a theme change; an accent's sweep down on an in-out sine (browser themeSwapShape.js swapProgress).
      const double p = fromTop ? (1.0 + std::cos(t * TAU / 2)) / 2.0 : 1.0 - std::sin(t * TAU / 4);
      return QRegion(QPolygonF(support::genie::outline(QRectF(rect()), source, side, p)).toPolygon());
    }
    const double e = swapEase(t);
    QPolygon front;
    front.reserve(EDGE_POINTS);
    for (int k = 0; k < EDGE_POINTS; k++) {
      const double a = k * TAU / EDGE_POINTS;
      const double r = edgeRadiusAt(k, e, full, style);
      front << QPoint(qRound(c.x() + std::cos(a) * r), qRound(c.y() + std::sin(a) * r));
    }
    return QRegion(front);
  }

  // Browser twin: motion/genie/neonSwap.js paintNeonSwap — the window's Neon opening, shot from `c` (the control that
  // made the change) and lit from the left (the top when taller than wide), with no picture of its own: the new
  // palette shows through the hole behind the seam. The frame sits 4 px inside.
  void ThemeSwapOverlay::paintNeonFront(QPainter& p, const QPointF& c, double t) const {
    const QRectF win = QRectF(rect()).adjusted(4, 4, -4, -4);
    const QRectF icon(c.x() - 1, c.y() - 1, 2, 2);
    const auto side = height() > width() ? support::genie::Side::UP : support::genie::Side::LEFT;
    if (!neonBuffers || !neonLook) return;
    support::genie::paintNeon(p, QPixmap(), win, icon, side, 1.0 - std::min(1.0, t), *neonLook, *neonBuffers);
  }

  void ThemeSwapOverlay::land() {
    const support::MotionMode mode = support::motionFlow();
    shape = support::isNeonMotion() ? Shape::NEON : mode == support::MotionMode::TRANSITION ? Shape::WIPE
          : mode == support::MotionMode::SLIDE ? Shape::GENIE : Shape::RING;
    style = support::particleStyle();
    dust = dustAccent.isValid() && support::isDustAllowed();
  }

  ThemeSwapOverlay::ThemeSwapOverlay(QWidget* host,
                                     const QPixmap& snap) : QWidget(host), snap(snap) {
    setObjectName(OBJECT_NAME);   // findable without a Q_OBJECT (this class stays MOC-free)
    land();
    // Click-through: the wipe is decoration and must never eat input.
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAttribute(Qt::WA_TranslucentBackground, true);
    hide();
  }
}  // namespace stencil::gui
