#pragma once
// What the session skins' sheets share (each skin's sheet.cpp): the overlay read once and filled, the app sheet under it,
// a colour in a sheet's spelling, the accent a sheet is built for, a base token's alias among a skin's own tokens, and a
// Palette or tokens kept per face.
#include "../skinPrefs.hpp"
#include "../aqua/still.hpp"
#include "../theme/theme.hpp"
#include "../sheets/artCache.hpp"
#include "../sheets/rowRadius.hpp"
#include "../sheets/skinSelectors.hpp"

#include <QColor>
#include <QHash>
#include <QImage>
#include <QPainter>
#include <QString>

#include <cstring>
#include <utility>

namespace stencil::support {

  // contextMenu.css .ctx-arrow: the chevron-right line-art (9,6 15,12 9,18 on 24, stroke 2) at 12px, at 55% of `ink`.
  inline QString subMenuArrowPath(const QColor& ink) {
    return cachedArt("sub-arrow-" + ink.name(QColor::HexArgb).mid(1), [ink](int scale) {
      QImage img(12 * scale, 12 * scale, QImage::Format_ARGB32_Premultiplied);
      img.fill(Qt::transparent);
      QPainter p(&img);
      p.setRenderHint(QPainter::Antialiasing);
      p.scale(scale * 0.5, scale * 0.5);
      QColor c = ink;
      c.setAlphaF(c.alphaF() * 0.55);
      p.setPen(QPen(c, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      const QPointF pts[3] = {{9, 6}, {15, 12}, {9, 18}};
      p.drawPolyline(pts, 3);
      return img;
    });
  }

  // A combo's caret (fields.qss down-arrow), 9px in `colour`: by path, the only way to a shape in a QSS sub-control.
  inline QString caretImagePath(const QColor& colour) {
    return cachedArt("app-caret-" + colour.name(QColor::HexRgb).mid(1), [colour](int scale) {
      const int px = 9 * scale;
      QImage img(px, px, QImage::Format_ARGB32_Premultiplied);
      img.fill(Qt::transparent);
      QPainter p(&img);
      p.setRenderHint(QPainter::Antialiasing);
      p.setPen(QPen(colour, 1.5 * scale, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      const qreal m = 1.5 * scale, mid = px / 2.0;
      p.drawPolyline(QPolygonF({QPointF(m, mid - m / 1.5), QPointF(mid, px - m * 1.6), QPointF(px - m, mid - m / 1.5)}));
      p.end();
      return img;
    });
  }

  // A check box's tick (M3.4 8.4 L6.5 11.4 L12.6 4.6 on 16, stroke 1.8, round) at 13px in `ink`.
  inline QString checkTickPath(const QColor& ink) {
    return cachedArt("tick-" + ink.name(QColor::HexArgb).mid(1), [ink](int scale) {
      QImage img(13 * scale, 13 * scale, QImage::Format_ARGB32_Premultiplied);
      img.fill(Qt::transparent);
      QPainter p(&img);
      p.setRenderHint(QPainter::Antialiasing);
      p.scale(scale * 13.0 / 16, scale * 13.0 / 16);
      p.setPen(QPen(ink, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      const QPointF pts[3] = {{3.4, 8.4}, {6.5, 11.4}, {12.6, 4.6}};
      p.drawPolyline(pts, 3);
      return img;
    });
  }

  // resources/qss/<sheet>/ in stylesheetPieces' order, read once, `values` and the shared selector lists filled in.
  inline QString skinOverlay(const char* sheet, QHash<QString, QString> values) {
    static QHash<QString, QString> read;
    auto tpl = read.constFind(QLatin1String(sheet));
    if (tpl == read.constEnd()) tpl = read.insert(QLatin1String(sheet), stencil::gui::readStylesheet(QLatin1String(sheet)));
    values.insert(skinSelectorTokens());
    values.insert(QStringLiteral("%ROW_RADIUS%"), rowRadiusCss(skinNamed(QLatin1String(sheet)).value_or(Skin::DEFAULT)));
    return stencil::gui::fillStylesheetTokens(*tpl, values);
  }

  // The app sheet without its hover fills, which would cover the painted tiles (the overlay states each hover itself),
  // under `overlay`; the accent is the skin's first, as the overlay's tokens read it.
  inline QString hoverlessSkinStylesheet(bool dark, const QString& accentKey, QString (*overlay)(bool, const QString&)) {
    setSkinAccent(stencil::gui::accentPrimary(accentKey));
    return withoutHover(stencil::gui::buildStylesheet(dark, accentKey)) + overlay(dark, accentKey);
  }

  inline QString skinRgba(const QColor& c) {
    return QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alphaF(), 0, 'f', 3);
  }

  // `accentKey`'s primary; '' = the session's accent, the default where none is set yet.
  inline QColor skinAccentOr(const QString& accentKey) {
    return accentKey.isEmpty() ? (skinAccent().isValid() ? skinAccent() : QColor(stencil::gui::DEFAULT_ACCENT_HEX))
                               : stencil::gui::accentPrimary(accentKey);
  }

  // The member of `t` the table names for `css`; invalid for a token the skin leaves alone.
  template <typename Tokens, std::size_t N>
  QColor skinAlias(const std::pair<const char*, QColor Tokens::*> (&aliases)[N], const Tokens& t, const char* css) {
    for (const auto& [name, member] : aliases)
      if (std::strcmp(name, css) == 0) return t.*member;
    return QColor();
  }

  // A skin's value per face (its Palette, its tokens), built again only when the accent key it was built for changes.
  template <typename T, typename Key>
  struct FaceKept {
    T kept[2];
    Key keys[2] = {};
    bool built[2] = {false, false};

    template <typename Build>
    const T& of(bool dark, const Key& key, Build build) {
      const int face = dark ? 1 : 0;
      if (!built[face] || keys[face] != key) {
        kept[face] = build();
        keys[face] = key;
        built[face] = true;
      }
      return kept[face];
    }
  };
  using FacePalettes = FaceKept<stencil::gui::Palette, QRgb>;

}  // namespace stencil::support
