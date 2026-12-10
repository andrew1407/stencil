#pragma once
// The playstencil skin's table (common/config/playstencil.json over the qrc): the pale pick's bounds, the page's wave of
// ribbons and sparkles, the picture's sky, the word's lettering, the tile mark and the strings. Twin of
// browser/js/ui/playstencil/rules.js PLAYSTENCIL and logo.js.
#include "../skin/skinTable.hpp"

#include <QColor>
#include <QString>
#include <QVector>

namespace stencil::support {

  // One term of a ribbon's centre line: `amp` of the height, `k` cycles across, `hz` cycles a second, `phase` radians.
  struct PsWave { double amp = 0, k = 0, hz = 0, phase = 0; };
  struct PsRibbon {
    int strands = 0;
    double yShare = 0.5, alpha = 0, width = 1;
    QVector<PsWave> waves;
    double spreadShare[2] = {0, 0};
    PsWave spread;                                  // its amp unused
    double twistK = 0, twistHz = 0, twistTurns = 0;
    double glowWidthShare = 0, glowAlpha = 0;
  };
  struct PsSparkles { int count = 0, seed = 0; double r[2] = {0, 0}, alpha[2] = {0, 0}, hz[2] = {0, 0}, spreadShare = 0, drift = 0; };
  struct PsWaveSpec { int steps = 120; double dprMax = 1.5; QVector<PsRibbon> ribbons; PsSparkles sparkles; };

  struct PlayStencilConfig {
    int sceneVersion = 1;
    int paleFloor = 200, paleSpread = 40;
    PsWaveSpec wave;
    int width = 1024, height = 768;
    double imageT = 0;
    ColorStops sky;
    WordGlyphs word;
    WordStyle wordStyle;
    QString logoInner;   // %1 the tile's wash, %2 the ink
    QString offToast, projectName, imageName;
  };

  // Parsed once from :/config/playstencil.json.
  const PlayStencilConfig& playStencilConfig();
  // The ground a pick lays the page on: the accent's own, lower-cased; empty for junk (browser rules.js groundHex).
  QString psGroundHex(const QString& hex);
  // White or a near-white: every channel at the floor or more, all close together (rules.js isPale).
  bool psIsPale(const QString& hex);
  // The mark's art in `accent`: the tile washed in its ground, the ink grey on a pale one (logo.js playStencilLogoArt).
  QString playStencilLogoArt(const QString& art, const QString& accent);
  QString playStencilLogoSvg(const QColor& accent);
  // PLAY STENCIL as closed, filled lines across the top of a w×h image, in white; the space draws nothing.
  QVector<WordLine> playStencilWordLines(int w, int h);

}  // namespace stencil::support
