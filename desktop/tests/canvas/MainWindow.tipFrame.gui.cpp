// MainWindow GUI e2e — the canvas hover tip wears one frame in every skin (browser controls.css .tooltip and each skin's
// .tooltip rule): between its rim and its table only the box's own ground, no second outline inside the first.
#include "../MainWindow.gui.hpp"
#include "CanvasTooltip.hpp"
#include "skinPrefs.hpp"
#include "../../src/support/skin/skinAppliers.hpp"
#include "../../src/support/menu/popupSlide.hpp"

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static void dress(MainWindow& win, const char* word) {
    if (!*word) return;
    QTest::keyClicks(QApplication::focusWidget() ? QApplication::focusWidget() : &win, QString::fromLatin1(word));
    QTest::qWait(400);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() {
    if (stencil::support::isVice()) stencil::support::applyViceLook(false);
    if (stencil::support::isRetrowave()) stencil::support::applyRetrowaveLook(false);
    if (stencil::support::isAqua()) stencil::support::applyAquaLook(false);
    if (stencil::support::isWebcore()) stencil::support::applyWebcoreLook(false);
    stencil::support::setSkin(stencil::support::Skin::DEFAULT);
  }

  void theTipHasOneFrame() {
    for (const char* word : {"", "retrowave", "somefruitcompany", "webcore", "bewisenovice"})
      for (const char* face : {"dark", "light"}) {
        MainWindow win(nullptr, /*restoreLast=*/false);
        win.settings.themeMode = QString::fromLatin1(face);
        win.applySettings(win.settings, /*persist=*/false);
        win.resize(1100, 760);
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));
        dress(win, word);
        stencil::gui::CanvasTooltip* tip = win.overlays.tooltip;
        tip->restyle();
        tip->setTable({{"Coordinate", "X", "Y"}, {{"Pixel", "479", "41"}, {"Page (in)", "7.74", "0.66"}}});
        QVERIFY2(tip->windowFlags() & Qt::NoDropShadowWindowHint, "the system's shadow rims the tip's window inside its own light");
        const QImage shot = tip->grab().toImage();
        const QString where = QStringLiteral("%1 %2").arg(QLatin1String(*word ? word : "plain"), QLatin1String(face));
        if (qEnvironmentVariableIsSet("STENCIL_COMPARE_DIR"))
          shot.save(qEnvironmentVariable("STENCIL_COMPARE_DIR") + QStringLiteral("/tip-%1.png").arg(where).replace(' ', '-'));
        const qreal dpr = shot.devicePixelRatio();
        const QRect box = tip->tableLayout().box, table = tip->tableLayout().table;
        const int y = qRound((table.top() + table.height() / 2) * dpr);
        const QColor ground = shot.pixelColor(qRound((table.left() - 2) * dpr), y);
        // From just inside the rim (3px in) to the table's own line: the ground alone.
        for (int x = qRound((box.left() + 3) * dpr); x < qRound((table.left() - 1) * dpr); ++x)
          QVERIFY2(shot.pixelColor(x, y) == ground,
                   qPrintable(where + QStringLiteral(": a second edge at x %1 (%2 on %3)").arg(x).arg(shot.pixelColor(x, y).name(), ground.name())));
        cleanup();
      }
  }

  // Under Neon the tip's arrival traces the tip's own box, not the wider window its light needs (browser #tooltip).
  void theNeonArrivalIsTheTipsSize() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1100, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dress(win, "retrowave");
    stencil::gui::CanvasTooltip* tip = win.overlays.tooltip;
    tip->restyle();
    tip->setTable({{"Coordinate", "X", "Y"}, {{"Pixel", "479", "41"}, {"Page (in)", "7.74", "0.66"}}});
    tip->showAt(win.mapToGlobal(QPoint(300, 300)));
    const QRect box(tip->mapToGlobal(tip->tableLayout().box.topLeft()), tip->tableLayout().box.size());
    QVERIFY(box.size() != tip->size());
    QCOMPARE(stencil::support::pourFrame(tip->property(stencil::support::PAINTED_BOX_PROPERTY).toRect(), tip->geometry()), box);
    tip->dismiss();
  }

  // tooltipHover.js decideHover: ⌘/Ctrl over the picture is ONE target, so the tip stays up and follows the pointer,
  // its numbers rewritten in place; it arrives once, on the hidden → shown edge, and goes when the key is let go.
  void theCoordsTipFollowsWhileTheKeyIsHeld() {
    for (const char* mode : {"particles", "neon", "transition"}) {
      const auto motion = withMotion();
      MainWindow win(nullptr, /*restoreLast=*/false);
      win.settings.motionMode = QString::fromLatin1(mode);
      win.settings.tooltipEnabled = true;
      win.applySettings(win.settings, /*persist=*/false);
      CanvasWidget* canvas = openLoaded(win);
      QVERIFY(canvas && canvas->hasImage());
      QTest::qWait(900);   // the picture's own arrival
      stencil::gui::CanvasTooltip* tip = win.overlays.tooltip;
      int shows = 0, hides = 0;
      struct Count : QObject {
        int &shows, &hides;
        Count(int& s, int& h) : shows(s), hides(h) {}
        bool eventFilter(QObject*, QEvent* e) override {
          if (e->type() == QEvent::Show) ++shows;
          if (e->type() == QEvent::Hide) ++hides;
          return false;
        }
      } count(shows, hides);
      tip->installEventFilter(&count);
      const Qt::KeyboardModifier key = QLatin1String(mode) == QLatin1String("neon") ? Qt::MetaModifier : Qt::ControlModifier;
      const QPoint start = canvas->rect().center() - QPoint(60, 40);
      QCursor::setPos(canvas->mapToGlobal(start + QPoint(140, 90)));   // where the last move ends; offscreen a warp is a bare move
      QTest::qWait(30);
      QStringList seen;
      for (int k = 0; k < 24; ++k) {
        const QPoint at = start + QPoint(5 * k, 3 * k);
        QMouseEvent move(QEvent::MouseMove, QPointF(at), QPointF(canvas->mapToGlobal(at)), Qt::NoButton, Qt::NoButton, key);
        QApplication::sendEvent(canvas, &move);
        QTest::qWait(k == 0 ? 400 : 40);
        QVERIFY2(tip->isVisible(), qPrintable(QStringLiteral("%1: the tip left at move %2").arg(mode).arg(k)));
        seen << tip->shownTable().rows.value(0).value(1);
      }
      QCOMPARE(shows, 1);
      QCOMPARE(hides, 0);
      QVERIFY2(seen.removeDuplicates() < 20, "the numbers were not rewritten as the pointer moved");
      QTest::qWait(500);   // past the entrance's hold, a move places the tip by the pointer
      const QPoint last = start + QPoint(140, 90);
      QMouseEvent move(QEvent::MouseMove, QPointF(last), QPointF(canvas->mapToGlobal(last)), Qt::NoButton, Qt::NoButton, key);
      QApplication::sendEvent(canvas, &move);
      QTest::qWait(30);
      const QPoint boxAt = tip->mapToGlobal(tip->tableLayout().box.topLeft());
      QVERIFY2((boxAt - canvas->mapToGlobal(last)).manhattanLength() < 80, "the tip did not follow the pointer");
      // A Leave with the pointer still on the picture is the arrival's own window passing over it (cocoa): it stays.
      QEvent over(QEvent::Leave);
      QApplication::sendEvent(canvas, &over);
      QTest::qWait(700);   // past any fade-out
      QVERIFY2(tip->isVisible() && shows == 1 && hides == 0, qPrintable(QStringLiteral("%1: a passing window hid the tip").arg(mode)));
      win.parts.hoverTip.onHoverDetail(1, 1, canvas->mapToGlobal(last), Qt::NoModifier, /*immediate=*/true);   // the key let go
      QTRY_VERIFY_WITH_TIMEOUT(!tip->isVisible(), 2000);
      QApplication::sendEvent(canvas, &move);
      QTRY_VERIFY_WITH_TIMEOUT(tip->isVisible(), 2000);
      QCursor::setPos(win.mapToGlobal(QPoint(-50, -50)));   // the pointer really gone
      QEvent gone(QEvent::Leave);
      QApplication::sendEvent(canvas, &gone);
      QTRY_VERIFY_WITH_TIMEOUT(!tip->isVisible(), 2000);
      tip->removeEventFilter(&count);
    }
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.tipFrame.gui.moc"
