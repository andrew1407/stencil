#pragma once
// The feelstencil skin's table (common/config/feelstencil.json over the qrc) and the pure rules over it: the tile colour
// a pick lays every button in and the ink on it, the picture's tiles on a w×h image, STENCIL LIVE's lines and the orb
// mark. Twin of browser/js/ui/feelstencil/rules.js and logo.js.
#include "../skin/skinTable.hpp"

#include <QColor>
#include <QRectF>
#include <QString>
#include <QStringList>
#include <QVector>

namespace stencil::support {

  struct FlTile { double rect[4] = {0, 0, 0, 0}; QString label; bool dark = false, focus = false; };
  struct FlWordLine { QString text; double centerYShare = 0; };

  struct FeelStencilConfig {
    int sceneVersion = 1;
    int width = 1024, height = 768;
    ColorStops ground;
    QString tile[2], dark;
    QStringList pivots;
    double pivotYShare = 0;
    QVector<FlTile> tiles;
    double orbX = 0.5, orbY = 0.5, orbR = 0.04;
    QString caption;
    double captionY = 0.8;
    QVector<FlWordLine> lines;
    double cellShare = 0;
    WordGlyphs word;     // webcore's glyphs with the word's own
    WordStyle wordStyle;
    QString logoInner;   // %1 the S's ink
    QString offToast, projectName, imageName;
  };

  const FeelStencilConfig& feelStencilConfig();

  inline constexpr char FL_DEFAULT_TILE[] = "#16a34a";
  // The colour every tile is laid in: the accent's own, lower-cased; empty for junk.
  QString flTileHex(const QString& hex);
  // WCAG relative luminance of '#rrggbb'.
  double flLuminance(const QColor& c);
  // The type and pictograms on a tile: white until white falls under 2.2:1 on it, then the dark ink.
  QColor flTileInk(const QString& hex);
  // The picture's tiles in px on a w×h image.
  struct FlTileRect { QRectF rect; QString label; bool dark = false, focus = false; };
  QVector<FlTileRect> flTileRects(int w, int h);
  // STENCIL over LIVE as closed, filled lines inside the picture's panel, every line at one cell size.
  QVector<WordLine> feelStencilWordLines(int w, int h);
  // The orb's S in the tile colour, or the dark ink where it melts into the silver (logo.js markInk).
  QString feelStencilLogoArt(const QString& art, const QString& accent);
  QString feelStencilLogoSvg(const QColor& accent);

}  // namespace stencil::support
