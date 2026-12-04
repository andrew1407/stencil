// MainWindow GUI e2e — the empty canvas's "＋ Blank image" card in a short view (browser blankImage.css @container): whole,
// then its words alone, then nothing at all — no clipped fragment and no picture rim left on the bare page, in every skin.
#include "../MainWindow.gui.hpp"
#include "skinPrefs.hpp"
#include "theme.hpp"
#include "../../src/canvas/overlay/IdleCard.hpp"
#include "../../src/canvas/overlay/idleCardFit.hpp"
#include "../../src/support/skin/skinAppliers.hpp"

#include <QPainter>

using stencil::gui::IdleCard;
using stencil::gui::IdleCardStage;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static void dress(MainWindow& win, const char* word) {
    if (!*word) return;
    QTest::keyClicks(QApplication::focusWidget() ? QApplication::focusWidget() : &win, QString::fromLatin1(word));
    QTest::qWait(400);
  }
  // The card painted on a bare host of `size`; its rect back in `card`.
  static QImage paintAt(const QSize& size, QRectF& card) {
    QWidget host;
    host.resize(size);
    IdleCard idle(&host);
    QImage img(size, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    QPainter p(&img);
    idle.paint(p, stencil::gui::themePalette(true), true, QString());
    p.end();
    card = idle.cardRect();
    return img;
  }
  static int colours(const QImage& img) {
    QSet<QRgb> seen;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x) seen.insert(img.pixel(x, y));
    return int(seen.size());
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

  void theStagesFollowTheBrowsersSteps() {
    QCOMPARE(stencil::gui::idleCardFit(QSizeF(177, 126)).stage, IdleCardStage::WHOLE);
    QCOMPARE(stencil::gui::idleCardFit(QSizeF(176, 400)).stage, IdleCardStage::COMPACT);
    QCOMPARE(stencil::gui::idleCardFit(QSizeF(400, 125)).stage, IdleCardStage::COMPACT);
    QCOMPARE(stencil::gui::idleCardFit(QSizeF(141, 53)).stage, IdleCardStage::COMPACT);
    QCOMPARE(stencil::gui::idleCardFit(QSizeF(140, 400)).stage, IdleCardStage::NONE);
    QCOMPARE(stencil::gui::idleCardFit(QSizeF(400, 52)).stage, IdleCardStage::NONE);
  }

  void aShortCanvasKeepsTheWordsThenNothing() {
    for (const char* word : {"", "retrowave", "somefruitcompany", "webcore", "bewisenovice"}) {
      MainWindow win(nullptr, /*restoreLast=*/false);
      win.resize(1100, 760);
      win.show();
      QVERIFY(QTest::qWaitForWindowExposed(&win));
      dress(win, word);
      QRectF card;
      paintAt(QSize(400, 300), card);
      QVERIFY2(card.height() > 70, word);   // whole: the picture over the words
      paintAt(QSize(170, 60), card);
      QVERIFY2(!card.isEmpty() && card.height() < 40 && card.width() <= 170 - 16, word);   // the words alone, 8px clear
      const QImage bare = paintAt(QSize(130, 50), card);
      QVERIFY2(card.isEmpty(), word);
      if (!stencil::support::isVice()) QVERIFY2(colours(bare) == 1, word);   // the page alone: no dot, rim or glow
    }
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.idleCardFit.gui.moc"
