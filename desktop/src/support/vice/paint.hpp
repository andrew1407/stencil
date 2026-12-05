#pragma once
// The shapes the vice skin's stylesheets draw that QSS cannot (browser css/vice/ground.css, tiles.css, windows.css):
// the speckled grey card under its veil, the pause menu's trapezoid, a window's oblique black rim, a legend tile and
// the slanted green bar a chosen or hovered thing becomes. Pure painting over tokens.hpp.
#include "camo.hpp"
#include "inks.hpp"

#include <QImage>
#include <QPainterPath>
#include <QRectF>
#include <QString>

class QPainter;

namespace stencil::support {

  // tokens.css --vc-cut-t, --vc-cut-b, --vc-lean-l, --vc-lean-r (px): the trapezoid's top drop, foot rise and side leans.
  inline constexpr double VC_CUT_T = 10, VC_CUT_B = 30, VC_LEAN_L = 16, VC_LEAN_R = 9;
  // The camo tile under a veil (the card's --vc-veil, a window's --vc-veil-deep), built once a process.
  const QImage& viceCardTile(bool deep);
  // That tile as a PNG in the cache, for a QSS url(): written once a process, whatever an older build left there.
  QString viceCardImagePath(bool deep);
  // The slanted bar (--vc-slant) in `fill`, a pink rim traced inside it when `ring` is valid: a stretchable PNG path.
  QString viceBarImagePath(const QColor& fill, const QColor& ring = QColor());

  // ground.css: the toolbar's trapezoid drops to the right, the points panel's to the left.
  QPainterPath viceCardPath(const QRectF& box, bool dropsRight);
  void paintViceCard(QPainter& p, const QPainterPath& shape);
  // windows.css --vc-frame: the four black wedges round `box`.
  void paintViceRim(QPainter& p, const QRectF& box);

  struct ViceTileState {
    bool hover = false, active = false, disabled = false, primary = false, danger = false;
    bool whole = false;   // a drag's target: the bar unclipped to the whole tile (tiles.css .icon-drop-target clip-path: none)
  };
  // tiles.css: a rounded deep-blue tile in a black rim on its 2px drop; under the pointer the slanted green bar,
  // chosen the bar in a pink ring; dead the dimmed plate; a primary green, a danger the danger red.
  void paintViceTile(QPainter& p, const QRectF& r, const ViceTileState& s, const ViceTokens& t);
  // windows.css .ctx-check: a pink 1px rim on a 1px black drop; ticked, filled pink with the dark accent tick
  // (theme.css --accent-tick on a light accent, as --vc-pink always is).
  void paintViceCheckBox(QPainter& p, const QRectF& box, bool on);

}  // namespace stencil::support
