// The feelstencil tiles live (support/feelstencil/lift, onTile, frames): a wide chosen key off the toolbar lifted in
// its rim and shadow, the keyboard's outline but never a click's, a glyph re-inked on its tile and given back, the
// words' shadow, and the studio's light redrawn at the display's rate.
#include "../../../src/support/feelstencil/frames.hpp"
#include "../../../src/support/feelstencil/inks.hpp"
#include "../../../src/support/feelstencil/lift.hpp"
#include "../../../src/support/feelstencil/onTile.hpp"
#include "../../../src/support/swatch/accent.hpp"
#include "../../../src/support/swatch/tileRows.hpp"
#include "../../../src/support/skin/SkinLookStrategy.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "iconSet.hpp"
#include "skinPrefs.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QElapsedTimer>
#include <QFocusEvent>
#include <QLineEdit>
#include <QMainWindow>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QToolBar>
#include <QToolButton>
#include <cstdio>

#include "../../support/check.hpp"

using namespace stencil::support;

namespace {
  void pumpFor(int ms) {
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) QApplication::processEvents(QEventLoop::AllEvents, 5);
  }
  int whiteShare(const QIcon& icon) {
    const QImage img = icon.pixmap(QSize(18, 18), 2.0).toImage();
    int inked = 0, white = 0;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x)
        if (qAlpha(img.pixel(x, y)) > 200) { ++inked; white += qGray(qUnpremultiply(img.pixel(x, y))) > 240; }
    return inked ? white * 100 / inked : 0;
  }
  class Ground : public QMainWindow {
   public:
    using QMainWindow::QMainWindow;
    int paints = 0;

   protected:
    void paintEvent(QPaintEvent* e) override { ++paints; QMainWindow::paintEvent(e); }
  };
}  // namespace

void checkFeelStencilTiles(QApplication&) {
  std::printf("the tiles, live:\n");
  setSkin(Skin::FEELSTENCIL);
  applyFeelStencilLook(true);
  QWidget window;
  window.resize(320, 240);
  window.setStyleSheet(QStringLiteral("QWidget { background: #b4b4b4; } QPushButton { background: #16a34a; border: 0; }"));
  auto* wide = new QPushButton(QStringLiteral("Save Project"), &window);
  wide->setCheckable(true);
  wide->setChecked(true);
  wide->setGeometry(60, 40, 140, 30);
  auto* caption = new QCheckBox(QStringLiteral("Grid"), &window);
  auto* swatch = new QToolButton(&window);
  swatch->setProperty("swatchColor", QColor(Qt::red));
  auto* combo = new QComboBox(&window);
  auto* edit = new QLineEdit(&window);
  edit->setGeometry(60, 150, 140, 26);
  auto* spin = new QSpinBox(&window);
  spin->setGeometry(220, 190, 80, 26);
  auto* glyph = new QToolButton(&window);
  glyph->setGeometry(240, 40, 34, 34);
  const QIcon dark = stencil::gui::themedIcon(QStringLiteral("crop"), QColor("#1d1d1d"), 18);
  glyph->setIcon(dark);
  auto* bar = new QToolBar(&window);
  bar->setObjectName("mainToolbar");
  bar->setGeometry(240, 120, 60, 40);
  auto* barTile = new QToolButton(bar);
  barTile->setIcon(dark);
  window.show();
  pumpFor(400);

  check(FeelStencilLift::isTile(wide) && FeelStencilLift::isTile(combo) && !FeelStencilLift::isTile(caption) &&
            !FeelStencilLift::isTile(swatch) && FeelStencilLift::isChosen(wide) && !FeelStencilLift::isSmallTile(wide),
        "a worded key and a selector are tiles, a caption's box and a swatch not; the checked key chosen, wide");
  const QList<FeelStencilLift*> layers = window.findChildren<FeelStencilLift*>();
  check(layers.size() == 1 && layers.first()->liftOf(wide) == 1, "a chosen wide key off the toolbar lifts with no pointer near");
  const QImage shot = window.grab().toImage();
  const QColor ground = shot.pixelColor(10, 220), rim = shot.pixelColor(58, 55), hair = shot.pixelColor(56, 55),
               under = shot.pixelColor(130, 80);
  std::printf("       rim %s hair %s under %s ground %s\n", qPrintable(rim.name()), qPrintable(hair.name()), qPrintable(under.name()),
              qPrintable(ground.name()));
  const QColor glowAbove = shot.pixelColor(130, 30);
  check(rim.lightness() > 245 && hair.lightness() < ground.lightness() - 15 && glowAbove.lightness() < ground.lightness() - 3 &&
            std::abs(under.lightness() - glowAbove.lightness()) < 6 && layers.first()->hoverOf(wide) == 0,
        "--fl-chosen: the 3px white frame in a dark glow all round, no drop shadow under it");
  layers.first()->setHot(wide);
  pumpFor(400);
  check(window.grab().toImage().pixelColor(130, 80).lightness() < under.lightness() - 15 && layers.first()->hoverOf(wide) == 1,
        "--fl-hover: under the pointer, the 8px-dropped black shadow under it");
  layers.first()->setHot(nullptr);
  pumpFor(400);

  QFocusEvent byKeys(QEvent::FocusIn, Qt::TabFocusReason);
  QCoreApplication::sendEvent(edit, &byKeys);
  pumpFor(50);
  const QImage focused = window.grab().toImage();
  const QColor flush = focused.pixelColor(59, 160), clear = focused.pixelColor(57, 160);
  check(layers.first()->ring() == edit && std::abs(flush.hue() - feelStencilTokensNow().tileBase.hue()) < 12 && flush.saturation() > 80 &&
            clear.saturation() < 40, "Tab: a field wears no outline, 1px of the tile's green flush round its border");
  QFocusEvent byMouse(QEvent::FocusIn, Qt::MouseFocusReason);
  QCoreApplication::sendEvent(wide, &byMouse);
  check(!layers.first()->ring(), "a click on a key focuses it with no outline");
  QFocusEvent mouseEdit(QEvent::FocusIn, Qt::MouseFocusReason);
  QCoreApplication::sendEvent(edit, &mouseEdit);
  check(layers.first()->ring() == edit, "…a click in a text field outlines it, as an input's :focus-visible does");
  QFocusEvent spinIn(QEvent::FocusIn, Qt::MouseFocusReason);
  QCoreApplication::sendEvent(spin->findChild<QLineEdit*>(), &spinIn);
  check(layers.first()->ring() == spin, "…a spin box's line outlines the spin box");
  QFocusEvent spinOut(QEvent::FocusOut, Qt::MouseFocusReason);
  QCoreApplication::sendEvent(spin->findChild<QLineEdit*>(), &spinOut);
  check(!layers.first()->ring(), "…and the outline goes with the focus");

  auto* brief = new QPushButton(QStringLiteral("Brief"), &window);
  brief->setCheckable(true);
  brief->setChecked(true);
  brief->setGeometry(60, 190, 80, 26);
  brief->show();
  pumpFor(400);
  const int lifted = layers.first()->liftedCount();
  delete brief;
  check(lifted == 2 && layers.first()->liftedCount() == 1, "a key chosen later lifts too, and destroyed while lifted it leaves the layer");
  pumpFor(50);

  check(whiteShare(glyph->icon()) > 90 && glyph->icon().cacheKey() != dark.cacheKey() && feelStencilFrames()->wornGlyphs() == 1,
        "a glyph on a tile off the toolbar in the tile's white");
  check(barTile->icon().cacheKey() == dark.cacheKey(), "…the toolbar's own art left to its look");
  QImage cut(2, 1, QImage::Format_ARGB32_Premultiplied);
  cut.setPixel(0, 0, qRgba(29, 29, 29, 255));
  cut.setPixel(1, 0, feelStencilTokensNow().tileLo.rgba());
  const QImage reinked = flReinked(cut, Qt::white, feelStencilTokensNow().tileLo);
  check(QColor(reinked.pixel(0, 0)) == QColor(Qt::white) && QColor(reinked.pixel(1, 0)).rgb() == feelStencilTokensNow().tileLo.rgb() &&
            flIsOneInk(cut, feelStencilTokensNow().tileLo), "the ink re-inked, the globe's cut kept");

  const QVector<TextShadow> words = feelStencilWordShadow(wide);
  check(words.size() == 1 && words.first().at == QPointF(0, 1) && words.first().blur == 1 && words.first().color == QColor(0, 0, 0, 77),
        "a tile's words over --fl-on-tile-shadow 0 1px 1px rgba(0,0,0,.3)");
  wide->setEnabled(false);
  check(feelStencilWordShadow(wide).isEmpty(), "…a dead tile's over none");

  // A second of the stepped frame clock, the light's render landed by each next beat: loaded or not, the same frames.
  auto* floor = new Ground;
  floor->resize(200, 150);
  floor->show();
  FramePulse::setStepped(true);
  pumpFor(100);
  {
    QObject settler;
    FramePulse::instance().join(&settler, [] { feelStencilFrames()->settleSky(); return true; }, FramePulse::LATE);
    const int before = floor->paints;
    const qint64 t0 = FramePulse::now();
    QElapsedTimer cap;
    cap.start();
    while (FramePulse::now() - t0 < 1000 && cap.elapsed() < 120000) QApplication::processEvents(QEventLoop::AllEvents, 5);
    QApplication::processEvents();
    std::printf("       %d frames in a second\n", floor->paints - before);
    check(floor->paints - before >= 30, "the studio's light redrawn on every beat of the display, not 25 times a second");
  }
  FramePulse::setStepped(false);
  delete floor;

  const QIcon chip = accentSwatchIcon(QColor(0x16, 0xa3, 0x4a));
  const auto inked = [&chip](QIcon::Mode mode) { return qAlpha(chip.pixmap(QSize(16, 16), 2.0, mode).toImage().pixel(16, 16)) > 0; };
  check(!inked(QIcon::Selected) && !inked(QIcon::Normal), "no swatch on any row: a pointed or chosen one is a tile of its own colour");
  QStandardItemModel rows;
  auto* burgundy = new QStandardItem(QStringLiteral("Burgundy"));
  burgundy->setData(QStringLiteral("burgundy"), Qt::UserRole);
  rows.appendRow(burgundy);
  AccentTileDelegate tiles;
  const auto rowAt = [&](QStyle::State state, QPoint at = QPoint(110, 12)) {
    QImage img(120, 24, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::white);
    QPainter p(&img);
    QStyleOptionViewItem o;
    o.rect = img.rect();
    o.state = QStyle::State_Enabled | state;
    tiles.paint(&p, o, rows.index(0, 0));
    p.end();
    return img.pixelColor(at);
  };
  const QColor restInk = rowAt(QStyle::State_None);
  QImage restRow(120, 24, QImage::Format_ARGB32_Premultiplied);
  restRow.fill(Qt::white);
  { QPainter q(&restRow); QStyleOptionViewItem o; o.rect = restRow.rect(); o.state = QStyle::State_Enabled;
    burgundy->setIcon(accentSwatchIcon(QColor("#660033"))); tiles.paint(&q, o, rows.index(0, 0)); }
  bool chipped = false;
  for (int x = 0; x < 24; ++x) chipped |= qRed(restRow.pixel(x, 12)) < 140 && qBlue(restRow.pixel(x, 12)) < 90;
  check(!chipped && restInk != stencil::gui::accentPrimary("burgundy"), "a resting row shows its words alone, no chip");
  const QColor own = stencil::gui::accentPrimary("burgundy");
  check(rowAt(QStyle::State_MouseOver, QPoint(4, 21)) == own && rowAt(QStyle::State_Selected) == own,
        "a pointed or chosen accent row is a tile of its own colour");
  check(rowAt(QStyle::State_MouseOver, QPoint(118, 1)).lightness() > own.lightness() + 30 &&
            std::abs(rowAt(QStyle::State_MouseOver, QPoint(118, 1)).hslHue() - own.hslHue()) < 8,
        "…in focus, its own colour shines white at the top-right, never a paler colour");
  check(accentRowTileSheet().contains(QStringLiteral("QPushButton#accentRow-burgundy[lit=\"true\"] { background: qlineargradient(x1:1, y1:0, "
                                                    "x2:0, y2:1, stop:0 %1, stop:0.32 #660033").arg(flShine(QColor("#660033")).name())),
        "…and so is the logo popover's lit row, in its contrast ink");

  applyFeelStencilLook(false);
  setSkin(Skin::DEFAULT);
  check(glyph->icon().cacheKey() == dark.cacheKey() && window.findChildren<FeelStencilLift*>().isEmpty(),
        "off, the glyph's own icon given back and the layer gone");
  check(inked(QIcon::Selected), "…and off, the chosen row's swatch is back");
  check(rowAt(QStyle::State_MouseOver) != stencil::gui::accentPrimary("burgundy"), "…and every row the list's own");
  setSkin(Skin::PLAYSTENCIL);
  applyPlayStencilLook(true);
  const QImage shone = accentSwatchIcon(QColor(0xec, 0x48, 0x99), {}, true).pixmap(QSize(16, 16), 2.0).toImage();
  const QImage resting = accentSwatchIcon(QColor(0xec, 0x48, 0x99)).pixmap(QSize(16, 16), 2.0).toImage();
  check(qGray(shone.pixel(2, 14)) > 230 && qAlpha(resting.pixel(2, 14)) < 40 && qAlpha(resting.pixel(28, 28)) > 0,
        "playstencil: a lit chip in its white rim, a resting one on its drop shadow");
  applyPlayStencilLook(false);
  setSkin(Skin::DEFAULT);
}
