// MainWindow GUI e2e — feelstencil's tiles: a hovered toolbar tile is lifted, an off-toolbar tile glyph wears the tile
// ink, and the keys wear the browser's inks. Its and playstencil's session rows are MainWindow.skinSessions.gui.
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"
#include "theme.hpp"
#include "iconSet.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/playstencil/config.hpp"
#include "../../../src/support/playstencil/frames.hpp"
#include "../../../src/support/playstencil/sheet.hpp"
#include "../../../src/support/feelstencil/config.hpp"
#include "../../../src/support/feelstencil/frames.hpp"
#include "../../../src/support/feelstencil/lift.hpp"
#include "../../../src/support/feelstencil/sheet.hpp"

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() {
    prepareGuiTestCase();
    for (const QString& name : {support::playStencilConfig().projectName, support::feelStencilConfig().projectName})
      forgetProjectsNamed(name.toLower());   // lower case, as it compares
    stencil::gui::fileStore::saveSkin(QString(), nullptr);
  }
  void cleanup() {
    if (support::isPlayStencil()) { support::setSkin(support::Skin::DEFAULT); support::applyPlayStencilLook(false); }
    if (support::isFeelStencil()) { support::setSkin(support::Skin::DEFAULT); support::applyFeelStencilLook(false); }
    support::clearMotionOverride();
    support::clearForcedDark();
  }

  // tiles.css :hover: a hovered feelstencil toolbar tile is lifted over its neighbours, and let go when the pointer leaves.
  void aHoveredFeelStencilTileIsLifted() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    openLoaded(win);
    win.parts.theme.toggleFeelStencil();
    QToolButton* tile = nullptr;
    for (QToolButton* b : win.findChild<QToolBar*>("mainToolbar")->findChildren<QToolButton*>())
      if (!tile && b->isVisible() && b->isEnabled() && support::FeelStencilLift::isSmallTile(b)) tile = b;
    QVERIFY(tile);
    QEnterEvent enter(QPointF(4, 4), QPointF(), QPointF());
    QCoreApplication::sendEvent(tile, &enter);
    QTest::qWait(50);
    support::FeelStencilLift* layer = support::feelStencilFrames()->liftOf(&win);
    QCOMPARE(layer->hot(), static_cast<QWidget*>(tile));
    const QImage lifted = win.grab(layer->reach(tile)).toImage();
    QVERIFY(!lifted.isNull());
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(tile, &leave);
    QVERIFY(!layer->hot());
    win.parts.theme.toggleFeelStencil();
    QVERIFY(win.findChildren<support::FeelStencilLift*>().isEmpty());
  }

  // tiles.css .ic: a glyph on a tile off the toolbar (the panel's chevron) in the tile's ink, its own art back after.
  void aFeelStencilTileGlyphWearsTheTileInk() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    openLoaded(win);
    auto* chevron = win.findChild<QToolButton*>("panelCollapseBtn");
    QVERIFY(chevron);
    win.parts.theme.toggleFeelStencil();
    chevron->grab();
    const QImage glyph = chevron->icon().pixmap(QSize(16, 16), 2.0).toImage();
    int inked = 0, white = 0;
    for (int y = 0; y < glyph.height(); ++y)
      for (int x = 0; x < glyph.width(); ++x)
        if (qAlpha(glyph.pixel(x, y)) > 200) { ++inked; white += qGray(qUnpremultiply(glyph.pixel(x, y))) > 240; }
    QVERIFY2(inked > 0 && white * 10 > inked * 9, "the chevron white on its green tile");
    QVERIFY(support::feelStencilFrames()->wornGlyphs() >= 1);
    win.parts.theme.toggleFeelStencil();
    QVERIFY(!support::feelStencilFrames());
  }

  // tiles.css: the Controls pill's word and chevron white on the tile (never the window's black); settings.css keeps a
  // washed-out Settings key's outline (incognito, locked once a picture is open).
  void feelStencilKeysWearTheBrowsersInks() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    openLoaded(win);
    win.parts.theme.toggleFeelStencil();
    const QImage pill = win.tools.controlsPill->grab().toImage().convertToFormat(QImage::Format_ARGB32);
    int dark = 0;
    for (int y = 0; y < pill.height(); ++y)
      for (int x = 0; x < pill.width(); ++x) dark += QColor::fromRgba(pill.pixel(x, y)).lightness() < 60;
    QCOMPARE(dark, 0);
    QToolButton* incognito = nullptr;
    for (QToolButton* b : win.findChildren<QToolButton*>()) if (b->defaultAction() == win.acts.incognito && b->isVisible()) incognito = b;
    QVERIFY(incognito && !incognito->isEnabled());
    const QImage key = incognito->grab().toImage();
    QVERIFY2(key.pixel(key.width() / 2, 0) != key.pixel(key.width() / 2, 3), "an outline rims the washed-out key");
    win.parts.theme.toggleFeelStencil();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.feelStencilTiles.gui.moc"
