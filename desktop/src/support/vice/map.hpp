#pragma once
// The vice skin's table (common/config/vice.json over the qrc): the map picture, the word's lettering over webcore.json's
// glyphs, the mark and the strings. Twin of browser/js/ui/vice/rules.js, image.js and logo.js.
#include "../skin/skinTable.hpp"

#include <QColor>
#include <QImage>
#include <QString>
#include <QVector>

namespace stencil::support {

  struct ViceConfig {
    int sceneVersion = 1;
    int width = 720, height = 1018;
    QString src;          // the map under common/ (its qrc alias is :/vice/map.jpg)
    QColor sea;           // the plain page where the map cannot be read
    WordStyle word;
    QString logoInner;    // the mark on the 64 grid; %1 is the accent the S takes
    QString offToast, projectName, imageName;
  };

  // Parsed once from :/config/vice.json.
  const ViceConfig& viceConfig();
  // The mark's art in `accent` (browser logo.js viceLogoArt; an invalid accent takes the pink preset).
  QString viceLogoArt(const QString& art, const QColor& accent);
  // The mark as a whole <svg> document (browser logo.js viceFavicon).
  QString viceLogoSvg(const QColor& accent);
  // The word as closed, locked, filled lines across the top of a w×h image (browser rules.js wordLines).
  QVector<WordLine> viceWordLines(int w, int h);
  // The canvas picture: the map at the table's size, or its plain sea where it cannot be read (browser image.js).
  QImage paintViceImage();
  QImage paintViceSea();

}  // namespace stencil::support
