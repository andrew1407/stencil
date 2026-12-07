#pragma once
// The destiny skin's table (common/config/destiny.json over the qrc): the picture's embers, fire triangle and halo,
// the word's lettering, the mark, the emblems' paint and the strings. Twin of browser/js/ui/destiny/rules.js DESTINY
// and logo.js.
#include "../skin/skinTable.hpp"

#include <QColor>
#include <QString>
#include <QVector>

namespace stencil::support {

  // A scatter of embers: how many, its seed, and each one's length, width and alpha ranges, coloured along `colors`.
  struct DsEmberSpec {
    int count = 0, seed = 0;
    double length[2] = {0, 0}, width[2] = {0, 0}, alpha[2] = {0, 0};
    ColorStops colors;
  };
  struct DsBurst : DsEmberSpec {
    double cxShare = 0.5, cyShare = 0.5, rShare = 0.4, innerShare = 0.1, swirl = 0, jitter = 0, glow = 1, glowAlpha = 0;
  };
  struct DsSigil {
    double rShare = 0.25, bandShare = 0.2, dropShare = 0, rimWidth = 1, glowShare = 0;
    QColor rim, glow;
    ColorStops fill;   // its stops top to bottom, as [hex, at]
    DsEmberSpec swirl;
  };
  struct DsHalo { double rShare = 0.4, alpha = 1; ColorStops colors; };

  struct DestinyImage {
    int width = 1024, height = 768;
    QColor background;
    DsBurst burst;
    DsSigil sigil;
    DsHalo halo;
  };

  // How an emblem is painted: each part outlined `rim` wide in `ink`, filled in the `sheen` top to bottom, cut `cut` wide.
  struct DsRuneLook { double rim = 1.6, cut = 0.85; QString ink; ColorStops sheen; };

  struct DestinyConfig {
    int sceneVersion = 1;
    DestinyImage image;
    WordStyle word;
    QString logoInner;   // the mark on the 64 grid; %1 is the accent the orb and the inner diamond take
    DsRuneLook icons;
    QString offToast, projectName, imageName;
  };

  // Parsed once from :/config/destiny.json.
  const DestinyConfig& destinyConfig();
  // The mark's art in `accent` (browser logo.js destinyLogoArt; an invalid accent takes the crimson preset).
  QString destinyLogoArt(const QString& art, const QColor& accent);
  // The mark as a whole <svg> document (browser logo.js destinyFavicon).
  QString destinyLogoSvg(const QColor& accent);
  // The word as closed, locked, filled lines across the top of a w×h image, in red with a dark rim.
  QVector<WordLine> destinyWordLines(int w, int h);

}  // namespace stencil::support
