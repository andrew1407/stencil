// The feelstencil skin against the browser's (support/feelstencil/*): the table, the picture's tiles, STENCIL LIVE and
// the orb mark hashed from browser js/ui/feelstencil/rules.js and logo.js; the tile's ink, the tokens, the studio's
// breathing light, the lifted tile, the pictograms worn under the look, the overlay and its logoStage row.
#include "../../../src/support/feelstencil/config.hpp"
#include "../../../src/support/feelstencil/frames.hpp"
#include "../../../src/support/feelstencil/glyphs.hpp"
#include "../../../src/support/feelstencil/picture.hpp"
#include "../../../src/support/feelstencil/inks.hpp"
#include "../../../src/support/feelstencil/lift.hpp"
#include "../../../src/support/feelstencil/sheet.hpp"
#include "../../../src/support/feelstencil/studio.hpp"
#include "../../../src/support/destiny/runes/shapes.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/skin/skinDefaults.hpp"
#include "../../../src/support/skin/SkinLookStrategy.hpp"
#include "../../../src/support/menu/menuDangerRow.hpp"
#include "iconSet.hpp"
#include "logoStageRules.hpp"
#include "skinPrefs.hpp"

#include <QApplication>
#include <QCryptographicHash>
#include <QEvent>
#include <QMenu>
#include <QPainter>
#include <QRegularExpression>
#include <QToolButton>
#include <cstdio>

#include "../../support/check.hpp"
#include "../logo/hoveredMark.hpp"

using namespace stencil::support;
using stencil::support::runes::num;

namespace {
  // node over browser js/ui/feelstencil/ (the scratch gold script): each list as JS prints it, joined.
  constexpr char WORD_SHA[] = "3bb549b819bace23d069345c711737835a94ae9d3da6f5a2314bcc81a5452357";
  constexpr char TILES_SHA[] = "1c777308f4420bab80bd20dbc831e8a8e7cd5d2ace844d4f45d76a0f80b3c046";
  constexpr char LOGO_GRASS_SHA[] = "0952a48079215b67442ad9cb30cbbc79a611fc48debd2d1a9fb908f94c48d2bf";
  constexpr char LOGO_WHITE_SHA[] = "6f12aafeabc28ebca2d6519e56d88e2e97dfaf0c7378afcef5554673c0477974";

  QByteArray sha(const QString& s) { return QCryptographicHash::hash(s.toUtf8(), QCryptographicHash::Sha256).toHex(); }
  bool pinned(const char* what, const QByteArray& got, const char* want) {
    if (got != want) std::printf("       %s: %s\n", what, got.constData());
    return got == want;
  }
  QString lines(const QVector<WordLine>& ls) {
    QStringList out;
    for (const WordLine& l : ls) {
      QStringList pts;
      for (const QPointF& p : l.points) pts << num(p.x()) + ',' + num(p.y());
      out << pts.join(' ') + '|' + l.color + '|' + l.fillColor + '|' + num(l.thickness);
    }
    return out.join(';');
  }
  QString tiles() {
    QStringList out;
    for (const FlTileRect& t : flTileRects(1024, 768))
      out << QStringList{num(t.rect.x()), num(t.rect.y()), num(t.rect.width()), num(t.rect.height()), t.label,
                         t.dark ? "true" : "false", t.focus ? "true" : "false"}.join(',');
    return out.join(';');
  }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);

  std::printf("the table and the picture:\n");
  {
    const FeelStencilConfig& c = feelStencilConfig();
    check(c.sceneVersion == 4 && c.width == 1024 && c.height == 768 && c.projectName == "FeelStencil" && c.offToast.startsWith("FeelStencil off"),
          "the picture's version and size, the strings");
    const SkinLook& look = skinLook(Skin::FEELSTENCIL);
    check(look.motionMode == "transition" && look.drawing == QString("transition") && look.accent == "grass" && look.theme == "light",
          "the word stores Grass, Transition motion, Transition drawing and the light face");
    check(pinned("tiles", sha(tiles()), TILES_SHA), "the picture's tiles placed as rules.js places them");
    check(feelStencilWordLines(1024, 768).size() == 11 && pinned("word", sha(lines(feelStencilWordLines(1024, 768))), WORD_SHA),
          "STENCIL over LIVE, every line at one cell size, the V's half cells kept");
    check(pinned("logo", sha(feelStencilLogoArt(c.logoInner, "#16a34a")), LOGO_GRASS_SHA) &&
              pinned("logo white", sha(feelStencilLogoArt(c.logoInner, "#ffffff")), LOGO_WHITE_SHA),
          "the orb's S in the tile colour, the dark ink where it would melt");
    QStringList inks;
    for (const char* hex : {"#16a34a", "#ffffff", "#facc15", "#84cc16", "#2563eb", "#f97316"}) inks << flTileInk(hex).name();
    check(inks.join(',') == "#ffffff,#1a1a1a,#1a1a1a,#1a1a1a,#ffffff,#ffffff", "white on a tile until it falls under 2.2:1");
    check(flTileHex(" #16A34A ") == "#16a34a" && flTileHex("green").isEmpty(), "the tile colour: the accent's hex, junk none");
    const QImage pic = paintFeelStencilImage();
    check(pic.size() == QSize(1024, 768) && pic.pixelColor(512, 4).lightness() < pic.pixelColor(40, 500).lightness() &&
              pic.pixelColor(150, 400).green() > pic.pixelColor(150, 400).red() + 40, "the picture: a grey studio, its tiles green");
  }

  std::printf("the tokens and the light:\n");
  {
    const QColor grass = stencil::gui::accentPrimary(QStringLiteral("grass"));
    const FlTokens light = feelStencilTokens(grass, false), dark = feelStencilTokens(grass, true);
    check(light.tileHot.lightness() > light.tileHi.lightness() && light.tileHi.lightness() > light.tileBase.lightness() &&
              light.tileBase.lightness() > light.tileLo.lightness() && light.tileBase.green() > light.tileBase.red(),
          "the tile at four lightnesses in the accent's green");
    check(light.ink == QColor("#1d1d1d") && dark.ink == QColor("#f0f0f0") && dark.tileBase.lightness() < light.tileBase.lightness(),
          "dark ink on the light face, white on the dark; the dark tile a touch deeper");
    check(flBreath(0) == 0 && std::abs(flBreath(FL_BREATHE_MS / 2) - 1) < 1e-9 && flBreath(FL_BREATHE_MS) == 0, "the floor breathes every 9 s");
    QImage a(240, 160, QImage::Format_ARGB32_Premultiplied), b(240, 160, QImage::Format_ARGB32_Premultiplied);
    {
      QPainter p(&a);
      paintFeelStencilSky(p, a.rect(), a.rect(), light, 0);
      QPainter q(&b);
      paintFeelStencilSky(q, b.rect(), b.rect(), light, 7000);
    }
    check(a.pixelColor(120, 80).alpha() == 255 && a != b && a.pixelColor(120, 4).lightness() < a.pixelColor(120, 90).lightness(),
          "the studio paints whole, its ceiling dark; the light moves with the clock");
  }

  std::printf("worn:\n");
  {
    setSkin(Skin::FEELSTENCIL);
    applyFeelStencilLook(true);
    check(!skinLook().iconSvg("gear").startsWith("<svg") && skinLook().iconSvg("gear").contains("currentColor") &&
              skinLook().iconSvg("crop").contains("stroke-linecap=\"square\""), "flat currentColor pictograms, square-cut line-art");
    check(feelStencilSolidNames().size() == 15 && feelStencilIconArt("nosuch", "#000000").isEmpty(), "fifteen solids");
    const QImage tool = skinLook().toolIcon("crop", false, 18, 2.0).pixmap(QSize(18, 18), 2.0).toImage();
    int white = 0;
    for (int y = 0; y < tool.height(); ++y)
      for (int x = 0; x < tool.width(); ++x) white += qAlpha(tool.pixel(x, y)) > 200 && qGray(tool.pixel(x, y)) > 240;
    check(white > 0, "a toolbar pictogram in the tile's white");
    const QString overlay = feelStencilOverlay(false, QStringLiteral("grass"));
    check(!overlay.isEmpty() && !overlay.contains(QRegularExpression("%[A-Z0-9_]+%")), "the overlay's every token is filled");
    check(buildFeelStencilStylesheet(false, QStringLiteral("grass")).endsWith(overlay), "…and lies over the app sheet");
    check(skinTraits().hasSquareCorners && skinTraits().isLogoStill && !skinTraits().hasChatTail && !skinLook().captionLook().upper &&
              skinLook().captionLook().lower, "square, still, tail-less; captions thin and lower-case");
    check(skinTraits().markBreathMs == 2200 && skinTraits().markRiseMs == 200 && hoveredMarkLight(0) >= 0 &&
              hoveredMarkLight(1) > hoveredMarkLight(0) + 20, "hovered, the orb breathes the hot tile's light over fl-orb's 2.2s");
    QWidget window;
    window.resize(200, 120);
    auto* tile = new QToolButton(&window);
    tile->setGeometry(20, 20, 34, 34);
    window.show();
    FeelStencilFrames* frames = feelStencilFrames();
    check(frames && FeelStencilLift::isSmallTile(tile) && FeelStencilLift::isTile(tile), "a 34px toolbar button is a small tile");
    QEvent enter(QEvent::Enter);
    QCoreApplication::sendEvent(tile, &enter);
    check(frames->liftCount() == 1 && frames->liftOf(&window)->hot() == tile, "hovered, its window's lift takes it");
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(tile, &leave);
    check(!frames->liftOf(&window)->hot() && frames->liftCount() == 1, "left, the lift lets go; one layer a window");
    {   // windows.css .is-danger:not(:hover): Remove rests red; under the pointer its words are the tile's white
      QMenu menu;
      QAction* remove = menu.addAction(QStringLiteral("Remove"));
      const QColor ink = skinLook().dangerRowLook().ink;
      markDangerRow(menu, remove, QColor("#dc2626"));
      check(menu.styleSheet().contains("item:default{font-weight:normal;color:" + ink.name()) &&
                menu.styleSheet().contains("item:default:selected{color:#ffffff;}"), "Remove rests red, hovered white");
    }
    applyFeelStencilLook(false);
    setSkin(Skin::DEFAULT);
    check(!feelStencilFrames() && window.findChildren<FeelStencilLift*>().isEmpty(), "off, the filter and its lift layers are gone");
  }

  std::printf("the row:\n");
  {
    check(resolveShow("grass", MotionMode::TRANSITION, false, "transition") == "feelStencil", "grass, Transition, Transition-drawn and light");
    check(resolveShow("grass", MotionMode::TRANSITION, true, "transition") != "feelStencil" &&
              resolveShow("grass", MotionMode::WATER, false, "transition") != "feelStencil", "anything less is not the skin");
    check(resolveShow("green", MotionMode::TRANSITION, false, "transition") == "makeItSmall", "Green is the shrink show");
    check(showByName("feelStencil") && showByName("feelStencil")->effect == StageEffect::FEELSTENCIL && isSkinEffect(StageEffect::FEELSTENCIL) &&
              !showHasCloud("feelStencil", nullptr), "a typed word that opens no stage");
  }

  return failures ? 1 : 0;
}
