// The vice skin's ink against the browser's css/vice/: the camo's feTurbulence (values from the Filter Effects
// reference noise, stitched before the lattice wraps and sampled at Skia's +1, checked against Chrome's own
// render: 26521 flecks there, 26489 here), the hard text shadows and their kept parent walk, the glyph's states, lower case and sheer popups.
#include "../../../src/support/vice/camo.hpp"
#include "../../../src/support/vice/frames.hpp"
#include "../../../src/support/vice/icons.hpp"
#include "../../../src/support/vice/inks.hpp"
#include "../../../src/support/vice/mark.hpp"
#include "../../../src/support/vice/sheet.hpp"
#include "../../../src/support/vice/text.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "iconSet.hpp"
#include "skinPrefs.hpp"

#include <QApplication>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QToolBar>
#include <cmath>
#include <cstdio>

#include "../../support/check.hpp"

using namespace stencil::support;

namespace {
  struct Turb { int x, y; double r; };
  constexpr Turb TURB[] = {{0, 0, 0.562172609711844}, {37, 120, 0.490160198394165}, {239, 239, 0.5},
                           {60, 180, 0.512315957408404}, {150, 30, 0.494726666563047}, {239, 0, 0.535607472134273},
                           {0, 239, 0.527721792856769}};

  int darkPixels(const QImage& img) {
    int n = 0;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x) n += qGray(img.pixel(x, y)) < 40;
    return n;
  }
  // The opaque pixels' mean green: #8fe6ff and #ff8fc4 against the table's #5fc9ff and #ff5fcf run paler.
  double meanGreen(const QImage& img) {
    double sum = 0;
    int n = 0;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x)
        if (const QColor c = img.pixelColor(x, y); c.alpha() > 240 && c.lightness() > 90) { sum += c.green(); ++n; }
    return n ? sum / n : 0;
  }
}  // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);

  std::printf("the camo:\n");
  {
    bool all = true;
    for (const Turb& t : TURB) all = all && std::abs(viceTurbulence(t.x, t.y) - t.r) < 1e-9;
    check(all, "the red channel's fractal noise at seven pixels, as the reference code computes it");
    bool wraps = true;   // the pixel past the last samples the noise the one before the first does
    for (int i = 0; i < 240; i += 17) wraps = wraps && std::abs(viceTurbulence(239, i) - viceTurbulence(-1, i)) < 1e-9 &&
                                              std::abs(viceTurbulence(i, 239) - viceTurbulence(i, -1)) < 1e-9;
    check(wraps, "stitchTiles: the tile repeats seamlessly both ways");
    check(viceFleckColor().rgb() == QColor(189, 186, 197).rgb(), "the fleck is the matrix's linearRGB .51 .49 .56 shown in sRGB");
    const QImage& tile = viceCamoTile();
    int flecks = 0;
    for (int y = 0; y < VC_CAMO_PX; ++y)
      for (int x = 0; x < VC_CAMO_PX; ++x) flecks += tile.pixel(x, y) == viceFleckColor().rgb();
    if (flecks != 26489) std::printf("       %d\n", flecks);
    check(tile.size() == QSize(240, 240) && flecks == 26489 && tile.pixelColor(37, 120) == QColor("#5d5867"),
          "the 240px tile: its flecks where R >= .51, the card between");
  }

  std::printf("the shadows:\n");
  {
    const auto drop = viceShadowLayers(ViceShadow::DROP), outline = viceShadowLayers(ViceShadow::OUTLINE);
    const auto menu = viceShadowLayers(ViceShadow::MENU), head = viceShadowLayers(ViceShadow::HEAD);
    check(drop.size() == 1 && drop[0].at == QPointF(2, 2) && drop[0].color == QColor(8, 2, 6, 230), "--vc-drop: 2px 2px rgba(8,2,6,.9)");
    check(outline.size() == 5 && outline[0].at == QPointF(2, 2) && outline[4].color == QColor("#0a0a0c"), "--vc-outline: a 1px ring and a 2px drop");
    check(menu.size() == 2 && menu[1].at == QPointF(2, 3) && menu[1].color == QColor("#1c0d17") && menu[0].at == QPointF(3, 4),
          "--vc-menu-drop: 2px 3px #1c0d17 over 3px 4px at 60%");
    check(head.size() == 2 && head[0].at == QPointF(-5, 4) && head[1].at == QPointF(2, 2), "the heading's double shadow");
    QPushButton live("Go"), dead("No");
    dead.setEnabled(false);
    QMenu menuW;
    QLabel section("x");
    section.setObjectName("sectionLabel");
    QLabel loose("y");
    check(viceShadowOf(&live) == ViceShadow::DROP && viceShadowOf(&dead) == ViceShadow::NONE && viceShadowOf(&menuW) == ViceShadow::MENU &&
          viceShadowOf(&section) == ViceShadow::OUTLINE && viceShadowOf(&loose) == ViceShadow::NONE,
          "a tile drops, a dead one does not, a menu row wears the menu drop, a caption the outline");

    QLabel words(QStringLiteral("MMMM WWWW"));
    words.setObjectName("sectionLabel");
    words.setAutoFillBackground(true);
    QPalette pal = words.palette();
    pal.setColor(QPalette::Window, QColor(128, 128, 128));
    pal.setColor(QPalette::WindowText, Qt::white);
    words.setPalette(pal);
    words.resize(160, 40);
    const int plain = darkPixels(words.grab().toImage());
    setSkin(Skin::VICE);
    applyViceLook(true);
    const int shadowed = darkPixels(words.grab().toImage());
    if (shadowed <= plain + 20) std::printf("       %d -> %d\n", plain, shadowed);
    check(plain == 0 && shadowed > plain + 20, "a caption's words are painted over their black outline");
    applyViceLook(false);
    setSkin(Skin::DEFAULT);
    check(darkPixels(words.grab().toImage()) == 0, "…and off, plain again");
  }

  std::printf("the shadows' parent walk, kept:\n");
  {
    setSkin(Skin::VICE);
    applyViceLook(true);
    ViceShadowCache& kept = *viceFrames()->shadowCache();
    QWidget top, loose;
    auto* caption = new QLabel("x", new QToolBar(&top));
    check(kept.of(caption) == ViceShadow::OUTLINE && kept.of(caption) == viceShadowOf(caption) && kept.size() > 0,
          "a toolbar's caption wears the outline, its walk kept");
    caption->setParent(&loose);
    check(kept.of(caption) == ViceShadow::NONE && viceShadowOf(caption) == ViceShadow::NONE, "reparented out of the toolbar, it is walked again");
    auto* card = new QWidget(&top);
    auto* words = new QLabel("y", card);
    check(kept.of(words) == ViceShadow::NONE, "a loose label drops nothing");
    card->setObjectName("chatCardUser");
    check(kept.of(words) == ViceShadow::DROP && viceShadowOf(words) == ViceShadow::DROP, "its ancestor renamed a chat card, it drops");
    applyViceLook(false);
    setSkin(Skin::DEFAULT);
  }

  std::printf("the glyph's states:\n");
  {
    setSkinAccent(QColor("#ec4899"));   // the pink accent lights #ff8fc4
    setSkin(Skin::VICE);
    applyViceLook(true);
    const QIcon gear = stencil::gui::themedIcon("gear", QColor("#f4f1f7"), 18);
    const QImage rest = gear.pixmap(QSize(18, 18), 2.0, QIcon::Normal, QIcon::Off).toImage();
    const QImage chosen = gear.pixmap(QSize(18, 18), 2.0, QIcon::Normal, QIcon::On).toImage();
    const QImage dead = gear.pixmap(QSize(18, 18), 2.0, QIcon::Disabled, QIcon::Off).toImage();
    check(!rest.isNull() && rest != chosen && rest != dead && chosen != dead, "rest, chosen and dead are three pictures");
    if (meanGreen(chosen) < meanGreen(rest) + 10) std::printf("       %.1f %.1f\n", meanGreen(rest), meanGreen(chosen));
    check(meanGreen(chosen) > meanGreen(rest) + 10, "chosen, the sheen runs hotter: cyan to the accent's pink");
    const QPixmap bulb = viceIconPixmap("lightbulb", 14, 2.0, 0, VICE_BULB_SHEEN, true);
    const QPixmap plainBulb = viceIconPixmap("lightbulb", 14, 2.0, 0, {}, true);
    check(!bulb.isNull() && bulb.toImage() != plainBulb.toImage(), "the drop hint's bulb burns yellow");
    const QPixmap undropped = viceIconPixmap("gear", 18, 2.0, 0, {}, false);
    check(undropped.toImage() != rest, "every glyph but a dead one sits on its 1px drop");
    applyViceLook(false);
    setSkin(Skin::DEFAULT);
  }

  std::printf("lower case and sheer popups:\n");
  {
    setSkin(Skin::VICE);
    applyViceLook(true);
    const QString sheet = buildViceStylesheet(true, QStringLiteral("pink"));
    app.setStyleSheet(sheet);
    QWidget host;
    auto* tile = new QPushButton("Save Project", &host);
    auto* chip = new QPushButton("Extract The Lines", &host);
    chip->setObjectName("chatSuggestChip");
    QMenu menuW;
    menuW.addAction("Open File");
    host.ensurePolished();
    tile->ensurePolished();
    chip->ensurePolished();
    menuW.ensurePolished();
    check(tile->font().capitalization() == QFont::AllLowercase && menuW.font().capitalization() == QFont::AllLowercase,
          "a button and a menu row print lower case, their strings kept");
    // tiles.css's lowercase outranks chat.css's none: the browser computes a vice suggestion lower case too.
    check(chip->font().capitalization() == QFont::AllLowercase && tile->text() == "Save Project", "…a suggestion too");
    check(menuW.testAttribute(Qt::WA_TranslucentBackground), "a menu's window is sheer under its 97% slate");
    check(sheet.contains("rgba(46,60,88,0.969)") && sheet.contains("rgba(8,8,10,0.878)"), "the slate and the help box carry their alpha");
    app.setStyleSheet(QString());
    applyViceLook(false);
    setSkin(Skin::DEFAULT);
    check(!menuW.testAttribute(Qt::WA_TranslucentBackground), "…given back as the skin leaves");
  }

  std::printf("the mark under the pointer:\n");
  {
    QPixmap mark(40, 40);
    mark.fill(Qt::white);
    QImage still(120, 120, QImage::Format_ARGB32_Premultiplied), lit = still;
    still.fill(Qt::transparent);
    lit.fill(Qt::transparent);
    { QPainter p(&still); paintViceMark(p, mark, QPointF(60, 60), QSizeF(40, 40), 0, QColor("#ff8fc4")); }
    { QPainter p(&lit); paintViceMark(p, mark, QPointF(60, 60), QSizeF(40, 40), 1, QColor("#ff8fc4")); }
    check(qAlpha(still.pixel(39, 60)) == 0 && qAlpha(lit.pixel(39, 60)) > 0, "hovered, it grows by a tenth");
    // rotate(-6deg) scale(1.1) round the centre: the 44px square's top-left corner drops to (35.8, 40.4), its
    // top-right rises to (79.6, 35.8); its drop's right edge runs 2.2px outside its own.
    check(lit.pixelColor(37, 41).lightness() > 200 && lit.pixelColor(79, 37).lightness() > 200 && qAlpha(still.pixel(37, 41)) == 0,
          "…tipped six degrees anticlockwise");
    const QColor glow = lit.pixelColor(60, 88), drop = lit.pixelColor(83, 60);
    if (!(glow.alpha() > 0 && glow.red() > glow.green())) std::printf("       glow %s %d\n", qPrintable(glow.name()), glow.alpha());
    if (!(drop.alpha() > 200 && drop.lightness() < 30)) std::printf("       drop %s %d\n", qPrintable(drop.name()), drop.alpha());
    check(glow.alpha() > 0 && glow.red() > glow.green() && drop.alpha() > 200 && drop.lightness() < 30,
          "…in a pink glow, on a hard black drop");
  }

  return failures ? 1 : 0;
}
