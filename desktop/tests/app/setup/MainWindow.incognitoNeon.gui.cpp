// MainWindow GUI e2e — Incognito under Neon: the badge's light frames it whole, clear of its text, as its slot slides;
// the canvas frame is drawn and erased by a laser beam, its lit length growing from 0 to the perimeter and back; and the
// dashes shown at any moment of any mode's animation are the settled frame's own (browser incognitoBeam.js, rimBox).
#include "../../MainWindow.gui.hpp"
#include "IncognitoOverlay.hpp"
#include "../../../src/support/control/reveal/revealNeon.hpp"

namespace {
  using stencil::support::MotionMode;
  using stencil::gui::IncognitoOverlay;

  QWidget* neonLight(QWidget* win) {
    return win->findChild<QWidget*>(QString::fromLatin1(stencil::gui::REVEAL_NEON_OBJECT_NAME));
  }

  // The lit share sampled each beat while the beam plays.
  QVector<double> beamSamples(IncognitoOverlay* o) {
    QVector<double> out;
    for (int i = 0; i < 800 && o->isBeaming(); ++i) { out.push_back(o->getLit()); QTest::qWait(5); }
    return out;
  }

  // Every lit pixel of `mid` that is far from the head matches `settled` (the frame left behind) exactly.
  int strayPixels(const QImage& mid, const QImage& settled, const QVector<QRectF>& lit, const QPointF& head) {
    int stray = 0;
    for (const QRectF& r : lit)
      for (int y = int(std::ceil(r.top())); y < int(r.bottom()); ++y)
        for (int x = int(std::ceil(r.left())); x < int(r.right()); ++x)
          if (QLineF(QPointF(x, y), head).length() > 120 && mid.pixel(x, y) != settled.pixel(x, y)) ++stray;
    return stray;
  }
}  // namespace

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() { stencil::support::setMotionMode(MotionMode::PARTICLES); }

  void badgeLightFramesTheBadgeWholeClearOfItsText() {
    auto motion = withMotion();
    MainWindow win(nullptr, false);
    win.resize(1200, 820);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    stencil::support::setMotionMode(MotionMode::NEON);   // after the window, which wears the stored prefs
    settleLayout(&win, 150);
    QLabel* tag = win.tools.incognitoTag;
    for (const bool on : {true, false}) {
      win.acts.incognito->setChecked(on);
      QTRY_VERIFY2_WITH_TIMEOUT(neonLight(&win), on ? "no light over the arriving badge" : "no light over the leaving badge", 1500);
      int looks = 0;
      while (QWidget* light = neonLight(&win)) {
        const QVariant rim = light->property(stencil::gui::NEON_RIM_PROPERTY);
        if (rim.isValid() && tag->height() > 0) {
          const QRect text = QRect(tag->mapTo(&win, QPoint(0, 0)), QSize(tag->sizeHint().width(), tag->height()))
                                 .marginsRemoved(tag->contentsMargins());
          QVERIFY2(rim.toRect().adjusted(3, 3, -3, -3).contains(text),
                   qPrintable(QString("%1: the rim %2,%3 %4x%5 does not clear the text %6,%7 %8x%9").arg(on ? "in" : "out")
                                  .arg(rim.toRect().x()).arg(rim.toRect().y()).arg(rim.toRect().width()).arg(rim.toRect().height())
                                  .arg(text.x()).arg(text.y()).arg(text.width()).arg(text.height())));
          ++looks;
        }
        QTest::qWait(8);
      }
      QVERIFY2(looks >= 3, qPrintable(QString("only %1 frames of the rim were seen").arg(looks)));
      settleLayout(&win, 200);
    }
    beat();
  }

  void beamDrawsTheFrameFromNothingToWholeAndErasesIt() {
    auto motion = withMotion();
    MainWindow win(nullptr, false);
    win.resize(1200, 820);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    stencil::support::setMotionMode(MotionMode::NEON);   // after the window, which wears the stored prefs
    IncognitoOverlay* frame = win.overlays.incognito;
    win.acts.incognito->setChecked(true);
    QVERIFY2(frame->isBeaming(), "Neon drew the frame without its beam");
    const QVector<double> in = beamSamples(frame);
    QVERIFY(in.size() >= 5);
    QVERIFY2(in.first() < 0.25, qPrintable(QString("the beam started %1 of the way round").arg(in.first())));
    for (int i = 1; i < in.size(); ++i) QVERIFY2(in[i] >= in[i - 1], "the drawn frame shrank while drawing");
    QCOMPARE(frame->getLit(), 1.0);
    QVERIFY(frame->isVisible());

    win.acts.incognito->setChecked(false);
    QVERIFY(frame->isBeaming());
    const QVector<double> out = beamSamples(frame);
    QVERIFY(out.size() >= 5);
    QVERIFY2(out.first() > 0.75, "the erase did not start from the whole frame");
    for (int i = 1; i < out.size(); ++i) QVERIFY2(out[i] <= out[i - 1], "the frame grew back while erasing");
    QCOMPARE(frame->getLit(), 0.0);
    QTRY_VERIFY(!frame->isVisible());

    stencil::support::setMotionMode(MotionMode::SLIDE);
    win.acts.incognito->setChecked(true);
    QVERIFY2(!frame->isBeaming(), "another mode kept its own draw");
    beat();
  }

  void everyAnimatedDashIsTheSettledFramesOwn() {
    auto motion = withMotion();
    MainWindow win(nullptr, false);
    win.resize(1200, 820);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    stencil::support::setMotionMode(MotionMode::NEON);   // after the window, which wears the stored prefs
    IncognitoOverlay* frame = win.overlays.incognito;
    stencil::support::setMotionMode(MotionMode::NONE);   // the frame as it stays: drawn at once, whole
    frame->setActive(true);
    QVERIFY(!frame->isBeaming() && frame->getLit() == 1.0);
    const QImage settled = frame->grab().toImage();
    frame->setActive(false);
    const QSizeF box(frame->size());
    const double total = 2 * (box.width() + box.height());
    for (const bool on : {true, false}) {
      for (const double t : {0.3, 0.6, 0.85}) {
        frame->holdBeamAt(on, t);
        const QImage mid = frame->grab().toImage();
        const auto [a, b] = IncognitoOverlay::beamSpan(on, t);
        const double head = (on ? b : a) * total;
        const QPointF at = head <= box.width() ? QPointF(head, 0)
                           : head <= box.width() + box.height() ? QPointF(box.width(), head - box.width())
                           : head <= 2 * box.width() + box.height() ? QPointF(box.width() * 2 + box.height() - head, box.height())
                                                                     : QPointF(0, total - head);
        const QVector<QRectF> lit = IncognitoOverlay::spanRects(box, a * total, b * total);
        QVERIFY(!lit.isEmpty());
        QCOMPARE(strayPixels(mid, settled, lit, at), 0);
      }
    }
    // Every other mode draws each edge partly with the one pen: its dashes are the settled frame's too.
    QImage part(frame->size(), QImage::Format_ARGB32_Premultiplied), whole = part;
    for (auto [img, len] : {std::pair{&part, IncognitoOverlay::EdgeLengths{1.0, 0.5, 0.0, 0.0}},
                            std::pair{&whole, IncognitoOverlay::EdgeLengths{1.0, 1.0, 1.0, 1.0}}}) {
      img->fill(Qt::transparent);
      QPainter p(img);
      p.setRenderHint(QPainter::Antialiasing, true);
      p.setPen(IncognitoOverlay::framePen(QColor("#db2777")));
      p.drawPath(IncognitoOverlay::framePath(IncognitoOverlay::frameBox(QRectF(frame->rect())), len));
    }
    // Away from the top-left corner, where the left edge (not drawn yet) ends.
    const QVector<QRectF> drawn = {QRectF(12, 0, box.width() - 12, 12), QRectF(box.width() - 12, 0, 12, box.height() / 2 - 2)};
    QCOMPARE(strayPixels(part, whole, drawn, QPointF(-1000, -1000)), 0);
    frame->setActive(false);
    beat();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.incognitoNeon.gui.moc"
