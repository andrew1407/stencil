// MainWindow GUI e2e — creed's glyphs under the pointer: a toolbar lens keeps its cream glyph through its motion and a
// face flip, a selector's and Open Image's glyph turn gold hovered, and a menu's check box is gold only on its hovered row.
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() {
    if (support::isCreed()) { support::setSkin(support::Skin::DEFAULT); support::applyCreedLook(false); }
  }

  // A hovered creed lens moves, then wears its own cream glyph again, not the generic white one (user report).
  void aCreedLensGetsItsOwnGlyphBackAfterItsMotion() {
    const auto motion = withMotion();
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    QToolButton* lens = nullptr;
    for (QToolButton* b : win.findChild<QToolBar*>("mainToolbar")->findChildren<QToolButton*>())
      if (b->isVisible() && b->isEnabled() && b->defaultAction() == win.acts.settings) lens = b;
    QVERIFY(lens);
    QEnterEvent enter(QPointF(4, 4), QPointF(), QPointF());
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(lens, &enter);   // hovered before the skin: its runner outlives the glyph swap
    QCoreApplication::sendEvent(lens, &leave);
    win.parts.theme.toggleCreed();
    const qint64 rest = lens->icon().cacheKey();
    QCoreApplication::sendEvent(lens, &enter);
    QTRY_VERIFY2(lens->icon().cacheKey() != rest, "the lens moves under the pointer");
    QCoreApplication::sendEvent(lens, &leave);
    QTRY_COMPARE(lens->icon().cacheKey(), rest);
    win.parts.theme.toggleCreed();
  }

  // A face flip re-tints the macOS menu bar and pushed the generic white glyph back onto every lens (user report).
  void aCreedLensKeepsItsCreamGlyphThroughAFaceFlip() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    win.parts.theme.toggleCreed();
    for (int flip = 0; flip < 2; ++flip) {
      win.acts.theme->trigger();
      QTest::qWait(50);
      int lenses = 0;
      for (QToolButton* b : win.findChild<QToolBar*>("mainToolbar")->findChildren<QToolButton*>()) {
        if (!b->isVisible() || !b->isEnabled() || b->isChecked() || b->objectName() == QLatin1String("drawFaceBtn")) continue;
        const QImage im = b->icon().pixmap(QSize(18, 18), 2.0).toImage();
        int lit = 0, white = 0;
        for (int y = 0; y < im.height(); ++y)
          for (int x = 0; x < im.width(); ++x)
            if (const QColor c = im.pixelColor(x, y); c.alpha() > 230 && c.lightness() > 150) { ++lit; white += c.blue() > 235; }
        if (lit == 0) continue;
        ++lenses;
        QVERIFY2(white * 2 < lit, qPrintable(b->toolTip() + ": a white glyph, not the lens's cream"));
      }
      QVERIFY(lenses > 10);
    }
    win.parts.theme.toggleCreed();
  }

  // tiles.css :hover .ic: a selector's glyph turns gold under the pointer and back off it (user report).
  void aCreedSelectorsGlyphTurnsGoldUnderThePointer() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    win.parts.theme.toggleCreed();
    QComboBox* crop = nullptr;
    for (QComboBox* c : win.findChild<QToolBar*>("mainToolbar")->findChildren<QComboBox*>())
      if (c->isVisible() && c->currentIndex() >= 0 && !c->itemIcon(c->currentIndex()).isNull()) crop = c;
    QVERIFY(crop);
    const int at = crop->currentIndex();
    const auto warmth = [&] {
      const QImage im = crop->itemIcon(at).pixmap(crop->iconSize(), 2.0).toImage();
      int warm = 0;
      for (int y = 0; y < im.height(); ++y)
        for (int x = 0; x < im.width(); ++x) warm += qAlpha(im.pixel(x, y)) > 200 && qRed(im.pixel(x, y)) > qBlue(im.pixel(x, y)) + 60;
      return warm;
    };
    crop->setAttribute(Qt::WA_UnderMouse, true);   // Qt marks the widget before it sends the Enter
    QEnterEvent enter(QPointF(4, 4), QPointF(), QPointF());
    QCoreApplication::sendEvent(crop, &enter);
    QTRY_VERIFY2(warmth() > 0, "hovered, the glyph is gold");
    crop->setAttribute(Qt::WA_UnderMouse, false);
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(crop, &leave);
    QTRY_COMPARE(warmth(), 0);
    win.parts.theme.toggleCreed();
  }

  // windows.css .ctx-check: a menu's check box pale at rest, gold on the row under the pointer (user report).
  void aCreedMenuCheckGoesGoldOnlyOnItsHoveredRow() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    win.parts.theme.toggleCreed();
    QAction* check = win.acts.showPoints;
    QVERIFY(check->isChecked());
    const auto warmth = [&](QIcon::Mode mode) {
      const QImage im = check->icon().pixmap(QSize(16, 16), 2.0, mode, QIcon::On).toImage();
      int warm = 0;
      for (int y = 0; y < im.height(); ++y)
        for (int x = 0; x < im.width(); ++x) warm += qAlpha(im.pixel(x, y)) > 200 && qRed(im.pixel(x, y)) > qBlue(im.pixel(x, y)) + 60;
      return warm;
    };
    QCOMPARE(warmth(QIcon::Normal), 0);
    QVERIFY2(warmth(QIcon::Selected) > 0, "its hovered row's box is gold");
    win.parts.theme.toggleCreed();
  }

  // tiles.css #load-image-btn: the worded keycap's glyph is its label's white, gold only under the pointer (user report).
  void aCreedOpenImageGlyphIsGoldOnlyHovered() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    win.parts.theme.toggleCreed();
    QToolButton* open = win.findChild<QToolButton*>("openImageBtn");
    QVERIFY(open && open->isVisible());
    const auto warmth = [&] {
      const QImage im = open->grab().toImage();
      int warm = 0;
      for (int y = 0; y < im.height(); ++y)
        for (int x = 0; x < im.height(); ++x)   // the glyph's end: the square at the left edge
          warm += qAlpha(im.pixel(x, y)) > 200 && qRed(im.pixel(x, y)) > qBlue(im.pixel(x, y)) + 60 && qRed(im.pixel(x, y)) > 150;
      return warm;
    };
    const int rim = warmth();   // the gold rim alone
    open->setAttribute(Qt::WA_UnderMouse, true);
    QVERIFY2(warmth() > rim + 20, "hovered, the glyph turns gold");
    open->setAttribute(Qt::WA_UnderMouse, false);
    win.parts.theme.toggleCreed();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.creedGlyphs.gui.moc"
