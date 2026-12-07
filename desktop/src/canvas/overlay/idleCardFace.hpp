#pragma once
// The empty canvas's card as a session skin's tile (browser destiny/creed tiles.css .idle-create-btn over
// components/blankImage.css): the skin's face in its 1px rim, its glyph and its words; no dashes, lift or sweep.
#include "../../support/skin/SkinLookStrategy.hpp"

#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>

namespace stencil::gui {

  // Paints the card into `box` and returns it, the hit rect.
  inline QRectF paintFaceCard(QPainter& p, const QRectF& box, const QString& label, const QFont& font, int iconPx,
                              qreal gap, qreal padY, const support::SkinLookStrategy::IdleFace& face) {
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
    if (iconPx > 0 && !face.glyph.isNull()) p.drawImage(icon, face.glyph);
    p.setFont(font);
    p.setPen(face.ink);
    p.drawText(QRectF(box.left(), iconPx > 0 ? icon.bottom() + gap : box.top() + padY, box.width(), fm.height()),
               Qt::AlignCenter, label);
    p.restore();
    return box;
  }

}  // namespace stencil::gui
