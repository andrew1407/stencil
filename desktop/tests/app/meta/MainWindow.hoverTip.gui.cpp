// MainWindow GUI e2e — The canvas hover tooltip hits what the browser's does (ui/tip/tooltipHover.js):
// HIT.pointRadiusPx and HIT.lineRadiusPx over the zoom, hitTest.js's point order, the topmost line; a
// huge line's rows trimmed to the screen.
// Shared ground (helpers, the loaded window, the motion pins) is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"

#include <QContextMenuEvent>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // What the tooltip shows for an image-space spot: its target key ("point:x:y", "line:i:…"), or
  // empty when it stays hidden. `immediate` is the modifier refresh, so no reveal delay to wait out.
  static QString hitAt(MainWindow& win, double ix, double iy) {
    win.parts.hoverTip.hideHoverTooltip();
    win.parts.hoverTip.onHoverDetail(ix, iy, QPoint(10, 10), Qt::NoModifier, /*immediate=*/true);
    return win.overlays.tooltip->isVisible() ? win.parts.hoverTip.hoverShownKey : QString();
  }

  static stencil::core::Line lineOf(std::vector<stencil::core::Point> points) {
    stencil::core::Line line;
    line.points = std::move(points);
    return line;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void hoverTooltipTakesTheBrowsersRadii() {
    MainWindow win(nullptr, false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QImage img(400, 300, QImage::Format_RGB32);
    img.fill(Qt::white);
    win.loadImageWithLayout(img, QJsonObject());
    win.settings.tooltipEnabled = true;   // independent of the machine's saved settings
    for (const double zoom : {1.0, 2.0}) {
      win.canvas->setLines({lineOf({{100, 150}, {300, 150}})});
      win.setZoom(zoom);
      QCOMPARE(win.canvas->getScale(), zoom);
      const double px = 1.0 / zoom;   // one screen px, in image px
      const QByteArray at = QByteArray("zoom ") + QByteArray::number(zoom);
      // A point inside HIT.pointRadiusPx (10 screen px) is labelled; past it the pointer is only on
      // its line, whose point hits pad the stroke radius by 4 image px (hitTest.js findLineAt).
      QVERIFY2(hitAt(win, 100, 150 + 9 * px) == QStringLiteral("point:100:150"), at);
      const QString past = hitAt(win, 100, 150 + 11 * px);
      QVERIFY2(!past.startsWith(QStringLiteral("point:")) && past.startsWith(QStringLiteral("line:0:")),
               qPrintable(at + " 11 px from the point: " + past));
      // A stroke inside HIT.lineRadiusPx (8 screen px) is labelled, away from both of its points.
      QVERIFY2(hitAt(win, 200, 150 + 7 * px).startsWith(QStringLiteral("line:0:")), at);
      QVERIFY2(hitAt(win, 200, 150 + 9 * px).isEmpty(), at);

      // Two strokes under the pointer: the TOPMOST (last drawn) answers.
      win.canvas->setLines({lineOf({{100, 150}, {300, 150}}), lineOf({{100, 152}, {300, 152}})});
      QVERIFY2(hitAt(win, 200, 151).startsWith(QStringLiteral("line:1:")), at);
      // Two points in reach: the first line drawn answers, not the nearer point (hitTest.js order).
      win.canvas->setLines({lineOf({{100, 150}, {300, 150}}), lineOf({{100 + 4 * px, 150}, {100, 250}})});
      QVERIFY2(hitAt(win, 100 + 3 * px, 150) == QStringLiteral("point:100:150"), at);
    }
  }

  // Only what is drawn is labelled (model/markHits.hpp): no point while points are hidden — the stroke
  // under it answers instead — no stroke while lines are, and nothing with both hidden.
  void hoverTooltipLabelsNoHiddenMark() {
    MainWindow win(nullptr, false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QImage img(400, 300, QImage::Format_RGB32);
    img.fill(Qt::white);
    win.loadImageWithLayout(img, QJsonObject());
    win.settings.tooltipEnabled = true;
    win.canvas->setLines({lineOf({{100, 150}, {300, 150}})});
    win.setZoom(1.0);
    QCOMPARE(hitAt(win, 100, 152), QStringLiteral("point:100:150"));
    win.canvas->setShowPoints(false);
    QVERIFY2(hitAt(win, 100, 152).startsWith(QStringLiteral("line:0:")), "the shown stroke answers");
    win.canvas->setShowLines(false);
    QVERIFY(hitAt(win, 100, 152).isEmpty());
    QVERIFY(hitAt(win, 200, 151).isEmpty());
    win.canvas->setShowPoints(true);
    QCOMPARE(hitAt(win, 100, 152), QStringLiteral("point:100:150"));
    QVERIFY2(hitAt(win, 200, 151).isEmpty(), "a hidden stroke is never labelled");
    win.canvas->setShowLines(true);
    QVERIFY(hitAt(win, 200, 151).startsWith(QStringLiteral("line:0:")));
  }

  // Shift over a line of 20000 points formats only the rows the screen holds: the first points, numbered
  // from 1, and a last row counting every point left out.
  void shiftOverAHugeLineShowsWhatFitsAndCountsTheRest() {
    MainWindow win(nullptr, false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QImage img(400, 300, QImage::Format_RGB32);
    img.fill(Qt::white);
    win.loadImageWithLayout(img, QJsonObject());
    win.settings.tooltipEnabled = true;
    std::vector<stencil::core::Point> zigzag;
    for (int i = 0; i < 20000; ++i) zigzag.push_back(i % 2 ? stencil::core::Point{390, 290} : stencil::core::Point{10, 10});
    win.canvas->setLines({lineOf(zigzag)});
    win.setZoom(1.0);
    win.parts.hoverTip.hideHoverTooltip();
    win.parts.hoverTip.onHoverDetail(200, 150, QPoint(10, 10), Qt::ShiftModifier, /*immediate=*/true);
    const stencil::gui::TipTable& shown = win.overlays.tooltip->shownTable();
    QVERIFY(shown.rows.size() > 2 && shown.rows.size() < 1000);
    QCOMPARE(shown.rows.first().first(), QStringLiteral("1"));
    QCOMPARE(shown.rows[shown.rows.size() - 2].first(), QString::number(shown.rows.size() - 1));
    QCOMPARE(shown.rows.last(), (QStringList{QStringLiteral("…"), QStringLiteral("%1 more").arg(20000 - (shown.rows.size() - 1))}));
  }

  // Ctrl/⌘ tapped twice over the canvas pins the coordinate readout with no key held (browser
  // ui/tip/coordLatch.js); the next press, Escape or a context menu lets go, and holding still shows it.
  void doubleTapPinsTheCoordinateTooltip() {
    MainWindow win(nullptr, false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QImage img(400, 300, QImage::Format_RGB32);
    img.fill(Qt::white);
    win.loadImageWithLayout(img, QJsonObject());
    win.settings.tooltipEnabled = true;
    win.setZoom(1.0);
    auto& tip = win.parts.hoverTip;
    QVERIFY(hitAt(win, 50, 50).isEmpty());
    tip.hideHoverTooltip();
    tip.onHoverDetail(50, 50, QPoint(10, 10), Qt::ControlModifier, /*immediate=*/true);
    QCOMPARE(tip.hoverShownKey, QStringLiteral("coords"));
    QVERIFY(tip.latch.press(Qt::Key_Control, 0) == stencil::gui::CoordLatch::Press::NONE);
    QVERIFY(tip.latch.press(Qt::Key_Control, 100) == stencil::gui::CoordLatch::Press::ON);
    QCOMPARE(hitAt(win, 50, 50), QStringLiteral("coords"));
    tip.hideHoverTooltip();
    tip.onHoverDetail(50, 50, QPoint(10, 10), Qt::AltModifier, /*immediate=*/true);
    QVERIFY2(!win.overlays.tooltip->isVisible(), "Alt still hides it");

    // Pinned, the pointer off the picture itself lets go; the far corner is still on it.
    const QSize pic = win.canvas->getImage().size();
    tip.onHoverDetail(pic.width(), pic.height(), QPoint(10, 10), Qt::NoModifier, /*immediate=*/true);
    QVERIFY(tip.latch.isOn());
    tip.onHoverDetail(-1, 50, QPoint(10, 10), Qt::NoModifier, /*immediate=*/true);
    QVERIFY2(!tip.latch.isOn(), "off the picture");
    QVERIFY(!win.overlays.tooltip->isVisible());

    // A Ctrl press waits the reveal delay (a double tap never flashes it); the pinning press cuts it short.
    tip.onHoverDetail(50, 50, QPoint(10, 10), Qt::ControlModifier, /*immediate=*/false);
    QVERIFY2(!win.overlays.tooltip->isVisible(), "a held key waits");
    tip.revealPendingNow();
    QCOMPARE(tip.hoverShownKey, QStringLiteral("coords"));
    QVERIFY(win.overlays.tooltip->isVisible());

    // Escape, a right press (the canvas menu) and a context menu let a pin go; a click only voids a first tap.
    QWidget elsewhere;
    const auto pin = [&tip] { tip.latch.press(Qt::Key_Control, 0); tip.latch.press(Qt::Key_Control, 100); };
    pin();
    QTest::keyClick(&win, Qt::Key_Escape);
    QVERIFY2(!tip.latch.isOn(), "Escape lets go");
    pin();
    QTest::mousePress(&elsewhere, Qt::RightButton);
    QVERIFY2(!tip.latch.isOn(), "a right press lets go");
    pin();
    QContextMenuEvent menu(QContextMenuEvent::Keyboard, QPoint(5, 5), elsewhere.mapToGlobal(QPoint(5, 5)));
    QApplication::sendEvent(&elsewhere, &menu);
    QVERIFY2(!tip.latch.isOn(), "a context menu lets go");
    tip.latch.press(Qt::Key_Control, 0);
    QTest::mouseClick(&elsewhere, Qt::LeftButton);
    QVERIFY2(tip.latch.press(Qt::Key_Control, 100) == stencil::gui::CoordLatch::Press::NONE, "Ctrl+click then Ctrl");

    // Two real taps pin only over the canvas; a warp the platform refuses skips the check.
    QCursor::setPos(win.mapToGlobal(QPoint(-40, -40)));
    if (!win.canvas->rect().contains(win.canvas->mapFromGlobal(QCursor::pos()))) {
      for (int i = 0; i < 2; ++i) {
        QTest::keyPress(&win, Qt::Key_Control);
        QTest::keyRelease(&win, Qt::Key_Control);
      }
      QVERIFY2(!tip.latch.isOn(), "off the canvas");
    }
    // Switching to another app takes the readout down, even one up for a held key.
    tip.onHoverDetail(50, 50, QPoint(10, 10), Qt::ControlModifier, /*immediate=*/true);
    QCOMPARE(tip.hoverShownKey, QStringLiteral("coords"));
    QApplicationStateChangeEvent away(Qt::ApplicationInactive);
    QApplication::sendEvent(qApp, &away);
    QVERIFY2(tip.hoverShownKey.isEmpty(), "gone with the app");
  }

};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.hoverTip.gui.moc"
