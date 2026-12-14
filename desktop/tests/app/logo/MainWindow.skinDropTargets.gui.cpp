// MainWindow GUI e2e — a drop target under the neon skins (browser css/retrowave/tiles.css, css/vice/tiles.css
// .icon-drop-target): retrowave rings it in its accent with a glow, white-cored under the pointer; vice keeps the
// tile's black drop and rings it pink; the motion mode's rim lies over each ring, white-cored, as the browser's
// overlay lies over the tile's box-shadow. Each look is measured on the window as drawn, round a toolbar selector.
#include "../../MainWindow.gui.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/drag/iconDrag.hpp"
#include "../../../src/support/drag/targetCorner.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/vice/inks.hpp"

#include <QComboBox>
#include <QLabel>
#include <QToolButton>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static QComboBox* selector(MainWindow& win) {
    for (QComboBox* b : win.findChildren<QComboBox*>())
      if (b->isVisible() && b->count() > 3 && !b->isEditable()) return b;
    return nullptr;
  }
  // The band `from`..`to` px outside the target's box, as drawn on the window.
  static QImage ring(MainWindow& win, QWidget* target, int from, int to) {
    const QRect box(target->mapTo(&win, QPoint()), target->size());
    QImage img = win.grab(box.adjusted(-to, -to, to, to)).toImage().convertToFormat(QImage::Format_ARGB32);
    const qreal k = img.width() / qreal(box.width() + 2 * to);
    QImage band(img.size(), QImage::Format_ARGB32);
    band.fill(Qt::transparent);
    const QRectF inner = QRectF(to - from, to - from, box.width() + 2 * from, box.height() + 2 * from);
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x)
        if (!inner.contains(QPointF(x / k, y / k)) && x / k >= 0) band.setPixel(x, y, img.pixel(x, y));
    return band;
  }
  static int near(const QImage& img, const QColor& c, int tol) {
    int n = 0;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x)
        if (const QColor p = img.pixelColor(x, y); p.alpha() && std::abs(p.red() - c.red()) + std::abs(p.green() - c.green()) + std::abs(p.blue() - c.blue()) < tol) ++n;
    return n;
  }
  static int bright(const QImage& img) {   // a white core over the accent: past 520 of 765 summed
    int n = 0;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x)
        if (const QColor p = img.pixelColor(x, y); p.alpha() && p.red() + p.green() + p.blue() > 520) ++n;
    return n;
  }
  static void dress(MainWindow& win, const char* word) {
    win.settings.motionMode = "water";
    win.applySettings(win.settings, /*persist=*/true);
    QTest::qWait(30);
    QTest::keyClicks(QApplication::focusWidget() ? QApplication::focusWidget() : &win, QString::fromLatin1(word));
    QTest::qWait(300);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() {
    if (support::isVice()) support::applyViceLook(false);
    if (support::isRetrowave()) support::applyRetrowaveLook(false);
    support::setSkin(support::Skin::DEFAULT);
  }

  // tiles.css: a target ringed in pink at 60% beside its drop; under the pointer a full 3px pink ring and glow.
  void aViceTargetIsRingedPink() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1280, 860);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dress(win, "bewisenovice");
    QVERIFY(support::isVice());
    QComboBox* box = selector(win);
    QVERIFY(box);
    const QColor pink = support::viceTokensNow().pink;
    const int before = near(ring(win, box, 0, 3), pink, 60);
    support::markDropTarget(box, true, true);
    QTest::qWait(60);
    const int over = near(ring(win, box, 0, 3), pink, 60);
    support::markDropTarget(box, false);
    QVERIFY2(over > before + 150, qPrintable(QStringLiteral("the 3px pink ring round it: %1 -> %2").arg(before).arg(over)));
  }

  // tiles.css: under the pointer a white 2px core inside a 4px accent ring, the mode's white-cored rim over it.
  void aRetrowaveTargetHasAWhiteCore() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1280, 860);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dress(win, "retrowave");
    QVERIFY(support::isRetrowave());
    QComboBox* box = selector(win);
    QVERIFY(box);
    const int before = bright(ring(win, box, 0, 4));
    support::markDropTarget(box, true, true);
    QTest::qWait(60);
    const int over = bright(ring(win, box, 0, 4));
    support::markDropTarget(box, false);
    QVERIFY2(over > before + 150, qPrintable(QStringLiteral("the white core round it: %1 -> %2").arg(before).arg(over)));
  }

  // A box-shadow hugs the drawn body and follows its border-radius: the white core touches the tube's top edge, but
  // 1px off its corner, inside the bounding square, it does not paint.
  void aRetrowaveRingTracesTheTube() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1280, 860);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dress(win, "retrowave");
    QComboBox* box = win.tools.compareCombo;   // the user's "None"
    QVERIFY(box && box->isVisible());
    support::markDropTarget(box, true, true);
    QTest::qWait(60);
    const support::TargetShape shape = support::targetShape(box, 7);
    const QRect at(box->mapTo(&win, QPoint()), box->size());
    const QImage img = win.grab(at.adjusted(-24, -24, 24, 24)).toImage();
    support::markDropTarget(box, false);
    if (qEnvironmentVariableIsSet("STENCIL_COMPARE_DIR")) img.save(qEnvironmentVariable("STENCIL_COMPARE_DIR") + "/drop-retrowave-desktop.png");
    const qreal k = img.width() / qreal(at.width() + 48);
    const QRectF body = QRectF(24, 24, at.width(), at.height()) - shape.inset;
    const auto lit = [&](double x, double y) { const QColor c = img.pixelColor(int(x * k), int(y * k)); return c.red() + c.green() + c.blue(); };
    QVERIFY2(shape.radius >= 4, qPrintable(QStringLiteral("the tube's corner: %1px").arg(shape.radius)));
    const int edge = std::max({lit(body.center().x(), body.top() - 1), lit(body.center().x(), body.top() - 2),
                               lit(body.center().x(), body.top() - 3)});
    QVERIFY2(edge > 520, qPrintable(QStringLiteral("the white core on the tube's top edge: %1").arg(edge)));
    QVERIFY2(lit(body.left() - 1, body.top() - 1) < 520, "the white core rounds off the tube's corner");
  }

  // logoTargets.js glowOf: a checkbox glows as its whole label, rounded at 6px (label.icon-drop-target).
  void aCheckboxTargetIsItsRoundedLabel() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    const support::TargetShape shape = support::targetShape(win.tools.showPointsCheck, 7);
    QCOMPARE(shape.radius, 6.0);
    QCOMPARE(shape.inset, QMarginsF());
  }

  // A control that paints no body (a flat tool button) has only its glyph to meet: the ring stays its rect at the
  // fallback corner, never the glyph's own box.
  void aBodilessTargetKeepsItsRect() {
    QWidget host;
    host.resize(120, 80);
    QToolButton btn(&host);
    btn.setStyleSheet("QToolButton { background: transparent; border: none; }");
    QPixmap glyph(12, 12);
    glyph.fill(Qt::black);
    btn.setIcon(QIcon(glyph));
    btn.setIconSize(QSize(12, 12));
    btn.setGeometry(20, 20, 35, 31);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));
    const support::TargetShape shape = support::targetShape(&btn, 7);
    QCOMPARE(shape.inset, QMarginsF());
    QCOMPARE(shape.radius, 7.0);
  }

  // A logo drag rings the canvas, and its glow repaints the strip of the Image Size readout it reaches: that strip
  // must land where it was, not render shifted to the label's top (the words jumped up, their tops cut). On screen.
  void theImageSizeStaysPutDuringADrag() {
    for (const char* word : {"", "retrowave", "bewisenovice"}) {
      MainWindow win(nullptr, /*restoreLast=*/false);
      win.resize(1280, 860);
      openLoaded(win);
      if (*word) dress(win, word);
      QLabel* info = win.tools.imageSizeInfo;
      QVERIFY(info && info->isVisible());
      QTest::qWait(60);
      const QRect at(info->mapTo(&win, QPoint()), info->size());
      const auto shown = [&] { return win.screen()->grabWindow(win.winId(), at.x(), at.y(), at.width(), at.height()).toImage(); };
      const QImage before = shown();
      support::markDropTarget(win.scroll, true, false);
      info->update(QRect(0, info->height() / 2, info->width(), info->height() - info->height() / 2));
      QTest::qWait(60);
      const QRect during(info->mapTo(&win, QPoint()), info->size());
      const QImage now = shown();
      if (qEnvironmentVariableIsSet("STENCIL_COMPARE_DIR") && QByteArray(word) == "bewisenovice")
        now.save(qEnvironmentVariable("STENCIL_COMPARE_DIR") + "/drag-label-desktop.png");
      support::markDropTarget(win.scroll, false);
      QCOMPARE(during, at);
      int moved = 0;   // label rows above the glow's reach: they hold the words' tops, and only the glow may tint the rest
      for (int y = 0; y < now.height() / 2; ++y)
        for (int x = 0; x < now.width(); ++x) moved += now.pixel(x, y) != before.pixel(x, y);
      QVERIFY2(moved == 0, qPrintable(QStringLiteral("%1 px of the readout's top half changed (%2)").arg(moved).arg(word)));
      cleanup();
    }
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.skinDropTargets.gui.moc"
