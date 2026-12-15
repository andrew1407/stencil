// Every skin's glyphs through their hover motion (support/icon/iconMotionPose.cpp): a whole-glyph pose over a skin's
// own SVG document keeps the glyph inked (an <svg> nested in a <g> drew nothing) and turns it in its own frame (a
// 16-unit pixel sheet swung out of view about the line art's 24-unit centre).
#include "iconMotion.hpp"
#include "iconSet.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "skinPrefs.hpp"

#include <QApplication>
#include <algorithm>
#include <cstdio>

#include "../check.hpp"

namespace {
  int inkOf(const QString& markup) {
    const QImage img = stencil::gui::iconFromMarkup(markup, Qt::white, 18, 2.0).pixmap(QSize(18, 18), 2.0).toImage();
    int n = 0;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x) n += qAlpha(img.pixel(x, y)) > 40;
    return n;
  }
}  // namespace

int main(int argc, char** argv) {
  qputenv("QT_QPA_PLATFORM", "offscreen");
  QApplication app(argc, argv);
  using namespace stencil::support;
  const QList<QPair<Skin, void (*)(bool)>> skins{{Skin::DEFAULT, nullptr}, {Skin::WEBCORE, applyWebcoreLook},
      {Skin::AQUA, applyAquaLook}, {Skin::RETROWAVE, applyRetrowaveLook}, {Skin::VICE, applyViceLook},
      {Skin::DESTINY, applyDestinyLook}, {Skin::CREED, applyCreedLook},
      {Skin::PLAYSTENCIL, applyPlayStencilLook}, {Skin::FEELSTENCIL, applyFeelStencilLook}};
  for (const auto& [skin, apply] : skins) {
    setSkin(skin);
    if (apply) apply(true);
    QStringList faded;
    int moving = 0;
    for (const QString& g : stencil::gui::icm::table().keys()) {
      const stencil::gui::IconMotionSpec* spec = stencil::gui::iconMotionFor(g);
      if (!spec || !stencil::gui::hasIcon(g)) continue;
      ++moving;
      const int rest = inkOf(stencil::gui::iconMarkup(g));
      // Destiny forges a draw-on part (tiles.css ds-forge): it starts unrevealed, so it is held to its frame once past halfway.
      const bool forged = skin == Skin::DESTINY && std::any_of(spec->parts.cbegin(), spec->parts.cend(), [](const auto& p) { return p.dashArray > 0; });
      for (double f : {0.1, 0.3, 0.5, 0.7, 0.9})
        if (forged && f < 0.5) continue;
        else if (rest > 0 && inkOf(stencil::gui::iconMotionMarkup(g, *spec, spec->totalMs * f)) < rest / 4) {
          faded << QStringLiteral("%1@%2").arg(g).arg(f);
          break;
        }
    }
    check(moving > 40 && faded.isEmpty(),
          qPrintable(QStringLiteral("skin %1: every moving glyph keeps its ink in frame: %2").arg(int(skin)).arg(faded.join(' '))));
    if (skin == Skin::DESTINY) {   // tiles.css ds-forge-back: the ridge rises from its right end, as the line-art draws it
      const stencil::gui::IconMotionSpec* spec = stencil::gui::iconMotionFor(QStringLiteral("image"));
      const auto shot = [](const QString& doc) { return stencil::gui::iconFromMarkup(doc, Qt::white, 48, 1.0).pixmap(QSize(48, 48), 1.0).toImage(); };
      const QImage rest = shot(stencil::gui::iconMarkup(QStringLiteral("image")));
      const QImage early = shot(stencil::gui::iconMotionMarkup(QStringLiteral("image"), *spec, 100));
      int left = 0, right = 0;   // the ridge band's ink not yet forged, by half (the sun above it drops in apart)
      for (int y = 24; y < 43; ++y)
        for (int x = 6; x < 42; ++x) (x < 24 ? left : right) += qAlpha(rest.pixel(x, y)) > 40 && qAlpha(early.pixel(x, y)) <= 40;
      check(left > 4 * right, qPrintable(QStringLiteral("the destiny ridge is forged from the right: %1 unforged left, %2 right").arg(left).arg(right)));
    }
    if (skin == Skin::DESTINY) {   // tiles.css :disabled .ic: a dead emblem moves in pewter, not a white relief under a grey one
      const stencil::gui::IconMotionSpec* spec = stencil::gui::iconMotionFor(QStringLiteral("gear"));
      const QImage dead = stencil::gui::iconFromMarkup(stencil::gui::iconMotionMarkup(QStringLiteral("gear"), *spec, spec->totalMs * 0.5),
                                                       Qt::white, 18, 2.0, true).pixmap(QSize(18, 18), 2.0, QIcon::Disabled).toImage();
      int white = 0, inked = 0;
      for (int y = 0; y < dead.height(); ++y)
        for (int x = 0; x < dead.width(); ++x) {
          const QColor c = dead.pixelColor(x, y);
          inked += c.alpha() > 200;
          white += c.alpha() > 200 && c.lightness() > 235;
        }
      check(inked > 0 && white == 0, "a dead emblem's moving frame is the pewter art, no white relief");
    }
    if (apply) apply(false);
    setSkin(Skin::DEFAULT);
  }
  return failures ? 1 : 0;
}
