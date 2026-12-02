// The retrowave skin against the browser's (support/retrowave/*): the neon trio each accent lights, computed by
// css/retrowave/tokens.css's formulas over the CSS Color 4 OKLab matrices in node; the picture's geometry and the
// word, printed from browser js/ui/retrowave/rules.js; the icon tube, the mark and the overlay with no token unfilled.
#include "../../../src/support/retrowave/icons.hpp"
#include "../../../src/support/retrowave/scene.hpp"
#include "../../../src/support/retrowave/geometry.hpp"
#include "../../../src/support/retrowave/sheet.hpp"
#include "../../../src/support/retrowave/tokens.hpp"
#include "../../../src/support/skin/skinDefaults.hpp"
#include "skinPrefs.hpp"

#include <QApplication>
#include <QRegularExpression>
#include <cmath>
#include <cstdio>

#include "../../support/check.hpp"

using namespace stencil::support;

namespace {
  bool near(double a, double b) { return std::abs(a - b) < 0.011; }
  bool nearPt(const QPointF& p, double x, double y) { return near(p.x(), x) && near(p.y(), y); }
  // One 8-bit step either way: the browser converts through XYZ, this port through the direct OKLab matrices.
  bool sameColor(const QColor& c, const char* hex) {
    const QColor want(hex);
    return std::abs(c.red() - want.red()) <= 1 && std::abs(c.green() - want.green()) <= 1 && std::abs(c.blue() - want.blue()) <= 1;
  }
  struct Trio { const char* accent; bool dark; const char* a; const char* b; const char* d; const char* inkLine; };
  // node: tokens.css --rw-a/--rw-b/--rw-d/--rw-ink-line, clipped to sRGB.
  constexpr Trio TRIOS[] = {
      {"#7c3aed", true, "#ab4cff", "#9502ff", "#d8a6ff", "#28154f"}, {"#7c3aed", false, "#8400ff", "#7900ff", "#7c3aed", "#28154f"},
      {"#ea580c", true, "#ff4200", "#ff2800", "#ff9c60", "#480800"}, {"#ea580c", false, "#e80000", "#ca0000", "#ea580c", "#480800"},
      {"#ffffff", true, "#f2f2f2", "#709afb", "#b6ffff", "#460322"}, {"#ffffff", false, "#636363", "#3b5eb2", "#37a1b8", "#460322"},
      {"#000000", true, "#d1d1d1", "#537bd9", "#85ddf3", "#460322"}, {"#000000", false, "#2e2e2e", "#173485", "#00657b", "#460322"},
      {"#123456", true, "#70bfff", "#3383d2", "#abd2fc", "#002352"}, {"#123456", false, "#001e9a", "#002ea8", "#385b7f", "#002352"},
      {"#64748b", true, "#91c6ff", "#4f81c8", "#bdcfe9", "#002153"}, {"#64748b", false, "#3e6fb5", "#3263a7", "#64748b", "#002153"},
  };
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);

  std::printf("the tokens:\n");
  {
    bool all = true;
    for (const Trio& t : TRIOS) {
      const RetrowaveTokens k = retrowaveTokens(QColor(t.accent), t.dark);
      const bool ok = sameColor(k.a, t.a) && sameColor(k.b, t.b) && sameColor(k.d, t.d) && sameColor(k.inkLine, t.inkLine);
      if (!ok) std::printf("       %s %s: %s %s %s %s\n", t.accent, t.dark ? "dark" : "light", qPrintable(k.a.name()),
                           qPrintable(k.b.name()), qPrintable(k.d.name()), qPrintable(k.inkLine.name()));
      all = all && ok;
    }
    check(all, "every accent's trio on both faces matches the browser's formulas (greys take ice blue and lilac)");
    const RetrowaveTokens dark = retrowaveTokens(QColor("#7c3aed"), true), light = retrowaveTokens(QColor("#7c3aed"), false);
    check(dark.night.name() == "#0a0220" && light.night.name() == "#f3eefd" && dark.ink.name() == "#f4ecff", "the two faces");
    check(dark.glowBase == 1 && light.glowBase == 0.55, "the day face halves the glow's reach");
    check(std::abs(dark.haze.alphaF() - 0.6) < 0.01 && std::abs(dark.grid.alphaF() - 0.14) < 0.01, "the haze and the grid are translucent");
    // Chrome mixes the neon unclipped (its blue past 1) and paints the tile #1e0c48; a clipped mix gave #1e0c40.
    check(dark.tile.name() == "#1e0c48", "the tile is the night tinted 12% toward the true neon, as the browser paints it");
  }

  std::printf("the look and the table:\n");
  {
    const SkinLook& look = stencil::support::skinLook(Skin::RETROWAVE);
    check(look.motionMode == "neon" && look.drawing && *look.drawing == "neon" && look.accent == "violet" && look.theme == "dark",
          "the word sets Neon, Neon drawing, Violet and the dark face");
    const RetrowaveConfig& c = retrowaveConfig();
    check(c.sceneVersion >= 2 && c.projectName == "retrowave" && c.imageName == "retrowave.png" && !c.offToast.isEmpty(), "the strings");
    check(c.image.width == 1024 && c.image.height == 768 && c.image.palms.size() == 4, "the picture's table");
  }

  std::printf("the picture's geometry (browser rules.js):\n");
  {
    const double w = 1024, h = 768;
    check(near(rwHorizonY(h), 430.08), "the horizon");
    const QVector<RwStar> stars = rwStars(w, h);
    check(stars.size() == 190 && near(stars[0].x, 823.79) && near(stars[0].y, 310.03) && near(stars[0].r, 0.93) &&
              near(stars[0].alpha, 0.62) && near(stars[7].x, 948.5) && near(stars.last().y, 295.35), "the seeded stars");
    const RwSun sun = rwSun(w, h);
    check(near(sun.cx, 512) && near(sun.cy, 284.16) && near(sun.r, 130.56), "the sun");
    const QVector<RwBand> bands = rwSunBands(w, h);
    check(near(bands[0].y, 255.35) && near(bands[0].h, 3.07) && near(bands.last().y, 397.76) && near(bands.last().h, 15.36), "the slits");
    const RetrowaveImage& m = retrowaveConfig().image;
    const RwWire far = rwRidgeWire(m.mountains.ridges[0], w, h);
    check(far.wires.size() == 55 && nearPt(far.wires[3].first, 0, 399.36) && nearPt(far.wires[3].second, 25.6, 430.08) &&
              near(far.base, 430.08), "the far ridge's wireframe stands on the horizon");
    const RwWire hill = rwRidgeWire(m.hills.ridges[1], w, h);
    check(near(hill.base, 506.88) && hill.wires.size() == 17, "the near hill's base and struts");
    const RwPalmShape palm = rwPalm(m.palms[2], w, h);
    check(nearPt(palm.crown, 880.64, 353.28) && nearPt(palm.leaves[3][4], 880.64, 349.18) && nearPt(palm.trunk[3], 872.96, 391.68) &&
              palm.leaves.size() == 7, "a palm's crown, trunk and fronds");
    const RwFloor floor = rwFloor(w, h);
    int centers = 0;
    for (const RwRay& r : floor.rays) centers += r.center ? 1 : 0;
    check(near(floor.ys[0], 431.8) && near(floor.ys[5], 492.15) && near(floor.ys.last(), 768) && near(floor.rays[4].x1, -551.38) &&
              !floor.rays[4].center && centers == 3, "the floor's rows, rays and cyan middle");
    check(nearPt(rwTriangles(w, h)[1][2], 1003.52, 330.24), "the edge triangles");
    const QVector<WordLine> word = retrowaveWordLines(1024, 768);
    check(word.size() == 7 && nearPt(word[0].points[0], 204.8, 46.41) && nearPt(word[6].points.last(), 753.84, 137.91) &&
              word[6].fillColor == "#f472f6" && word[0].color == "#ffffff", "STENCIL in neon, above the sun");
    const QImage once = paintRetrowaveImage(), twice = paintRetrowaveImage();
    check(once.size() == QSize(1024, 768) && once == twice, "the picture paints the same every time");
    const QColor floorPx(once.pixel(40, 450)), sunPx(once.pixel(512, 200));
    std::printf("       floor %s, sun %s\n", qPrintable(floorPx.name()), qPrintable(sunPx.name()));
    if (const QByteArray dir = qgetenv("STENCIL_GUI_SHOTS"); !dir.isEmpty()) once.save(QString::fromLocal8Bit(dir) + "/retrowave-picture.png");
    check(floorPx.lightness() < 0x50 && sunPx.red() > 0xc0, "night floor, a bright sun");
  }

  std::printf("the icons, the mark and the sheet:\n");
  {
    const QString art = retrowaveIconMarkup(QStringLiteral("image"), true, QColor("#28154f"));
    check(art.count(QStringLiteral("stroke=\"currentColor\"")) == 2 && art.contains("stroke=\"#ffffff\"") && art.contains("opacity=\"0.32\""),
          "a glyph is a halo and a tube in its own colour over a white core");
    const QString day = retrowaveIconMarkup(QStringLiteral("image"), false, QColor("#28154f"));
    check(day.count(QStringLiteral("stroke=\"currentColor\"")) == 1 && day.contains("stroke=\"#28154f\" stroke-width=\"3.6\""),
          "by day the halo is the dark rim");
    check(retrowaveIconMarkup(QStringLiteral("no-such-icon"), true, QColor()).isEmpty(), "an unknown glyph has none");
    const QString mic = retrowaveIconMarkup(QStringLiteral("mic"), true, QColor());
    check(!mic.contains("stroke-width=\"2\"") || mic.count("stroke-width") >= 3, "a path's own width rides each layer");
    const QString logo = retrowaveLogoSvg(QColor("#ff8800"));
    check(logo.startsWith("<svg") && logo.contains("#ff8800") && !logo.contains("%1"), "the mark wears the accent");
    static const QRegularExpression orphan(QStringLiteral("%[A-Z0-9_]+%"));
    for (const bool dark : {false, true}) {
      const QString overlay = retrowaveOverlay(dark, QStringLiteral("violet"));
      check(!overlay.isEmpty() && !orphan.match(overlay).hasMatch(), dark ? "the dark overlay fills every token" : "the light overlay fills every token");
    }
    setSkinAccent(QColor("#7c3aed"));
    check(retrowaveToken("--bg-keywords", true) == retrowaveTokens(QColor("#7c3aed"), true).deep &&
              retrowaveToken("--settings-label", true) == retrowaveTokens(QColor("#7c3aed"), true).ink &&
              !retrowaveToken("--accent", true).isValid(),
          "every base token tokens.css re-points reads the skin's, any other is left alone");
    check(retrowavePalette(true).bgPage.name() == "#0a0220" && retrowavePalette(false).textMain.name() == "#24123f", "the palette per face");
  }
  return failures ? 1 : 0;
}
