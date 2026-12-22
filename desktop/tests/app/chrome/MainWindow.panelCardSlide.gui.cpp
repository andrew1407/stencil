// MainWindow GUI e2e — Transition's points-panel fold (browser panel/coordFold.js slideCard): the open card's picture
// rides the dock's moving edge, cut at where the card stood, rather than the card squeezing as the dock narrows.
#include "../../MainWindow.gui.hpp"
#include "cardSlide.hpp"
#include "../../steppedFrames.gui.hpp"

#include <QScopeGuard>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void transitionSlidesTheCardWhole() {
    const auto motion = withMotion();
    const stencil::guitest::SteppedFrames frames;   // the slide crosses mid-dock on a frame, however loaded the machine
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 900);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    const support::MotionMode had = support::motionMode();
    const auto restore = qScopeGuard([had] { support::setMotionMode(had); });
    support::setMotionMode(support::MotionMode::TRANSITION);
    win.setPanelShown(true, false);
    QTRY_VERIFY(win.selPanel->width() > 300);
    int right = -1;   // the open card's right edge, from the closing picture's first frame
    for (const bool show : {false, true}) {
      win.setPanelShown(show, true);
      QPointer<stencil::gui::CardSlide> card = win.parts.dockChrome.cardSlide;
      QVERIFY2(card, "Transition's fold slides a picture of the card");
      if (!show) right = card->geometry().right();
      settle([&] { return win.panelSlide.anim && win.selPanel->width() > 120 && win.selPanel->width() < 300; }, 20000);
      QVERIFY2(card && card->isVisible(), "the picture stands over the sliding dock");
      QVERIFY2(card->geometry().right() <= right, "the picture is cut at where the card stood");
      QVERIFY2(card->width() < win.selPanel->width(), "the picture is never wider than the dock it rides");
      settle([&] { return !win.panelSlide.anim; }, 20000);
      QVERIFY2(!card, "the picture goes as the slide lands");
    }
    QVERIFY(win.selPanel->width() > 300);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.panelCardSlide.gui.moc"
