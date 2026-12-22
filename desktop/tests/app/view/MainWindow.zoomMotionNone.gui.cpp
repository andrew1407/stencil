// MainWindow GUI e2e — under interface motion None no zoom glides (browser zoom/animation.js under motion none):
// the fullscreen handoff and Fit land at once, the steps and the typed zoom too; any other motion still plays them.
#include "../../MainWindow.gui.hpp"
#include "zoomPan.hpp"

#include <QElapsedTimer>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static void openIn(MainWindow& win, const char* motion) {
    win.resize(1400, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.settings.motionMode = QString::fromLatin1(motion);
    win.applySettings(win.settings, /*persist=*/false);
    QImage img(60, 40, QImage::Format_RGB32);
    img.fill(Qt::darkCyan);
    win.loadImageWithLayout(img, QJsonObject());
    settleLayout(&win, 150);
  }
  // The scale each frame for `ms`, and whether a zoom animation stood in any of them.
  static QList<double> watch(MainWindow& win, int ms, bool* animated) {
    QList<double> seen;
    for (QElapsedTimer t; !t.isValid() || t.elapsed() < ms;) {
      if (!t.isValid()) t.start();
      *animated |= win.parts.fullscreen.state.zoomAnim != nullptr || win.parts.view.fitAnim != nullptr;
      seen << win.canvas->getScale();
      QTest::qWait(16);
    }
    return seen;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void underNoneTheFullscreenZoomStands() {
    const auto pin = withMotion();
    MainWindow win(nullptr, /*restoreLast=*/false);
    openIn(win, "none");
    win.setZoom(1.5);
    const double chosen = win.canvas->getScale();
    win.parts.fullscreen.toggleFullscreen();
    bool animated = false;
    const QList<double> seen = watch(win, 600, &animated);
    QVERIFY2(!animated, "motion None started a zoom animation");
    for (double s : seen) QVERIFY2(std::abs(s - chosen) < 1e-6, qPrintable(QStringLiteral("the zoom passed %1 on its way to %2").arg(s).arg(chosen)));
    win.parts.fullscreen.toggleFullscreen();
  }

  void underAnyOtherMotionTheFullscreenZoomPlays() {
    const auto pin = withMotion();
    MainWindow win(nullptr, /*restoreLast=*/false);
    openIn(win, "water");
    win.setZoom(1.5);
    win.parts.fullscreen.toggleFullscreen();
    bool animated = false;
    watch(win, 600, &animated);
    QVERIFY2(animated, "the fullscreen handoff no longer glides under water");
    settle([&] { return !win.parts.fullscreen.state.zoomAnim; }, 1500);
    win.parts.fullscreen.toggleFullscreen();
  }

  // Fit, the ± steps and a typed zoom each land in the same turn.
  void underNoneEveryZoomLandsAtOnce() {
    const auto pin = withMotion();
    MainWindow win(nullptr, /*restoreLast=*/false);
    openIn(win, "none");
    win.setZoom(2.5);
    win.parts.view.zoomToFit();
    QVERIFY2(!win.parts.view.fitAnim, "Fit glided under None");
    QCOMPARE(win.canvas->getScale(), stencil::core::clampScale(win.parts.view.fitScale()));
    const double before = win.canvas->getScale();
    win.acts.zoomIn->trigger();
    QVERIFY2(std::abs(win.canvas->getScale() - before * stencil::core::ZOOM_CLICK_FACTOR) < 1e-9, "+ did not land in the same turn");
    win.acts.zoomOut->trigger();
    QVERIFY2(std::abs(win.canvas->getScale() - before) < 1e-9, "− did not land in the same turn");
    win.setZoom(3.0);
    QCOMPARE(win.canvas->getScale(), 3.0);
    bool animated = false;
    watch(win, 200, &animated);
    QVERIFY(!animated);
  }

  // A double-click on the picture or on its margin fits as the Fit button does: eased, unless motion is None.
  static void doubleClickOn(QWidget* target, QPoint at) { QTest::mouseDClick(target, Qt::LeftButton, Qt::NoModifier, at); }
  void aDoubleClickFitGlidesUnlessMotionIsNone() {
    const auto pin = withMotion();
    for (const char* motion : {"water", "none"}) {
      MainWindow win(nullptr, /*restoreLast=*/false);
      openIn(win, motion);
      const bool none = QByteArray(motion) == "none";
      for (QWidget* target : {static_cast<QWidget*>(win.canvas), win.scroll->viewport()}) {
        win.setZoom(2.5);
        settleLayout(&win, 50);
        const QPoint at = target == win.canvas ? QPoint(5, 5) : QPoint(target->width() - 3, target->height() - 3);
        doubleClickOn(target, at);
        const bool gliding = win.parts.view.fitAnim != nullptr;
        QVERIFY2(gliding != none, qPrintable(QStringLiteral("%1 on the %2: a double-click fit %3").arg(QLatin1String(motion),
                 target == win.canvas ? QStringLiteral("picture") : QStringLiteral("margin"), gliding ? QStringLiteral("glided") : QStringLiteral("snapped"))));
        settle([&] { return !win.parts.view.fitAnim; }, 10000);
        QCOMPARE(win.canvas->getScale(), stencil::core::clampScale(win.parts.view.fitScale()));
      }
    }
  }

};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.zoomMotionNone.gui.moc"
