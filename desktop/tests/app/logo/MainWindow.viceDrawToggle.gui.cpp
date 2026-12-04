// MainWindow GUI e2e — the draw toggle's words under vice against the browser's (css/vice/tiles.css #draw-toggle.active,
// the face swap's opacity fade): pink on the green bar at rest, following the accent, and never a bare black drop mid-swap.
#include "../../MainWindow.gui.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/theme/faceSwap.hpp"
#include "../../../src/support/vice/inks.hpp"
#include "toolbarMetrics.hpp"

#include <QToolButton>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static void dressVice(MainWindow& win) {
    if (support::isVice()) return;   // the word toggles: a second window would take vice off
    win.settings.motionMode = "water";
    win.applySettings(win.settings, /*persist=*/true);
    QTest::qWait(30);
    QTest::keyClicks(QApplication::focusWidget() ? QApplication::focusWidget() : &win, QStringLiteral("bewisenovice"));
    QTest::qWait(300);
    // With motion on, the word floods in vice's Neon: the faces are read once it has landed.
    QTRY_VERIFY_WITH_TIMEOUT(win.findChildren<QWidget*>(QString::fromLatin1(ThemeSwapOverlay::OBJECT_NAME)).isEmpty(), 6000);
  }
  // The words' half of the tile, past the glyph and its air.
  static QImage caption(MainWindow& win, QToolButton* btn) {
    const int from = stencil::gui::FACE_PAD_X_PX + btn->iconSize().width();
    const QRect r(btn->mapTo(&win, QPoint(from, 0)), QSize(btn->width() - from, btn->height()));
    return win.grab(r).toImage().scaled(r.size());
  }
  static int near(const QImage& img, const QColor& to, int tol) {
    int n = 0;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x)
        if (const QColor c = img.pixelColor(x, y);
            std::abs(c.red() - to.red()) + std::abs(c.green() - to.green()) + std::abs(c.blue() - to.blue()) < tol) ++n;
    return n;
  }
  static int dark(const QImage& img) { return near(img, QColor(8, 4, 8), 70); }
  static void save(const QImage& img, const QString& name) {
    if (qEnvironmentVariableIsSet("STENCIL_COMPARE_DIR")) img.save(qEnvironmentVariable("STENCIL_COMPARE_DIR") + '/' + name);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() {
    if (support::isVice()) support::applyViceLook(false);
    support::setSkin(support::Skin::DEFAULT);
  }

  // tiles.css: the chosen tile's words are the accent's pink, the idle one's the ink; a grass accent greens the pink.
  void theRunningToggleSaysItInPink() {
    for (const char* accent : {"pink", "grass"}) {
      MainWindow win(nullptr, /*restoreLast=*/false);
      win.resize(1400, 900);
      openLoaded(win);
      dressVice(win);
      win.settings.accentColor = QString::fromLatin1(accent);
      win.applySettings(win.settings, /*persist=*/true);
      QTest::qWait(100);
      QVERIFY(support::isVice());
      QToolButton* btn = win.tools.startDrawBtn;
      win.acts.startDraw->trigger();
      QTest::qWait(150);
      QCOMPARE(btn->property("drawToggle").toString(), QStringLiteral("on"));
      const QColor pink = support::viceTokensNow().pink, ink = support::viceTokensNow().ink;
      const QImage on = caption(win, btn);
      save(on.scaled(on.size() * 4), QStringLiteral("draw-toggle-on-%1-desktop.png").arg(accent));
      QVERIFY2(near(on, pink, 60) > 20, qPrintable(QStringLiteral("%1: %2 pink pixels").arg(accent).arg(near(on, pink, 60))));
      QVERIFY2(near(on, ink, 40) < 4, qPrintable(QStringLiteral("%1: %2 ink pixels").arg(accent).arg(near(on, ink, 40))));
      win.acts.stopDraw->trigger();
      QTest::qWait(150);
      const QImage idle = caption(win, btn);
      QVERIFY2(near(idle, ink, 40) > 20, "idle, the words are the ink");
    }
  }

  // The words fade with their drop, both ways: no frame shows more dark than the faces at rest do.
  void theSwapNeverGoesBlack() {
    const QByteArray held = qgetenv("STENCIL_NO_ANIM");
    qputenv("STENCIL_NO_ANIM", "");
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 900);
    openLoaded(win);
    dressVice(win);
    QToolButton* btn = win.tools.startDrawBtn;
    QTest::qWait(100);
    const int idleDark = dark(caption(win, btn));
    int worst = 0, seen = 0;
    QImage worstFrame;
    for (QAction* flip : {win.acts.startDraw, win.acts.stopDraw}) {
      flip->trigger();
      for (int i = 0; i < 30; ++i) {
        QTest::qWait(12);
        if (!stencil::gui::faceSwapping(btn)) continue;
        ++seen;
        const QImage frame = caption(win, btn);
        if (dark(frame) > worst) worst = dark(frame), worstFrame = frame;
        if (i == 4) save(frame.scaled(frame.size() * 4), QStringLiteral("draw-toggle-swap-%1-desktop.png").arg(seen));
      }
      QTRY_VERIFY(!stencil::gui::faceSwapping(btn));
    }
    qputenv("STENCIL_NO_ANIM", held);
    QVERIFY2(seen > 4, "no swap in flight");
    win.acts.startDraw->trigger();
    QTest::qWait(150);
    const int onDark = dark(caption(win, btn));
    if (!worstFrame.isNull()) save(worstFrame.scaled(worstFrame.size() * 4), QStringLiteral("draw-toggle-swap-worst-desktop.png"));
    QVERIFY2(worst <= std::max(idleDark, onDark) + 8,
             qPrintable(QStringLiteral("a swap frame has %1 dark pixels, the faces at rest %2 / %3").arg(worst).arg(idleDark).arg(onDark)));
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.viceDrawToggle.gui.moc"
