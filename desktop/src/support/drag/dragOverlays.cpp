#include "dragOverlays.hpp"
#include "dragDust.hpp"
#include "logoStageMotion.hpp"   // headingOfState
#include "markGlow.hpp"
#include "targetCorner.hpp"
#include "motionPrefs.hpp"
#include "skinPrefs.hpp"
#include "theme.hpp"
#include "../genie/neonControl.hpp"
#include "../skin/SkinLookStrategy.hpp"
#include "../sheets/rowRadius.hpp"
#include "../vsync/FramePulse.hpp"

#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

namespace stencil::support {

  namespace {
    constexpr double GHOST_OPACITY = 0.85;   // the browser's GHOST_OPACITY (ui/drag/iconDrag.js)
    constexpr int GLOW_PAD = 18;             // px the ghost's shine stands off its face: the widest blur (18px)
    constexpr int GLOW_RADIUS = 7;
    constexpr int SHINE_BEAT_MS = 1400;      // one breath of the ghost's rim (css icon/drag.css)
    constexpr double SOURCE_OPACITY = 0.45;  // .icon-drag-source opacity; its dashed outline sits 2px off
    constexpr double VELOCITY_EASE = 0.3;    // of a beat's own speed taken into the smoothed one

    // The control as the skin paints it in place, on nothing: a grab would lay the window's ground under its corners.
    QPixmap ownFace(QWidget* w) {
      const qreal dpr = w->devicePixelRatioF();
      QPixmap pm(w->size() * dpr);
      pm.setDevicePixelRatio(dpr);
      pm.fill(Qt::transparent);
      w->render(&pm, QPoint(), QRegion(), QWidget::DrawChildren);
      return pm;
    }
  }  // namespace

  // A solid ring, then a blur whose alpha starts at half the haze's at the edge and falls off over `blur` px.
  void paintShadow(QPainter& p, const QRectF& box, double radius, QColor colour, double width, double ring,
                   double blur, double haze) {
    p.setBrush(Qt::NoBrush);
    for (int i = int(std::ceil(blur)); i >= 1; --i) {
      const double fall = 1.0 - double(i) / (blur + 1);
      colour.setAlphaF(haze * 0.5 * fall * fall);
      p.setPen(QPen(colour, 1.0));
      const QRectF r = box.adjusted(-width - i + 0.5, -width - i + 0.5, width + i - 0.5, width + i - 0.5);
      p.drawRoundedRect(r, radius + width + i, radius + width + i);
    }
    colour.setAlphaF(ring);
    p.setPen(QPen(colour, width));
    const double h = width / 2;
    p.drawRoundedRect(box.adjusted(-h, -h, h, h), radius + h, radius + h);
  }

  QColor dragAccent(const QWidget* w) {   // browser --drag-accent
    if (const QColor c = skinDragInk(false); c.isValid()) return c;
    if (skinTraits().hasPresetAccent && skinAccent().isValid()) return skinAccent();
    return w->palette().color(QPalette::Highlight);
  }

  void paintNeonTube(QPainter& p, const QRectF& box, const QColor& accent, double beat, double corner) {
    const QVector<QPointF> rim = genie::neonRim(box.adjusted(-1, -1, 1, 1), genie::Side::UP, corner);
    genie::glowLine(p, rim, accent, 0.55 + 0.45 * beat, {{22.0, 0.08}, {11.0, 0.17}, {5.0, 0.38}, {2.6, 0.9}}, 1.3);
  }

  DragLook dragLook() {
    if (isNeonMotion()) return DragLook::NEON;
    return isDustAllowed() ? DragLook::MOTES : DragLook::OUTLINE;
  }

  bool dragLookMoves() {
    return !motionReduced() && (dustOnOffscreen() || QGuiApplication::platformName() != QLatin1String("offscreen"));
  }

  double ghostShine(double ms, bool still) {
    return still ? 1.0 : 0.5 - 0.5 * std::cos(2 * M_PI * ms / SHINE_BEAT_MS);
  }

  DragGhost::DragGhost(QWidget* source, const QPoint& grab, const QPixmap& picture, bool row)
      : QWidget(source->window()), face(picture.isNull() ? ownFace(source) : picture), look(dragLook()),
        pad(GLOW_PAD), grab(grab + QPoint(pad, pad)), row(row),
        corner(row ? rowRadiusPx() : targetShape(source, GLOW_RADIUS).radius), accent(dragAccent(source)) {
    setAttribute(Qt::WA_TransparentForMouseEvents);
    // An owner's own art is a mark (browser svg.icon-drag-ghost): it shines along its drawn edge.
    if (!picture.isNull() && !row) {
      glowNear = markGlow(face, accent, 2, pad);
      glowFar = markGlow(face, accent, 7, pad);
    }
    if (picture.isNull() && !row) {   // a control lifted lights, once for the drag (wear.js lightGhost)
      lit = lightGhost(face, accent, pad);
      face = lit.face;
    }
    resize((QSizeF(face.size()) / face.devicePixelRatio()).toSize() + QSize(2 * pad, 2 * pad));
    follow(source->mapToGlobal(grab));
    born = lastBeat = FramePulse::now();
    lastAt = pos();
    if (look == DragLook::MOTES) dust = new ShardLayer(source->window(), particleStyle());
    if (dragLookMoves()) {
      ticker = new FrameTicker(this, [this] { tick(); });
      ticker->start();
    }
    show();
    raise();   // over its own shard layer
  }

  DragGhost::~DragGhost() { delete dust.data(); }

  int DragGhost::dustLive() const { return dust ? dust->live() : 0; }

  QSize DragGhost::faceSize() const { return size() - QSize(2 * pad, 2 * pad); }

  void DragGhost::follow(const QPoint& global) {
    move(parentWidget()->mapFromGlobal(global) - grab);
    raise();
  }

  void DragGhost::tick() {
    const qint64 now = FramePulse::now();
    const double dt = std::clamp(double(now - lastBeat), 1.0, 50.0);
    lastBeat = now;
    velocity += ((QPointF(pos()) - lastAt) * (1000.0 / dt) - velocity) * VELOCITY_EASE;
    lastAt = pos();
    if (dust) dust->beat(dt, QRectF(pos() + QPoint(pad, pad), faceSize()).center(), QSizeF(faceSize()),
                         headingOfState(velocity.x(), velocity.y()));
    update();
  }

  void DragGhost::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const double ms = double(FramePulse::now() - born), beat = ghostShine(ms, !ticker);
    const QRectF box = QRectF(rect()).adjusted(pad, pad, -pad, -pad);
    const bool neon = look == DragLook::NEON;
    if (!glowNear.isNull()) {
      // icon-ghost-shine-mark: the accent's 2px and 7px shadows breathing in; the face over them. Neon doubles the far one.
      p.setOpacity(GHOST_OPACITY * (0.45 + 0.55 * beat));
      p.drawPixmap(0, 0, glowNear);
      for (int i = neon ? 2 : 1; i > 0; --i) {
        p.setOpacity(GHOST_OPACITY * (neon ? 0.5 + 0.5 * beat : beat));
        p.drawPixmap(0, 0, glowFar);
      }
      p.setOpacity(GHOST_OPACITY);
      p.drawPixmap(pad, pad, face);
      return;
    }
    if (row) {   // the row as the list shows it, whole: only its corners are rounded off, as the skin rounds a row
      QPainterPath corners;
      corners.addRoundedRect(box, corner, corner);
      p.setClipPath(corners);
      p.drawPixmap(pad, pad, face);
      p.setClipping(false);
    } else {
      p.setOpacity(GHOST_OPACITY);
      p.drawPixmap(pad, pad, face);
      if (!lit.glyph.isNull()) {   // its glyph's 2px and 6px light, the hot core back over it
        p.drawPixmap(0, 0, lit.glowFar);
        p.drawPixmap(0, 0, lit.glowNear);
        p.drawPixmap(pad, pad, lit.glyph);
      }
      p.setOpacity(1.0);
    }
    if (neon) return paintNeonTube(p, box, accent, beat, corner + 1);
    // icon-ghost-shine: from a 1.5px ring at 40% and a 4px haze at 25% to 90% and 12px at 60%.
    paintShadow(p, box, corner, accent, 1.5, 0.4 + 0.5 * beat, 4 + 8 * beat, 0.25 + 0.35 * beat);
  }

  DragSourceMark::DragSourceMark(QWidget* source, const QRect& held) : QWidget(source->window()), source(source) {
    setAttribute(Qt::WA_TransparentForMouseEvents);
    const QColor page = source->parentWidget() ? source->parentWidget()->palette().color(QPalette::Window)
                                               : palette().color(QPalette::Window);
    veil = page;
    veil.setAlphaF(1.0 - SOURCE_OPACITY);
    const QColor gelEdge = skinTraits().hasGlassChrome ? skinDropGlow().ring : QColor();
    const QColor skinDash = skinDragInk(false);   // browser drag.css: --drag-accent, else --accent-2
    dash = gelEdge.isValid() ? gelEdge : skinDash.isValid() ? skinDash : gui::accentShade(dragAccent(source), page.lightnessF() < 0.5);
    const bool whole = held == QRect(source->mapToGlobal(QPoint(0, 0)), source->size());
    radius = whole ? targetShape(source, GLOW_RADIUS).radius : GLOW_RADIUS;
    setGeometry(QRect(parentWidget()->mapFromGlobal(held.topLeft()), held.size()).adjusted(-3, -3, 3, 3));
    show();
    raise();
  }

  // The control seen through at 45%, its outline dashed 2px off its edge in --accent-2.
  void DragSourceMark::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF face = QRectF(rect()).adjusted(3, 3, -3, -3);
    p.setPen(Qt::NoPen);
    p.setBrush(veil);
    p.drawRoundedRect(face, radius, radius);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(dash, 1.0, Qt::DashLine));
    p.drawRoundedRect(face.adjusted(-2.5, -2.5, 2.5, 2.5), radius + 2, radius + 2);
  }

}  // namespace stencil::support
