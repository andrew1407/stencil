// The vice skin against the browser's (support/vice/*): the pink each accent lights, computed by css/vice/tokens.css's
// formula over the CSS Color 4 matrices in python; the table, the word printed from browser js/ui/vice/rules.js, the
// map, the weapon-card art hashed from browser icons.js, every glyph worn under the look, the overlay and the row.
#include "../../../src/support/vice/map.hpp"
#include "../../../src/support/vice/icons.hpp"
#include "../../../src/support/vice/sheet.hpp"
#include "../../../src/support/vice/inks.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/skin/skinDefaults.hpp"
#include "../../../src/support/skin/SkinLookStrategy.hpp"
#include "iconSet.hpp"
#include "logoStageRules.hpp"
#include "skinPrefs.hpp"

#include <QApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <cmath>
#include <cstdio>

#include "../../support/check.hpp"

using namespace stencil::support;

namespace {
  bool near(double a, double b) { return std::abs(a - b) < 0.011; }
  bool sameColor(const QColor& c, const char* hex) {
    const QColor want(hex);
    return std::abs(c.red() - want.red()) <= 1 && std::abs(c.green() - want.green()) <= 1 && std::abs(c.blue() - want.blue()) <= 1;
  }
  // python: oklch(from accent max(l, 0.8) clamp(0.08, c, 0.16) h) and clamp(0.45, l, 0.6) max(c, 0.12) h, clipped.
  struct Pink { const char* accent; const char* pink; const char* deep; };
  constexpr Pink PINKS[] = {{"#ec4899", "#ff8fc4", "#d83388"}, {"#7c3aed", "#c2a8ff", "#7c3aed"},
                            {"#64748b", "#9dc0f1", "#4373b8"}, {"#0ea5e9", "#4ccaff", "#008acd"}};
  // node: sha256 over every glyph of browser icons.js viceIconArt, sorted by name, its sheen stops' var() fallbacks
  // written out (Qt's SVG reads no var()), its minted id spelled `vc` and each width at 12 digits (JS's 6.800000000000001).
  constexpr char ART_SHA[] = "687e93b7fafedc6b55e5eb1d21fdf13985dd6e315c163d46a24fbd2d85fb0f76";

  QStringList lineArtNames() {
    QFile f(QStringLiteral(":/config/icons.json"));
    f.open(QIODevice::ReadOnly);
    QStringList names = QJsonDocument::fromJson(f.readAll()).object().keys();
    names << "power" << "search" << "more-vertical";   // iconSet.cpp's desktop-only extras
    return names;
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

  std::printf("the tokens:\n");
  {
    bool all = true;
    for (const Pink& p : PINKS) {
      const ViceTokens t = viceTokens(QColor(p.accent), true);
      const bool ok = sameColor(t.pink, p.pink) && sameColor(t.deep, p.deep);
      if (!ok) std::printf("       %s: %s %s\n", p.accent, qPrintable(t.pink.name()), qPrintable(t.deep.name()));
      all = all && ok;
    }
    check(all, "the pink and its deep shade follow the accent as tokens.css lights them");
    check(viceTokens(QColor("#ec4899"), true).ground.name() == "#15131b" && viceTokens(QColor("#ec4899"), false).ground.name() == "#7cbfee",
          "the night ground, and the map's sea on the day face");
  }

  std::printf("the table and the picture:\n");
  {
    const ViceConfig& c = viceConfig();
    check(c.sceneVersion == 3 && c.width == 720 && c.height == 1018 && c.sea.name() == "#7ac3f2", "the picture's version, size and sea");
    check(c.projectName == "vice" && c.imageName == "vice.png" && c.offToast == "Secret is deactivated", "the strings");
    const SkinLook& look = skinLook(Skin::VICE);
    check(look.motionMode == "neon" && look.drawing == QString("neon") && look.accent == "pink" && look.theme == "dark",
          "the word stores Pink, Neon motion, Neon drawing and the dark face");
    const QVector<WordLine> lines = viceWordLines(c.width, c.height);
    check(lines.size() == 7 && lines[0].points.size() == 12 && near(lines[0].points[0].x(), 180) && near(lines[0].points[0].y(), 34.27) &&
          near(lines[6].points.last().x(), 501.7) && near(lines[6].points.last().y(), 87.89),
          "STENCIL lies over the open sea as browser rules.js lays it");
    check(lines[0].color == "#1a0612" && lines[0].fillColor == "#ff8ad8" && lines[0].thickness == 2, "…pink in a dark rim");
    const QImage map = paintViceImage(), sea = paintViceSea();
    check(map.size() == QSize(720, 1018) && map != sea, "the map is read from the qrc, at the table's size");
    check(sea.size() == QSize(720, 1018) && sea.pixelColor(10, 10) == c.sea, "…and the plain sea is its fallback");
    const QString logo = viceLogoSvg(QColor("#123456"));
    check(logo.startsWith("<svg") && logo.contains("#123456") && !logo.contains("%1"), "the mark takes the accent");
    const QImage mark = stencil::gui::iconFromMarkup(logo, QColor(), 32, 2.0).pixmap(QSize(32, 32), 2.0).toImage();
    check(!mark.isNull() && mark.pixelColor(32, 6).alpha() == 255 && mark.pixelColor(32, 6) == QColor("#060607"),
          "the mark renders: its black tile");
  }

  std::printf("the glyphs:\n");
  {
    QFile f(QStringLiteral(":/config/iconsVice.json"));
    f.open(QIODevice::ReadOnly);
    QStringList names = QJsonDocument::fromJson(f.readAll()).object().value("icons").toObject().keys();
    names.sort();
    QByteArray all;
    for (const QString& n : names) all += (n + ':' + viceIconArt(n, QStringLiteral("vc")) + '\n').toUtf8();
    const QByteArray sha = QCryptographicHash::hash(all, QCryptographicHash::Sha256).toHex();
    if (sha != ART_SHA) std::printf("       %s\n", sha.constData());
    check(names.size() == 87 && sha == ART_SHA, "every card is composed part for part as browser icons.js composes it");
    QStringList bare;
    for (const QString& n : lineArtNames()) if (!hasViceIcon(n)) bare << n;
    check(bare.isEmpty(), qPrintable("every line-art glyph has a card: " + bare.join(' ')));
  }

  std::printf("worn:\n");
  {
    setSkin(Skin::VICE);
    applyViceLook(true);
    QStringList blank, plain;
    for (const QString& n : lineArtNames()) {
      if (!hasInk(stencil::gui::themedIcon(n, QColor("#f4f1f7"), 18))) blank << n;
      if (stencil::gui::iconMarkup(n) != viceIconSvg(n)) plain << n;
    }
    check(blank.isEmpty(), qPrintable("no glyph renders blank under the skin: " + blank.join(' ')));
    check(plain.isEmpty(), qPrintable("every glyph wears its card, none the line art: " + plain.join(' ')));
    check(skinTraits().isLogoStill && !skinTraits().hasIconMotion && !skinTraits().hasShimmer && !skinTraits().isLensAllowed,
          "the glyphs stand, nothing sweeps, the mark tips instead of pulsing");
    check(!skinTraits().hasRowHoverStep && !skinTraits().hasMenuKeycapShake && skinTraits().hasKeycapShake,
          "a list or menu row stands still under the pointer, its chips too; a tip's keycaps still shake");
    const QString overlay = viceOverlay(true, QStringLiteral("pink"));
    check(!overlay.isEmpty() && !overlay.contains(QRegularExpression("%[A-Z0-9_]+%")), "the overlay's every token is filled");
    check(buildViceStylesheet(true, QStringLiteral("pink")).endsWith(overlay), "…and lies over the app sheet");
    applyViceLook(false);
    setSkin(Skin::DEFAULT);
    check(stencil::gui::iconMarkup("gear") == stencil::gui::lineArtMarkup("gear"), "off, the line art is back");
  }

  std::printf("the row:\n");
  {
    check(resolveShow("pink", MotionMode::NEON, true, "neon") == "beWiseNovice", "pink, Neon, Neon-drawn and dark: the vice skin");
    check(resolveShow("pink", MotionMode::NEON, false, "neon") == "pinkVibe" && resolveShow("pink", MotionMode::NEON, true, "particles") == "pinkVibe" &&
          resolveShow("pink", MotionMode::SLIDE, true, "neon") == "pinkVibe", "anything less is still pinkVibe");
    check(showByName("beWiseNovice") && showByName("beWiseNovice")->effect == StageEffect::VICE && isSkinEffect(StageEffect::VICE) &&
          typedWords().contains("bewisenovice") && !showHasCloud("beWiseNovice", nullptr), "a typed word that opens no stage");
  }

  return failures ? 1 : 0;
}
