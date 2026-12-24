#pragma once
// A check or a radio as one picture, for what QSS cannot draw: a round at an odd size, and a disabled box faded in one
// piece as the browser's opacity fades it (css/components/controls.css), its fill never showing through its mark.
#include "artCache.hpp"
#include "../theme/theme.hpp"

#include <QBrush>
#include <QColor>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QString>

#include <algorithm>
#include <functional>
#include <initializer_list>
#include <utility>

namespace stencil::support {

  // controls.css: the box and the radio, their border included (px), and :disabled's opacity.
  constexpr int BOX_SIDE_PX = 15;
  constexpr double DEAD_OPACITY = 0.5;

  // Drawn over a `side` px box, in px from its corner.
  using BoxMark = std::function<void(QPainter&)>;

  struct BoxLook {
    QColor rim;            // invalid = none
    QBrush fill;
    double corner = 0;     // half the side = a radio
    BoxMark mark = {};
    double side = BOX_SIDE_PX;
  };

  // `key` names everything the look holds: the picture is kept under it.
  inline QString boxArtPath(const QString& key, const BoxLook& look, double opacity) {
    return cachedArt("box-" + key + QString::number(qRound(opacity * 100)), [look, opacity](int scale) {
      const int px = qRound(look.side * scale);
      QImage whole(px, px, QImage::Format_ARGB32_Premultiplied);
      whole.fill(Qt::transparent);
      {
        QPainter p(&whole);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        p.scale(scale, scale);
        const QRectF box(0, 0, look.side, look.side);
        QPainterPath shape;
        shape.addRoundedRect(box, look.corner, look.corner);
        p.fillPath(shape, look.fill);
        if (look.rim.isValid()) {
          p.setPen(QPen(look.rim, 1));
          p.setBrush(Qt::NoBrush);
          const double r = std::max(0.0, look.corner - 0.5);
          p.drawRoundedRect(box.adjusted(0.5, 0.5, -0.5, -0.5), r, r);
        }
        if (look.mark) look.mark(p);
      }
      QImage img(whole.size(), whole.format());
      img.fill(Qt::transparent);
      QPainter p(&img);
      p.setOpacity(opacity);
      p.drawImage(0, 0, whole);
      p.end();
      return img;
    });
  }

  // A tick of three points on 16, `stroke` wide, drawn `px` wide at (at, at).
  inline void paintTick(QPainter& p, const QColor& ink, const QPointF (&pts)[3], double stroke, double at, double px) {
    p.save();
    p.translate(at, at);
    p.scale(px / 16, px / 16);
    p.setPen(QPen(ink, stroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPolyline(pts, 3);
    p.restore();
  }
  // The skins' tick (checks.css url): 13px inside the box's border.
  inline void paintSkinTick(QPainter& p, const QColor& ink) { paintTick(p, ink, {{3.4, 8.4}, {6.5, 11.4}, {12.6, 4.6}}, 1.8, 0, 13); }
  // The theme's own (theme.css --accent-tick, 12px); the half pixel of centring is rounded as Chromium does.
  inline void paintBoxTick(QPainter& p, const QColor& ink) { paintTick(p, ink, {{3.5, 8.5}, {6.4, 11.4}, {12.5, 4.5}}, 2.4, 1, 12); }

  inline QString tickPath(const char* key, const QColor& ink, void (*paint)(QPainter&, const QColor&)) {
    return cachedArtPath(QLatin1String(key) + ink.name(QColor::HexArgb).mid(1), QSize(13, 13), [ink, paint](QPainter& p) { paint(p, ink); });
  }
  inline QString checkTickPath(const QColor& ink) { return tickPath("tick-", ink, &paintSkinTick); }
  inline QString boxTickPath(const QColor& ink) { return tickPath("box-tick-", ink, &paintBoxTick); }

  // A radio's middle: `stops` in px from the centre of a `side` px box.
  inline QBrush radial(double side, std::initializer_list<std::pair<double, QColor>> stops) {
    QRadialGradient g(QPointF(side / 2, side / 2), side / 2);
    for (const auto& [px, c] : stops) g.setColorAt(px / (side / 2), c);
    return g;
  }

  // The theme's box or radio (controls.css): `ink` invalid = off, the ring alone.
  inline QString boxFacePath(bool isRadio, const QColor& accent, const QColor& ink, double opacity) {
    BoxLook look{accent, ink.isValid() ? QBrush(accent) : QBrush(Qt::NoBrush), isRadio ? BOX_SIDE_PX / 2.0 : 3.0};
    if (ink.isValid()) {
      look.rim = QColor();
      QColor clear = ink;
      clear.setAlpha(0);
      if (isRadio) look.mark = [ink, clear](QPainter& p) { p.fillRect(QRectF(0, 0, BOX_SIDE_PX, BOX_SIDE_PX), radial(BOX_SIDE_PX, {{0, ink}, {2.6, ink}, {3.1, clear}, {BOX_SIDE_PX / 2.0, clear}})); };
      else look.mark = [ink](QPainter& p) { p.translate(1, 1); paintBoxTick(p, ink); };
    }
    return boxArtPath((isRadio ? "radio-" : "face-") + accent.name().mid(1) + (ink.isValid() ? ink.name().mid(1) : QStringLiteral("off")), look, opacity);
  }

  // The 16px mark (`check`, `radio-dot`) that vice and destiny fill the box with, in the ink `accent` takes.
  inline QString wideMarkPath(const char* mark, const QColor& accent) {
    const bool darkInk = stencil::gui::accentNeedsDarkGlyph(accent);
    return QStringLiteral(":/icons/%1%2.png").arg(QLatin1String(mark), QLatin1String(darkInk ? "-dark" : ""));
  }

}  // namespace stencil::support
