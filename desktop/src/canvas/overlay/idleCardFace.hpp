#pragma once
// The empty canvas's card as a session skin's tile (browser destiny/creed tiles.css .idle-create-btn over
// components/blankImage.css): the skin's face in its rim, its glyph and its words; hovered, the face turns at once, its
// rim and glow ease in over the card's 0.2s, the glyph grows 1.12x and rises 2px in its motion, a light band sweeps it.
#include "../../support/skin/SkinLookStrategy.hpp"

#include <QFont>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <optional>

namespace stencil::gui {

  // The face standing at hover blend `t`: fill, ink and glyph the pointer's state, the rim and glow eased between the two.
  inline std::optional<support::SkinLookStrategy::IdleFace> easedIdleFace(bool hover, double t, int iconPx, qreal dpr, double glyphMs) {
    const support::SkinLookStrategy& look = support::skinLook();
    auto face = look.idleFace(hover, iconPx, dpr, glyphMs);
    const auto rest = look.idleFace(false, iconPx, dpr, -1), hot = look.idleFace(true, iconPx, dpr, -1);
    if (!face || !rest || !hot) return face;
    const auto mix = [t](const QColor& a, const QColor& b) {
      return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
                              a.blueF() + (b.blueF() - a.blueF()) * t, a.alphaF() + (b.alphaF() - a.alphaF()) * t);
    };
    face->rim = mix(rest->rim, hot->rim);
    face->glow = hot->glow;
    if (face->glow.isValid()) face->glow.setAlphaF(hot->glow.alphaF() * t);
    return face;
  }

  // Paints the card into `box` and returns it, the hit rect.
  inline QRectF paintFaceCard(QPainter& p, const QRectF& box, const QString& label, const QFont& font, int iconPx,
                              qreal gap, qreal padY, const support::SkinLookStrategy::IdleFace& face, double t, double sweep) {
    const QFontMetricsF fm(font);
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath body;
    body.addRoundedRect(box.adjusted(0.5, 0.5, -0.5, -0.5), face.radius, face.radius);
    if (face.glow.isValid())   // box-shadow 0 0 9px: rings fading out from the rim
      for (int i = 9; i >= 1; --i) {
        QColor c = face.glow;
        c.setAlphaF(face.glow.alphaF() * 0.22 * (1.0 - i / 10.0));
        p.setPen(QPen(c, 2));
        p.drawRoundedRect(box.adjusted(-i, -i, i, i), face.radius + i, face.radius + i);
      }
    p.fillPath(body, face.fill);
    p.setPen(QPen(face.rim, 1));
    p.setBrush(Qt::NoBrush);
    p.drawPath(body);
    const QRectF icon(box.center().x() - iconPx / 2.0, box.top() + padY, iconPx, iconPx);
    if (iconPx > 0 && !face.glyph.isNull()) {   // .idle-create-icon:hover scale(1.12) translateY(-2px), about its centre
      p.save();
      p.setRenderHint(QPainter::SmoothPixmapTransform);
      p.translate(icon.center());
      p.scale(1 + 0.12 * t, 1 + 0.12 * t);
      p.translate(0, -2.0 * t);
      p.drawImage(QRectF(-icon.width() / 2, -icon.height() / 2, icon.width(), icon.height()), face.glyph);
      p.restore();
    }
    p.setFont(font);
    p.setPen(face.ink);
    p.drawText(QRectF(box.left(), iconPx > 0 ? icon.bottom() + gap : box.top() + padY, box.width(), fm.height()),
               Qt::AlignCenter, label);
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
