// The playstencil skin against the browser's (support/playstencil/*): the table, the ribbons' strands, the sparkles and
// the word hashed from browser js/ui/playstencil/rules.js; the tile mark, the pale pick, the tokens, the sky's wave
// cache, the glyphs worn under the look, the overlay and its logoStage row.
#include "../../../src/support/playstencil/config.hpp"
#include "../../../src/support/playstencil/glyphs.hpp"
#include "../../../src/support/playstencil/icons.hpp"
#include "../../../src/support/playstencil/inks.hpp"
#include "../../../src/support/playstencil/rules.hpp"
#include "../../../src/support/playstencil/sheet.hpp"
#include "../../../src/support/playstencil/sky.hpp"
#include "../../../src/support/playstencil/wave.hpp"
#include "../../../src/support/destiny/runes/shapes.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/skin/skinDefaults.hpp"
#include "../../../src/support/skin/SkinLookStrategy.hpp"
#include "iconSet.hpp"
#include "logoStageRules.hpp"
#include "skinPrefs.hpp"

#include <QApplication>
#include <QCryptographicHash>
#include <QPainter>
#include <QRegularExpression>
#include <cstdio>

#include "../../support/check.hpp"
#include "../logo/hoveredMark.hpp"

using namespace stencil::support;
using stencil::support::runes::num;

namespace {
  // node over browser js/ui/playstencil/ (the scratch gold script): each list's numbers as JS prints them
  // (a sparkle's radius to 2 places), joined.
  constexpr char STRANDS_SHA[] = "8471f24c1a29ad5118ee32e7ccf7ff6fe1eb41a188e2bd811f1f576adb13d75e";
  constexpr char SPARKLES_SHA[] = "982931fc9698fb286f16d39680cdb6202d7d31c76832dfaf8f2c5bdda4b3a88e";
  constexpr char WORD_SHA[] = "f3499ceb47012cc0f1f9b467fc049b73435404711931328341e46456a2d4c9bc";
  constexpr char LOGO_BLUE_SHA[] = "33cb8f01db616725e12bf2732ca19ac73c05894212b45fbbecbe13f807bddfda";
  constexpr char LOGO_WHITE_SHA[] = "57a691d6bd33c2683bf02574bee6d69056f6dd411e8c74b82db0f2b935fadd71";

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
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);

  std::printf("the table and the picture:\n");
  {
    const PlayStencilConfig& c = playStencilConfig();
    check(c.width == 1024 && c.height == 768 && c.projectName.contains("Stencil") && c.offToast.startsWith("PlayStencil off"),
          "the picture's size and the strings");
    const SkinLook& look = skinLook(Skin::PLAYSTENCIL);
    check(look.motionMode == "transition" && look.drawing == QString("transition") && look.accent == "blue" && look.theme == "light",
          "the word stores Blue, Transition motion, Transition drawing and the light face");
    QStringList strands;
    for (const PsRibbon& r : c.wave.ribbons)
      for (int i = 0; i < r.strands; ++i) {
        QStringList pts;
        for (const QPointF& p : psStrandPoints(r, i, 3.5, 1280, 800, c.wave.steps)) pts << num(p.x()) + ',' + num(p.y());
        strands << pts.join(' ');
      }
    check(pinned("strands", sha(strands.join(';')), STRANDS_SHA), "every ribbon's strands posed as rules.js poses them");
    const QVector<PsSparkleSeed> seeds = psSparkleSeeds(c.wave.sparkles);
    QStringList sparkles;
    for (const double t : {0.0, 2.25, 41.5})
      for (const PsSparkleSeed& s : seeds) {
        const PsSparkle p = psSparkleAt(s, t, 1280, 800, c.wave.sparkles, c.wave.ribbons.value(0));
        sparkles << QStringList{num(p.x), num(p.y), num(p.r), num(p.alpha)}.join(',');
      }
    check(seeds.size() == 70 && pinned("sparkles", sha(sparkles.join(';')), SPARKLES_SHA), "the sparkles, seeded, sliding and twinkling");
    check(playStencilWordLines(1024, 768).size() == 11 && pinned("word", sha(lines(playStencilWordLines(1024, 768))), WORD_SHA),
          "PLAY STENCIL's lines, the space drawing nothing");
    check(pinned("logo", sha(playStencilLogoArt(c.logoInner, "#2563eb")), LOGO_BLUE_SHA) &&
              pinned("logo pale", sha(playStencilLogoArt(c.logoInner, "#ffffff")), LOGO_WHITE_SHA),
          "the tile mark in its ground, grey ink on a pale one");
    check(psIsPale("#ffffff") && psIsPale("#f4f4f5") && !psIsPale("#2563eb") && psIsPale("#d1d5db") && !psIsPale("junk"), "the pale pick");
    const QImage pic = paintPlayStencilImage();
    check(pic.size() == QSize(1024, 768) && pic.pixelColor(512, 4).blue() > pic.pixelColor(512, 4).red(), "the picture: a blue sky");
  }

  std::printf("the tokens:\n");
  {
    const QColor blue = stencil::gui::accentPrimary(QStringLiteral("blue"));
    const PsTokens light = playStencilTokens(blue, false, false), dark = playStencilTokens(blue, false, true);
    check(light.hi.lightness() > light.mid.lightness() && light.mid.lightness() > light.lo.lightness() && light.lo.lightness() > light.deep.lightness(),
          "the light ground washes bright to deep, head to foot");
    check(dark.hi.lightness() < light.mid.lightness() && dark.deep.lightness() < 30 && light.hi.blue() > light.hi.red(),
          "the dark ground near black; both in the accent's hue");
    check(light.ink == QColor(Qt::white) && light.light && light.wave == QColor(Qt::white), "white ink, the wave adding as light");
    const PsTokens pale = playStencilTokens(QColor("#ffffff"), true, false), paleDark = playStencilTokens(QColor("#ffffff"), true, true);
    check(pale.ink == QColor("#33373f") && !pale.light && pale.hi.lightness() > 245 && paleDark.wave == QColor("#f2f4f7"),
          "a pale pick: silver-white in grey ink, its wave grey; its dark face charcoal under a white wave");
    check(psOklabMix(Qt::white, 1, Qt::black) == QColor(Qt::white) && psOklabMix(Qt::white, 0, Qt::black) == QColor(Qt::black),
          "the glyph's foot mixed in oklab");
  }

  std::printf("worn:\n");
  {
    setSkin(Skin::PLAYSTENCIL);
    applyPlayStencilLook(true);
    QIcon icon;
    check(skinLook().addIconStates(&icon, "gear", 18, 2.0, 0) && !icon.pixmap(QSize(18, 18), 2.0, QIcon::Disabled).isNull() &&
              !icon.pixmap(QSize(18, 18), 2.0, QIcon::Active).isNull(), "a glyph's states: lit, haloed hovered, dim dead");
    check(skinLook().iconSvg("gear").startsWith("<svg") && skinLook().iconSvg("gear").contains("fill-rule=\"evenodd\"") &&
              skinLook().iconSvg("crop").contains("stroke-width=\"2.3\""), "the solids and the heavier lit line-art");
    check(playStencilSolidNames().size() == 14 && playStencilIconSvg("nosuch", {}).isEmpty(), "fourteen solids; no art for a name the line-art lacks");
    const QImage tool = skinLook().toolIcon("crop", false, 18, 2.0).pixmap(QSize(18, 18), 2.0).toImage();
    int lit = 0;
    for (int y = 0; y < tool.height(); ++y)
      for (int x = 0; x < tool.width(); ++x) lit += qAlpha(tool.pixel(x, y)) > 200;
    check(lit > 0, "the toolbar's bare glyph is drawn");
    {
      const int rooms = playStencilToolRoomCount();
      const QString doc = skinLook().iconSvg("crop");
      {
        const QIcon frame = skinLook().posedIcon(doc, 18, 2.0, 0, 0), copy = frame;
        const QPixmap hovered = copy.pixmap(QSize(18, 18), 2.0, QIcon::Active), chosen = copy.pixmap(QSize(18, 18), 2.0, QIcon::Normal, QIcon::On);
        check(playStencilToolRoomCount() == rooms + 2 && playStencilToolRoom(hovered).width() == (18 + 2 * PS_TOOL_ROOM_PX) * 2 &&
                  !playStencilToolRoom(chosen).isNull() && playStencilToolRoom(copy.pixmap(QSize(18, 18), 2.0)).isNull(),
              "a posed toolbar frame keeps its hovered and chosen pictures whole while it lives");
      }
      for (int i = 0; i < 40; ++i) skinLook().posedIcon(doc, 18, 2.0, 0, i & 1);
      check(playStencilToolRoomCount() == rooms, "…and they go with the frame: a hover's every frame leaves none behind");
    }
    const QString overlay = playStencilOverlay(false, QStringLiteral("blue"));
    check(!overlay.isEmpty() && !overlay.contains(QRegularExpression("%[A-Z0-9_]+%")), "the overlay's every token is filled");
    check(buildPlayStencilStylesheet(false, QStringLiteral("blue")).endsWith(overlay), "…and lies over the app sheet");
    check(skinTraits().isLogoStill && skinTraits().logoHoverScale == 1.1 && !skinTraits().isLensAllowed && !skinTraits().hasChatTail,
          "the mark grows 1.1x; no lens; a bubble has no tail");
    check(skinTraits().markBreathMs == 2400 && skinTraits().markRiseMs == 250 && hoveredMarkLight(0) >= 0 &&
              hoveredMarkLight(1) > hoveredMarkLight(0) + 20, "hovered, the mark breathes its halo over ps-breathe's 2.4s");
    QImage sky(200, 120, QImage::Format_ARGB32_Premultiplied);
    {
      QPainter p(&sky);
      paintPlayStencilSky(p, sky.rect(), sky.rect(), playStencilTokensNow(), 1500, 2.0);
    }
    check(playStencilWaveCount() == 1 && sky.pixelColor(100, 60).alpha() == 255, "the sky paints whole, one wave layer kept");
    const auto retina = [](qint64 ms) {
      QImage img(400, 240, QImage::Format_ARGB32_Premultiplied);
      img.setDevicePixelRatio(2.0);
      img.fill(Qt::transparent);
      QPainter p(&img);
      paintPlayStencilSky(p, QRect(0, 0, 200, 120), QRect(0, 0, 200, 120), playStencilTokensNow(), ms, 2.0);
      return img;
    };
    const QImage beat = retina(1500), next = retina(1542);
    check(beat.pixelColor(399, 239).alpha() == 255 && next != beat && retina(1542) == next && retina(1500) == beat,
          "on a 2x screen the kept frame fills it pixel for pixel, the same again for the same beat");
    applyPlayStencilLook(false);
    setSkin(Skin::DEFAULT);
    check(playStencilWaveCount() == 0, "off, the wave layer is let go");
  }

  std::printf("the row:\n");
  {
    check(resolveShow("blue", MotionMode::TRANSITION, false, "transition") == "playStencil", "blue, Transition, Transition-drawn and light");
    check(resolveShow("blue", MotionMode::TRANSITION, true, "transition") != "playStencil" &&
              resolveShow("blue", MotionMode::WATER, false, "transition") != "playStencil", "anything less is not the skin");
    check(showByName("playStencil") && showByName("playStencil")->effect == StageEffect::PLAYSTENCIL && isSkinEffect(StageEffect::PLAYSTENCIL) &&
              !showHasCloud("playStencil", nullptr), "a typed word that opens no stage");
  }

  return failures ? 1 : 0;
}
