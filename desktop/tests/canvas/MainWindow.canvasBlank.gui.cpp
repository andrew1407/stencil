// MainWindow GUI e2e — The blank image card: its hover shimmer, and that it is the only click target; a
// blank recoloured its own colour is left as it is.
// Shared ground (helpers, the loaded window, the motion pins) is in MainWindow.gui.hpp.
#include "../MainWindow.gui.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // The blank-image card gets the browser's glass sweep on hover (layout.css ui-shimmer):
  // a light band crossing it once. Asserts the band genuinely MOVES, not just appears.
  void blankImageCardShimmersOnHover() {
    MainWindow win;
    win.resize(900, 900);   // the view under the ribbon and panels must hold the card whole
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    // A pixel test owns its palette: on the LIGHT theme the card's dashed border is paler than
    // its accent fill, so the brightest-pixel search locks onto the border. Not persisted.
    {
      Settings s = win.settings;
      s.themeMode = QStringLiteral("dark");
      win.applySettings(s, /*persist=*/false);
      settleLayout(&win, 60);
    }
    win.canvas->clearImage();
    win.refreshActions();
    QVERIFY(waitForIdleCard(win));   // past the clear-dust hold that hides the card
    // Brightest column of the card's mid row — where the band is right now.
    const auto bandX = [&] {
      const QImage im = win.canvas->grab().toImage();
      const QColor ground = im.pixelColor(0, im.height() / 2);   // canvas backdrop
      const auto offCard = [&](const QColor& c) {
        return qAbs(c.red() - ground.red()) + qAbs(c.green() - ground.green())
             + qAbs(c.blue() - ground.blue()) < 40;
      };
      // Sample just under the card's top edge: the glyph and label sit lower and their
      // white ink would win the brightest-pixel search every time.
      int top = -1, bottom = -1;
      for (int yy = 0; yy < im.height(); ++yy)
        if (!offCard(im.pixelColor(im.width() / 2, yy))) { if (top < 0) top = yy; bottom = yy; }
      if (top < 0) return -1;
      const int y = top + (bottom - top) / 8;
      // The card's horizontal span on that row, inset past the dashed border — which is
      // lighter than the fill and would win the search at a fixed position every time.
      int left = -1, right = -1;
      for (int x = 0; x < im.width(); ++x)
        if (!offCard(im.pixelColor(x, y))) { if (left < 0) left = x; right = x; }
      if (left < 0 || right - left < 24) return -1;
      int best = -1;
      double brightest = -1;
      for (int x = left + 6; x <= right - 6; ++x) {
        const QColor c = im.pixelColor(x, y);
        const double lum = c.redF() + c.greenF() + c.blueF();
        if (lum > brightest) { brightest = lum; best = x; }   // the band is the palest part
      }
      return best;
    };
    const QPoint c(win.canvas->width() / 2, win.canvas->height() / 2);
    QMouseEvent move(QEvent::MouseMove, QPointF(c), win.canvas->mapToGlobal(c),
                     Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(win.canvas, &move);
    // Off the sweep's own progress, not the clock: its middle is over the card from 0.33 to 0.70.
    const auto reached = [&](double p) {
      QTRY_VERIFY(win.canvas->property("idleSweepProgress").toDouble() >= p);
    };
    reached(0.36);
    const int first = bandX();
    reached(0.55);
    const int second = bandX();
    QVERIFY2(second > first,
             qPrintable(QString("the sweep does not travel: %1 then %2").arg(first).arg(second)));
  }

  // A hover from before a picture came in never lights the card it leaves behind (user report): a modal
  // between them can swallow the Leave, so only a pointer that moves onto the card again lights it.
  void blankImageCardArrivesUnlitAfterAnEarlierHover() {
    const auto motion = withMotion();
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(900, 900);   // the view under the ribbon and panels must hold the card whole
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.canvas->clearImage();
    win.refreshActions();
    QVERIFY(waitForIdleCard(win));
    const QPoint c = win.canvas->mapFromGlobal(win.canvas->idleCardGlobalRect().center());
    QMouseEvent move(QEvent::MouseMove, QPointF(c), win.canvas->mapToGlobal(c),
                     Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(win.canvas, &move);
    QTRY_VERIFY(win.canvas->property("idleHoverT").toDouble() > 0.99);
    win.openPathFromOS(guiTestImage());   // no move or Leave reaches the canvas on the way
    settle([&win] { return win.canvas->hasImage(); }, 5000);
    QVERIFY(win.canvas->hasImage());
    win.canvas->clearImage();
    QVERIFY(waitForIdleCard(win));
    QTest::qWait(250);
    QTRY_COMPARE(win.canvas->property("idleHoverT").toDouble(), 0.0);
  }

  // "＋ Blank image" is a BUTTON, not the whole empty page: only the card's own rect clicks,
  // and only over it is the cursor a hand.
  void blankImageCardIsTheOnlyClickTarget() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1100, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    CanvasWidget* canvas = win.canvas;
    QVERIFY(canvas && !canvas->hasImage());
    canvas->grab();   // painting the card is what computes its rect
    const QRect cardGlobal = canvas->idleCardGlobalRect();
    QVERIFY2(cardGlobal.isValid(), "the idle card was never painted");
    const QRect card(canvas->mapFromGlobal(cardGlobal.topLeft()), cardGlobal.size());
    QVERIFY2(canvas->rect().contains(card), "the card must sit inside the canvas");

    // Any creator dialog that opens is closed at once (it would block on exec), and
    // counted — a dialog appearing IS the observable "it created a blank image" step.
    int dialogs = 0;
    QTimer watchdog;
    connect(&watchdog, &QTimer::timeout, &win, [&] {
      if (QWidget* modal = QApplication::activeModalWidget()) {
        ++dialogs;
        modal->close();
      }
    });
    watchdog.start(20);

    QSignalSpy asked(canvas, &CanvasWidget::blankImageRequested);
    // A click is a press and a release; the card fires on the release, as a button does.
    const auto clickAt = [&](const QPoint& p, const QPoint& releaseAt) {
      QMouseEvent press(QEvent::MouseButtonPress, QPointF(p), canvas->mapToGlobal(p),
                        Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
      QApplication::sendEvent(canvas, &press);
      QMouseEvent release(QEvent::MouseButtonRelease, QPointF(releaseAt), canvas->mapToGlobal(releaseAt),
                          Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
      QApplication::sendEvent(canvas, &release);
      QTest::qWait(60);
    };
    const auto clickOn = [&](const QPoint& p) { clickAt(p, p); };
    const auto moveTo = [&](const QPoint& p) {
      QMouseEvent move(QEvent::MouseMove, QPointF(p), canvas->mapToGlobal(p), Qt::NoButton,
                       Qt::NoButton, Qt::NoModifier);
      QApplication::sendEvent(canvas, &move);
    };

    // ── OUTSIDE the card: bare page, in every direction that exists ──
    QList<QPoint> outside;
    for (const QPoint& p : {QPoint(4, 4),
                            QPoint(canvas->width() - 4, 4),
                            QPoint(4, canvas->height() - 4),
                            QPoint(canvas->width() - 4, canvas->height() - 4),
                            QPoint(canvas->width() / 2, card.top() - 12),
                            QPoint(card.left() - 12, card.center().y()),
                            QPoint(card.right() + 12, card.center().y()),
                            QPoint(canvas->width() / 2, card.bottom() + 12)})
      if (canvas->rect().contains(p) && !card.contains(p)) outside << p;
    QVERIFY2(outside.size() >= 4, "not enough bare-canvas points to test");
    for (const QPoint& p : outside) {
      moveTo(p);
      QVERIFY2(canvas->cursor().shape() != Qt::PointingHandCursor,
               qPrintable(QString("hand cursor on bare canvas at %1,%2").arg(p.x()).arg(p.y())));
      clickOn(p);
      QVERIFY2(asked.isEmpty(),
               qPrintable(QString("a click on bare canvas at %1,%2 asked for a blank image")
                              .arg(p.x()).arg(p.y())));
      QVERIFY2(dialogs == 0, "a click on bare canvas opened the blank-image creator");
      QVERIFY2(!canvas->hasImage(), "a click on bare canvas created an image");
    }

    // ── ON the card: the button works, cursor and all ──
    moveTo(card.center());
    QCOMPARE(canvas->cursor().shape(), Qt::PointingHandCursor);
    // Pressed on it but released off it is no click, as on any button.
    clickAt(card.center(), outside.first());
    QVERIFY2(asked.isEmpty(), "a press on the card released off it asked for a blank image");
    clickOn(card.center());
    QCOMPARE(asked.size(), 1);
    QTRY_VERIFY2(dialogs >= 1, "clicking the card did not open the blank-image creator");
    // …and its edges belong to it too (one pixel inside each corner).
    asked.clear();
    clickOn(card.topLeft() + QPoint(2, 2));
    QCOMPARE(asked.size(), 1);
    watchdog.stop();
    QTest::qWait(50);
    beat();
  }


  // Picking a blank's own colour again changes nothing: no redraw, and so no picture re-sent to a server.
  void recolouringABlankItsOwnColourChangesNothing() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1000, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.parts.sourceOpener.createBlankImage(QColor("#336699"), 200, 150);
    QTRY_VERIFY(win.canvas->hasImage());
    const qint64 shown = win.canvas->getImage().cacheKey();
    win.projectHost.flows.applyBlankColor(QColor("#336699"));
    QCOMPARE(win.canvas->getImage().cacheKey(), shown);
    win.projectHost.flows.applyBlankColor(QColor("#ff0000"));
    QTRY_VERIFY(win.canvas->getImage().cacheKey() != shown);
    QCOMPARE(win.canvas->getImage().pixelColor(5, 5), QColor("#ff0000"));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.canvasBlank.gui.moc"
