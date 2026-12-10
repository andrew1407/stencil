#pragma once
// What sits on a feelstencil tile (browser css/feelstencil/tiles.css, js/ui/feelstencil/rules.js tileInk and toggle.js
// --fl-on-tile-shadow): its pictogram in the tile's ink (white, dark on a pale pick; white on a danger tile; the dead
// ink on a dead one), the cut kept, and its words over the ink's shadow. A tile off the toolbar wears its own icon
// re-inked until the skin turns off, when the icon it had is given back.
#include "../cssShadow/textRun.hpp"

#include <QHash>
#include <QIcon>
#include <QImage>
#include <QPointer>

class QAbstractButton;

namespace stencil::support {

  // A danger key (tiles.css button.danger): the red tile, its ink white.
  bool isFeelStencilDangerTile(const QWidget* w);
  // --fl-on-tile-shadow: 0 1px 1px rgba(0,0,0,.3) under white ink, 0 1px 0 rgba(255,255,255,.45) under dark.
  QVector<TextShadow> feelStencilOnTileShadow();
  // …under a live tile's words; none on a dead tile or off one.
  QVector<TextShadow> feelStencilWordShadow(const QWidget* w);
  // Every inked pixel `ink` or the `cut`, coverage and the blend between the two kept.
  QImage flReinked(const QImage& glyph, const QColor& ink, const QColor& cut);
  // A one-ink pictogram (its cut aside), not a picture, a swatch or a mark of several colours.
  bool flIsOneInk(const QImage& glyph, const QColor& cut);

  class FeelStencilTileGlyphs {
   public:
    FeelStencilTileGlyphs() = default;
    FeelStencilTileGlyphs(const FeelStencilTileGlyphs&) = delete;
    FeelStencilTileGlyphs& operator=(const FeelStencilTileGlyphs&) = delete;
    ~FeelStencilTileGlyphs();

    // Before a tile paints: its icon re-inked, once per icon it is given.
    void wear(QAbstractButton* b);
    int wornCount() const { return int(worn.size()); }

   private:
    struct Worn { QPointer<QAbstractButton> button; QIcon original; qint64 wornKey = 0; };
    QHash<QAbstractButton*, Worn> worn;
  };

}  // namespace stencil::support
