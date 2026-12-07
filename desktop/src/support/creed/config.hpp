#pragma once
// The creed skin's table (common/config/creed.json over the qrc): the page's rising mote sheet, the picture's sky,
// haze, sea, horizon glow and bokeh, the page's sea of light (`field`), the word's lettering, the crest mark and the
// strings. Twin of browser/js/ui/creed/rules.js CREED and logo.js.
#include "../skin/skinTable.hpp"

#include <QColor>
#include <QString>
#include <QStringList>
#include <QVector>

namespace stencil::support {

  // A seamless sheet of soft discs in its `tile` px square.
  struct CrSheet { int tile = 880, count = 0, seed = 0; double r[2] = {0, 0}, alpha[2] = {0, 0}, blur = 0; };
  // Seeded soft discs: haze sized by a share of the height, bokeh in px.
  struct CrScatter { int count = 0, seed = 0; double size[2] = {0, 0}, alpha[2] = {0, 0}, yShare[2] = {0, 0}; QColor color; };
  struct CrSea {
    int count = 0, seed = 0;
    double depth[2] = {1, 30}, spread = 16, size[2] = {0, 0}, alpha[2] = {0, 0}, glow = 1, glowAlpha = 0;
    ColorStops colors;
  };
  struct CrGlow { QColor color; double heightShare = 0, alpha = 0, lineAlpha = 0; };
  struct CreedImage {
    int width = 1024, height = 768;
    ColorStops sky;
    double horizonShare = 0.47;
    CrScatter haze, bokeh;
    CrSea sea;
    CrGlow glow;
  };
  struct CrWave { double amp = 0, kx = 0, kz = 0, hz = 0; };
  // The page's sea of light (browser field.js FIELD): units are its world's, px only where named.
  struct CreedField {
    int count = 0, seed = 0, sprites = 6;
    double spread = 70, depth[2] = {1.6, 140}, eye = 3, horizonShare = 0.47, focalShare = 0.95, speed = 1.6, drift = 0.12;
    double slab = 1.6, size[2] = {0, 0}, alpha[2] = {0, 0}, fadeFar = 0.3, fadeNear = 0.1, softPx = 5, softAlpha = 0.45;
    double dprMax = 1.5;
    QVector<CrWave> waves;
    double swellPx = 0, swellLength = 1, swellHz = 0, bobPx = 0, bobHz = 0;
    ColorStops colors;
  };

  struct CreedConfig {
    int sceneVersion = 1;
    QColor moteColor;
    CrSheet drift;
    CreedImage image;
    CreedField field;
    WordStyle word;
    QStringList crest;   // the crest's three shapes, path data
    QString logoInner;   // %1 the glow's accent, %2 the crest's paths
    QString offToast, projectName, imageName;
  };

  // Parsed once from :/config/creed.json.
  const CreedConfig& creedConfig();
  // The crest as <path> elements (browser logo.js CREST_PATHS).
  QString creedCrestPaths();
  // The mark's art in `accent` (browser logo.js creedLogoArt; an invalid accent takes the blue preset).
  QString creedLogoArt(const QString& art, const QColor& accent);
  QString creedLogoSvg(const QColor& accent);
  // The word as closed, locked, filled lines across the top of a w×h image, in pale gold.
  QVector<WordLine> creedWordLines(int w, int h);

}  // namespace stencil::support
