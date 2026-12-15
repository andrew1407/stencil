#pragma once
// The empty canvas's card as a session skin's tile (browser destiny/creed/playstencil/feelstencil tiles.css
// .idle-create-btn over components/blankImage.css): the skin's face in its 1px rim, its glyph and its words, eased
// from rest to hover on `t` as the browser transitions them; hovered, the glyph plays its motion and a light band sweeps it.
#include "../../support/skin/SkinLookStrategy.hpp"

#include <algorithm>
#include <optional>
#include <QFont>
#include <QFontMetricsF>
#include <QGradient>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>

namespace stencil::gui {

  namespace idleface {
    inline QColor lerpColor(const QColor& a, const QColor& b, double t) {
      const auto at = [t](double x, double y) { return x + (y - x) * t; };
      return QColor::fromRgbF(float(at(a.redF(), b.redF())), float(at(a.greenF(), b.greenF())), float(at(a.blueF(), b.blueF())),
                              float(at(a.alphaF(), b.alphaF())));
    }
    // The two faces' gradients stop by stop, as CSS interpolates two gradients of one shape; null where they differ.
    inline std::optional<QBrush> lerpBrush(const QBrush& a, const QBrush& b, double t) {
      if (a.style() == Qt::SolidPattern && b.style() == Qt::SolidPattern) return QBrush(lerpColor(a.color(), b.color(), t));
      const QGradient* ga = a.gradient();
      const QGradient* gb = b.gradient();
      if (!ga || !gb || ga->type() != gb->type() || ga->stops().size() != gb->stops().size()) return std::nullopt;
      const QGradientStops from = ga->stops(), to = gb->stops();
      QGradientStops stops;
      for (qsizetype i = 0; i < from.size(); ++i)
        stops.append(QGradientStop(from[i].first + (to[i].first - from[i].first) * t, lerpColor(from[i].second, to[i].second, t)));
      QBrush brush(t < 0.5 ? a : b);
      QGradient g = *brush.gradient();
      g.setStops(stops);
      return QBrush(g);
    }
    // A shadow eased in from none: offset, blur, spread and alpha times `k`.
    inline void paintShadow(QPainter& p, const QRectF& box, const support::CssShadow& s, double k) {
      if (!s.color.isValid() || k <= 0.0) return;
      QColor c = s.color;
      c.setAlphaF(s.color.alphaF() * k);
      support::paintCssShadow(p, box, {s.at * k, s.blur * k, s.spread * k, c, s.radius});
    }
    // A face's own light, faded in by `k`.
    inline void paintLight(QPainter& p, const QRectF& box, const std::function<void(QPainter&, const QRectF&)>& light, double k) {
      if (!light || k <= 0.0) return;
      p.save();
      p.setOpacity(p.opacity() * k);
      light(p, box);
      p.restore();
    }
  }  // namespace idleface

  // The hover's face, built only while the pointer is on the card: at rest the rest face is all that is drawn.
  // `glyphMs` >= 0 poses its glyph that far into its hover motion.
  inline support::SkinLookStrategy::IdleFace hotIdleFace(const support::SkinLookStrategy::IdleFace& rest, double t, int iconPx, qreal dpr,
                                                         double glyphMs) {
    return t > 0.0 ? support::skinLook().idleFace(true, iconPx, dpr, glyphMs).value_or(rest) : rest;
  }

  // Paints the card into `box` between `rest` and `hot` at `t` (0..1) and returns it, the hit rect. The glyph grows 1.12x and
  // rises 2px with the hover (animations/overlay/hovers.css .idle-create-icon); `sweep` >= 0 is the light band's crossing.
  inline QRectF paintFaceCard(QPainter& p, const QRectF& box, const QString& label, const QFont& font, int iconPx, qreal gap,
                              qreal padY, const support::SkinLookStrategy::IdleFace& rest,
                              const support::SkinLookStrategy::IdleFace& hot, double t, double sweep) {
    t = std::clamp(t, 0.0, 1.0);
    const QFontMetricsF fm(font);
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    idleface::paintShadow(p, box, rest.shadow, 1.0 - t);
    idleface::paintShadow(p, box, hot.shadow, t);
    const qreal radius = rest.radius + (hot.radius - rest.radius) * t;
    QPainterPath body;
    body.addRoundedRect(box.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
    if (const auto fill = idleface::lerpBrush(rest.fill, hot.fill, t)) {
      p.fillPath(body, *fill);
    } else {
      p.fillPath(body, rest.fill);
      p.setOpacity(t);
      p.fillPath(body, hot.fill);
      p.setOpacity(1.0);
    }
    const qreal rimPx = rest.rimPx + (hot.rimPx - rest.rimPx) * t;
    p.setPen(QPen(idleface::lerpColor(rest.rim, hot.rim, t), rimPx));
    p.setBrush(Qt::NoBrush);
    if (rimPx == 1) {
      p.drawPath(body);
    } else {   // a wider tube keeps its outer edge on the box
      QPainterPath rim;
      rim.addRoundedRect(box.adjusted(rimPx / 2, rimPx / 2, -rimPx / 2, -rimPx / 2), radius, radius);
      p.drawPath(rim);
    }
    idleface::paintLight(p, box, rest.light, 1.0 - t);
    idleface::paintLight(p, box, hot.light, t);
    const QRectF icon(box.center().x() - iconPx / 2.0, box.top() + padY, iconPx, iconPx);
    if (iconPx > 0) {
      const double grow = 1.0 + 0.12 * t;
      p.save();
      p.translate(icon.center().x(), icon.center().y() - 2.0 * t);
      p.scale(grow, grow);
      const QRectF at(-iconPx / 2.0, -iconPx / 2.0, iconPx, iconPx);
      if (!rest.glyph.isNull() && t < 1.0) p.drawImage(at, rest.glyph);
      if (!hot.glyph.isNull() && t > 0.0) { p.setOpacity(t); p.drawImage(at, hot.glyph); }   // over the rest one, never dimmed
      p.restore();
    }
    const QRectF words(box.left(), iconPx > 0 ? icon.bottom() + gap : box.top() + padY, box.width(), fm.height());
    if (const auto& glow = t < 0.5 ? rest.wordsGlow : hot.wordsGlow) glow(p, words, label, font);
    p.setFont(font);
    p.setPen(idleface::lerpColor(rest.ink, hot.ink, t));
    p.drawText(words, Qt::AlignCenter, label);
    if (sweep >= 0) {   // layout/shimmer.css ui-shimmer: a 115deg band of white at 55% crossing from -135% to 135%
      const double w = box.width(), x = box.left() - 1.35 * w + sweep * 2.7 * w;
      QLinearGradient band(x, box.top(), x + w * 0.9, box.bottom());
      band.setColorAt(0.38, QColor(255, 255, 255, 0));
      band.setColorAt(0.50, QColor(255, 255, 255, 140));
      band.setColorAt(0.62, QColor(255, 255, 255, 0));
      p.setClipPath(body);
      p.fillRect(box, band);
    }
    p.restore();
    return box;
  }

}  // namespace stencil::gui
