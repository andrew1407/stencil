#pragma once
// The destiny skin's icons: every glyph redrawn as a silver emblem of blades, diamonds and crescents (runes/) — each
// part a heavy dark outline under a silver sheen (common/config/destiny.json `icons`), dark cuts over it — on the
// line-art's 24 grid, so the motion hooks keep their origins. Twin of browser/js/ui/destiny/icons.js; the stops are
// baked (Qt's SVG reads no var()) and the inner paths carry no dash, as tiles.css's .ds-rune rule has it.
#include <QIcon>
#include <QImage>
#include <QPixmap>
#include <QString>
#include <QStringList>

namespace stencil::support {

  // A tile's state re-colours the sheen's three stops (--ds-g1..3); empty keeps the table's.
  struct DestinySheen { QString g1, g2, g3; };
  // tiles.css: an unlit slot's emblem is pewter, not silver.
  inline const DestinySheen DESTINY_PEWTER{QStringLiteral("#8d9189"), QStringLiteral("#6f736b"), QStringLiteral("#50544d")};

  bool hasDestinyIcon(const QString& name);
  QStringList destinyIconNames();
  // The emblem's inner art with its gradient `id` (browser destinyIconArt); empty for an unknown name.
  QString destinyIconArt(const QString& name, const QString& id, const DestinySheen& stops = {});
  // A complete <svg> document on the 24 grid, or empty for an unknown name (the iconSet hook).
  QString destinyIconSvg(const QString& name, const DestinySheen& stops = {});
  // A destiny document, posed or not, with its silver sheen swapped for the pewter (tiles.css :disabled .ic).
  QString destinyPewterSvg(const QString& doc);
  // The emblem as a raster, `scale` device pixels a 1/16 of its side; null for an unknown name.
  QImage destinyIconImage(const QString& name, int scale);
  // The emblem posed `ms` into its hover motion (iconMotion.json, its draw-ons forged), drawn fresh each frame.
  QImage destinyPosedImage(const QString& name, double ms, int scale);
  // The emblem at `size` logical px with `gap` px of slack after it, under tiles.css's .ic drop (0 1px 1px black 70%).
  QPixmap destinyIconPixmap(const QString& name, int size, qreal dpr, int gap, const DestinySheen& stops);
  // Every mode and state: silver at rest, hovered and chosen, pewter disabled. False for a name the table lacks.
  bool addDestinyIconStates(QIcon* icon, const QString& name, int size, qreal dpr, int gap);

}  // namespace stencil::support
