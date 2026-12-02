#pragma once
// The retrowave skin's table (common/config/retrowave.json over the qrc): the picture's scene, the word's
// lettering, the mark, the icon tube and the strings. Twin of browser/js/ui/retrowave/rules.js RETROWAVE.
#include "../skin/skinTable.hpp"

#include <QColor>
#include <QPointF>
#include <QString>
#include <QVector>
#include <utility>

namespace stencil::support {

  using RwStops = QVector<std::pair<QColor, double>>;

  struct RwRidges { QColor fill, edge, wire; QVector<QVector<QPointF>> ridges; };   // [x, y] shares
  struct RwPalm { double xShare = 0, yShare = 0, hShare = 0, lean = 0; };

  struct RetrowaveImage {
    int width = 1024, height = 768;
    double horizonShare = 0.56;
    RwStops sky, floor;
    int starCount = 0, starSeed = 0, sparkles = 0;
    QColor starColor;
    double starMaxShare = 0.5;
    double sunCx = 0.5, sunCy = 0.37, sunR = 0.17, sunGlowShare = 0.1;
    RwStops sunStops;
    QColor sunGlow;
    int sunBands = 0;
    double bandFromShare = 0, bandMinShare = 0, bandMaxShare = 0;
    RwRidges mountains, hills;
    QColor palmColor;
    int fronds = 7;
    double frondShare = 0.045;
    QVector<RwPalm> palms;
    QColor triColor, triGlow;
    QVector<QVector<QPointF>> triangles;
    QColor gridColor, gridCenter, gridGlow, horizon;
    int centerRays = 2, rows = 14, cols = 26;
    double lineWidth = 1.8, glowWidth = 6;
  };

  struct RetrowaveConfig {
    int sceneVersion = 1;
    RetrowaveImage image;
    WordStyle word;
    QString logoInner;   // the mark on the 64 grid; %1 is the accent
    double haloWidth = 5, haloAlpha = 0.32, tubeWidth = 2.1, coreWidth = 0.75, coreAlpha = 0.85;
    QString offToast, projectName, imageName;
  };

  // Parsed once from :/config/retrowave.json.
  const RetrowaveConfig& retrowaveConfig();
  // The mark as a whole <svg> document, its sky's violet in `accent` (browser logo.js retrowaveFavicon).
  QString retrowaveLogoSvg(const QColor& accent);

}  // namespace stencil::support
