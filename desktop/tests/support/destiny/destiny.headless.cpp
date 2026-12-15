// The destiny skin against the browser's (support/destiny/*): the table, the burst, the triangle and the swirl hashed
// from browser js/ui/destiny/rules.js, every emblem's paths from icons.js, the smoke tile, the mark, every glyph worn
// under the look, the overlay and its logoStage row.
#include "../../../src/support/destiny/config.hpp"
#include "../../../src/support/destiny/icons.hpp"
#include "../../../src/support/destiny/rules.hpp"
#include "../../../src/support/destiny/sigil.hpp"
#include "../../../src/support/destiny/sheet.hpp"
#include "../../../src/support/destiny/ground.hpp"
#include "../../../src/support/haze/noise.hpp"
#include "../../../src/support/destiny/inks.hpp"
#include "../../../src/support/destiny/runes/shapes.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/skin/skinDefaults.hpp"
#include "../../../src/support/skin/SkinLookStrategy.hpp"
#include "../../../src/support/tip/tipContent.hpp"
#include "iconSet.hpp"
#include "logoStageRules.hpp"
#include "skinPrefs.hpp"

#include <QApplication>
#include <QCryptographicHash>
#include <QRegularExpression>
#include <cstdio>

#include "../../../src/support/menu/menuDangerRow.hpp"

#include "../../support/check.hpp"

using namespace stencil::support;

namespace {
  // node over browser js/ui/destiny/ (the scratch gold script): each list's numbers as JS prints them, joined.
  constexpr char BURST_SHA[] = "3e08244cf07dbaa257ab22258c57956b5e7f8123c9f8745ba25273eef8736598";
  constexpr char SWIRL_SHA[] = "67a2ba57efed020acb35e799748eb14c6923de60b7594fe6c57c6862e2808e45";
  // Every emblem's path data in order, names sorted: `name:d|d|…` a line each.
  constexpr char RUNES_SHA[] = "0eac4f671484da2c364a4688faa5c57ae0664af6be9b4da63b4084dc4965ddb8";
  constexpr char LOGO_SHA[] = "8ca3b538627ada62cd1fdfbe91b2ddc102447f50be5d4965f2dd1c87c12cd0ca";

  QByteArray sha(const QString& s) { return QCryptographicHash::hash(s.toUtf8(), QCryptographicHash::Sha256).toHex(); }
  QString emberLine(const Ember& e) {
    return QStringList{runes::num(e.x), runes::num(e.y), runes::num(e.len), runes::num(e.wid), runes::num(e.rot), runes::num(e.alpha), e.color}
        .join(',');
  }
  QString embersOf(const QVector<Ember>& embers) {
    QStringList out;
    for (const Ember& e : embers) out << emberLine(e);
    return out.join(';');
  }
  bool hasInk(const QIcon& icon) {
    const QImage img = icon.pixmap(QSize(18, 18), 2.0).toImage();
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x)
        if (qAlpha(img.pixel(x, y)) > 0) return true;
    return false;
  }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);

  std::printf("the table and the picture:\n");
  {
    const DestinyConfig& c = destinyConfig();
    check(c.sceneVersion == 5 && c.image.width == 1024 && c.image.height == 768, "the picture's version and size");
    check(c.projectName == "Look of Destiny" && c.offToast == "Secret is deactivated", "the strings");
    const SkinLook& look = skinLook(Skin::DESTINY);
    check(look.motionMode == "fire" && look.drawing == QString("particles") && look.accent == "crimson" && look.theme == "dark",
          "the word stores Crimson, Fire motion, Particles drawing and the dark face");
    check(colorAt({{"#000000", 0}, {"#ffffff", 1}}, 0.5) == "#808080" && colorAt(c.image.burst.colors, 0) == c.image.burst.colors[0].first,
          "colorAt reads its stops as browser skin/rules.js does");
    const int w = c.image.width, h = c.image.height;
    const QVector<Ember> burst = burstEmbers(w, h);
    check(burst.size() == 3200 && emberLine(burst[0]) == "540.49,323.97,3,0.93,5.86,0.68,#ffa24f", "the burst's first ember");
    const QByteArray burstSha = sha(embersOf(burst)), swirlSha = sha(embersOf(swirlEmbers(w, h)));
    if (burstSha != BURST_SHA || swirlSha != SWIRL_SHA) std::printf("       %s %s\n", burstSha.constData(), swirlSha.constData());
    check(burstSha == BURST_SHA, "every ember of the burst, value for value");
    check(swirlEmbers(w, h).size() == 220 && swirlSha == SWIRL_SHA, "every ember of the swirl, value for value");
    const SigilTriangle tri = sigilTriangle(w, h);
    check(tri.cx == 512 && tri.cy == 468.48 && tri.R == 192 && tri.outer[1] == QPointF(678.28, 564.48) && tri.inner[2] == QPointF(412.23, 526.08),
          "the fire triangle's corners");
    const QVector<WordLine> lines = destinyWordLines(w, h);
    check(lines.size() == 7 && lines[0].fillColor == c.word.colors.first() && lines[0].color == c.word.stroke, "STENCIL in its colours");
    const QImage pic = paintDestinyImage();
    check(pic.size() == QSize(w, h) && pic.pixelColor(2, 2) == c.image.background && pic.pixelColor(512, 300) != c.image.background,
          "the picture: the dark ground at its corner, fire at its eye");
    const QByteArray logo = sha(destinyLogoArt(c.logoInner, QColor("#be123c")));
    check(logo == LOGO_SHA && !destinyLogoSvg(QColor()).contains("%1"), "the mark's art, the crimson preset without an accent");
  }

  std::printf("the smoke:\n");
  {
    const QImage& night = destinySmokeTile(true);
    const QImage& day = destinySmokeTile(false);
    check(night.size() == QSize(420, 420) && day.size() == QSize(420, 420), "a 420px tile per face");
    bool seamless = true;
    const NoiseHaze h{420, 0.006, 4, 4, {0.66, 0.58, 0.57}, 0.6, -0.16};
    for (int y = 0; y < 420; y += 7) seamless = seamless && std::abs(hazeNoise(h, -1, y) - hazeNoise(h, 419, y)) < 1e-9;
    check(seamless, "stitched: the noise wraps on the tile");
    int clear = 0, some = 0;
    for (int y = 0; y < 420; y += 5)
      for (int x = 0; x < 420; x += 5) (qAlpha(night.pixel(x, y)) ? some : clear)++;
    check(some > 0 && clear > 0, "the night's smoke is patchy: clear in places, haze in others");
  }

  std::printf("the emblems:\n");
  {
    QStringList names = destinyIconNames();
    names.sort();
    QString all;
    const QRegularExpression D(QStringLiteral(R"re( d="([^"]*)")re"));
    for (const QString& n : names) {
      QStringList ds;
      for (auto it = D.globalMatch(destinyIconArt(n, QStringLiteral("ds"))); it.hasNext();) ds << it.next().captured(1);
      all += n + ':' + ds.join('|') + '\n';
    }
    all.chop(1);
    const QByteArray got = sha(all);
    if (got != RUNES_SHA) std::printf("       %s\n", got.constData());
    check(names.size() == 84 && got == RUNES_SHA, "every emblem's paths as browser runes/ draw them");
    QStringList bare;
    for (const QString& n : QStringList{"pencil", "gear", "trash", "chevron-down", "draw-mode-line", "code"})
      if (!destinyIconSvg(n).contains("url(#ds)")) bare << n;
    check(bare.isEmpty() && !destinyIconSvg("nope").size(), "each a silver body in its own sheen; none for an unknown name");
  }

  std::printf("worn:\n");
  {
    setSkin(Skin::DESTINY);
    applyDestinyLook(true);
    QStringList blank;
    for (const QString& n : destinyIconNames())
      if (stencil::gui::hasIcon(n) && !hasInk(stencil::gui::themedIcon(n, QColor("#ebe9e1"), 18))) blank << n;
    check(blank.isEmpty(), qPrintable("no glyph renders blank under the skin: " + blank.join(' ')));
    check(stencil::gui::iconMarkup("gear") == destinyIconSvg("gear"), "a glyph wears its emblem, not the line art");
    check(skinTraits().isLogoStill && skinTraits().hasIconMotion && skinTraits().hasSquareCorners && !skinTraits().isLensAllowed,
          "the emblems mime, the mark breathes instead of pulsing, every corner squared");
    check(!skinTraits().hasChatTail, "a chat bubble has no tail (windows.css .chat-msg::before, ::after none)");
    const QString overlay = destinyOverlay(true, QStringLiteral("crimson"));
    check(!overlay.isEmpty() && !overlay.contains(QRegularExpression("%[A-Z0-9_]+%")), "the overlay's every token is filled");
    check(buildDestinyStylesheet(true, QStringLiteral("crimson")).endsWith(overlay), "…and lies over the app sheet");
    const DestinyTokens t = destinyTokens(QColor("#be123c"), true);
    check(t.flare.lightnessF() > t.lit.lightnessF() && t.lit.lightnessF() > t.slot.lightnessF() && t.ground.lightnessF() < 0.2,
          "the slot's lights, brightest to darkest, over a night ground");
    const auto [cap, capAt] = skinLook().keycapImage(QStringLiteral("V"), false, 13, 2.0, QColor(Qt::white));
    check(cap.width() == 2 * capAt.width() && qAlpha(cap.pixel(cap.width() - 1, cap.height() / 2)) > 0,
          "a key's image is its whole box, its right rim on the last column");
    const auto [combo, comboAt] = stencil::gui::comboKeycapsImage(QStringLiteral("Ctrl+V"), stencil::gui::currentPalette(), true, 1.0, 0, 1.0);
    const int mid = combo.height() / 2;
    check(comboAt.width() == combo.width() && combo.pixel(combo.width() - 1, mid) == combo.pixel(0, mid),
          "a combo holds its last key whole: its last column is a rim, as its first is");
    {
      QMenu menu;
      QAction* remove = menu.addAction(stencil::gui::themedIcon(QStringLiteral("trash"), Qt::white, 16), QStringLiteral("Remove"));
      const QColor ink = skinLook().dangerRowLook().ink;
      const bool glyph = skinLook().dangerRowLook().inkGlyph;
      markDangerRow(menu, remove, QColor("#dc2626"));
      const QImage rest = remove->icon().pixmap(QSize(16, 16), 2.0).toImage();
      int red = 0;
      for (int y = 0; y < rest.height(); ++y)
        for (int x = 0; x < rest.width(); ++x) red += qAlpha(rest.pixel(x, y)) > 200 && qRed(rest.pixel(x, y)) > qBlue(rest.pixel(x, y)) + 40;
      check(ink.isValid() && ink.red() > ink.blue() + 40 && ink.lightness() > 160 && menu.styleSheet().contains("item:default{font-weight:normal;color:" + ink.name())
                && menu.styleSheet().contains("default:selected{color:" + skinLook().ink(SkinLookStrategy::Ink::HOT_ROW_WORDS, skinDark()).name()) && (red > 0) == false && glyph == false,
            "a remove row rests pale red (its emblem silver); hovered, its words the row's ink");
    }
    const QImage still = skinLook().idleFace(true, 32, 2.0, -1)->glyph;
    check(skinLook().idleFace(true, 32, 2.0, 100)->glyph != still && skinLook().idleFace(true, 32, 2.0, 1000)->glyph == still,
          "hovered, the card's emblem plays its motion (the ridge forged on) and lands on its rest");
    applyDestinyLook(false);
    setSkin(Skin::DEFAULT);
    check(stencil::gui::iconMarkup("gear") == stencil::gui::lineArtMarkup("gear"), "off, the line art is back");
  }

  std::printf("the row:\n");
  {
    check(resolveShow("crimson", MotionMode::FIRE, true, "particles") == "lookOfDestiny", "crimson, Fire, Particles-drawn and dark");
    check(resolveShow("crimson", MotionMode::FIRE, false, "particles") == "firework" &&
          resolveShow("crimson", MotionMode::FIRE, true, "neon") == "firework", "anything less is still the firework");
    check(showByName("lookOfDestiny") && showByName("lookOfDestiny")->effect == StageEffect::DESTINY && isSkinEffect(StageEffect::DESTINY) &&
          typedWords().contains("lookofdestiny") && !showHasCloud("lookOfDestiny", nullptr), "a typed word that opens no stage");
  }

  return failures ? 1 : 0;
}
