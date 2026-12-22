// MainWindow GUI e2e — PlayStencil's hovered key glows round its own box (tiles.css :hover --ps-glow, 12px white .55),
// as the browser's suggestion chip does; the glow leaves with the pointer.
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/tip/SnappyTooltipStyle.hpp"
#include "../../../src/support/skin/SkinLookStrategy.hpp"

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // The light 5px past the chip's top edge, mid-span (the browser's rises 54 there on hover).
  static int lightAbove(MainWindow& win, QWidget* chip) {
    const QPoint at = chip->mapTo(&win, QPoint(chip->width() / 2, -5));
    const QImage img = win.grab(QRect(at, QSize(1, 1))).toImage();
    const QColor c = img.pixelColor(0, 0);
    return c.red() + c.green() + c.blue();
  }

 private slots:
  void initTestCase() {
    prepareGuiTestCase();
    support::installAppStyle("Fusion");   // the app's own style draws the toolbar glyph (SkinLookStrategy::drawItemPixmap)
    stencil::gui::fileStore::saveSkin(QString(), nullptr);
  }
  void cleanup() {
    if (support::isPlayStencil()) { support::setSkin(support::Skin::DEFAULT); support::applyPlayStencilLook(false); }
    support::clearMotionOverride();
    support::clearForcedDark();
  }

  void aHoveredChipGlowsRoundItsBox() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    type(win, QStringLiteral("playstencil"));
    QVERIFY(support::isPlayStencil());
    auto* chat = win.findChild<QAction*>("actChat");
    QVERIFY(chat);
    chat->setChecked(true);
    QTest::qWait(800);
    QPushButton* chip = nullptr;
    for (QPushButton* b : win.findChildren<QPushButton*>("chatSuggestChip")) if (b->isVisible()) { chip = b; break; }
    QVERIFY(chip);
    const int rest = lightAbove(win, chip);
    QEnterEvent in(QPointF(5, 5), QPointF(5, 5), chip->mapToGlobal(QPointF(5, 5)));
    QCoreApplication::sendEvent(chip, &in);
    QTest::qWait(100);
    const int hot = lightAbove(win, chip);
    QVERIFY2(hot > rest + 30, qPrintable(QString("rest %1, hovered %2").arg(rest).arg(hot)));
    QEvent out(QEvent::Leave);
    QCoreApplication::sendEvent(chip, &out);
    QTest::qWait(100);
    QTRY_COMPARE(lightAbove(win, chip), rest);
    auto* dock = win.findChild<QDockWidget*>(QStringLiteral("llmChatDock"));
    if (dock) keepForCompare(win.grab(QRect(dock->mapTo(&win, QPoint(0, 0)), dock->size())).toImage(), QStringLiteral("ps_chat_docked.png"));
  }

  // tiles.css #controls-body .btn-icon: a toolbar key that is a bare glyph casts no glow (box-shadow: none), where a
  // tile key beside it (Draw) does.
  void aBareToolbarGlyphCastsNoGlow() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    type(win, QStringLiteral("playstencil"));
    QVERIFY(support::isPlayStencil());
    QTest::qWait(400);
    const auto keyOf = [&](QAction* a) {
      for (QToolButton* b : win.findChildren<QToolButton*>()) if (b->defaultAction() == a && b->isVisible()) return b;
      return static_cast<QToolButton*>(nullptr);
    };
    QToolButton* help = keyOf(win.acts.info);
    auto* draw = win.findChild<QToolButton*>(QStringLiteral("drawFaceBtn"));
    QVERIFY(help && draw && draw->isVisible() && draw->isEnabled());
    const auto glowOf = [&](QWidget* key) {
      const int rest = lightAbove(win, key);
      QEnterEvent in(QPointF(5, 5), QPointF(5, 5), key->mapToGlobal(QPointF(5, 5)));
      QCoreApplication::sendEvent(key, &in);
      QTest::qWait(100);
      const int hot = lightAbove(win, key);
      QEvent out(QEvent::Leave);
      QCoreApplication::sendEvent(key, &out);
      QTest::qWait(100);
      return hot - rest;
    };
    const int helpGlow = glowOf(help), drawGlow = glowOf(draw);
    QVERIFY2(drawGlow > 30, qPrintable(QString("the Draw tile's glow lit %1").arg(drawGlow)));
    QVERIFY2(helpGlow == 0, qPrintable(QString("the Help glyph lit %1 round its box").arg(helpGlow)));
  }

  // tiles.css: a hovered bare glyph's drop-shadow(0 0 5px) blurs at a sigma of 5, a soft disc out to the key's round edge
  // (the browser lifts the ring 15px out by 4 to 10 on every side), and its sweep is cut round with the key.
  void aBareGlyphGlowsInASoftDisc() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    type(win, QStringLiteral("playstencil"));
    QVERIFY(support::isPlayStencil());
    QTest::qWait(400);
    QToolButton* help = nullptr;
    for (QToolButton* b : win.findChildren<QToolButton*>()) if (b->defaultAction() == win.acts.info && b->isVisible()) help = b;
    QVERIFY(help);
    QCOMPARE(support::skinLook().shimmerRadius(help), std::min(help->width(), help->height()) / 2.0);
    const QRect box(help->mapTo(&win, QPoint(0, 0)), help->size());
    const QImage rest = win.grab(box).toImage();
    QEnterEvent in(QPointF(5, 5), QPointF(5, 5), help->mapToGlobal(QPointF(5, 5)));
    QCoreApplication::sendEvent(help, &in);
    QTest::qWait(100);
    const QImage hot = win.grab(box).toImage();
    QEvent out(QEvent::Leave);
    QCoreApplication::sendEvent(help, &out);
    int faintest = 255;
    const QPointF mid = QRectF(rest.rect()).center();
    for (int deg = 0; deg < 360; deg += 15) {
      const QPoint at = (mid + 15 * QPointF(std::cos(qDegreesToRadians(deg)), std::sin(qDegreesToRadians(deg)))).toPoint();
      const QColor a = rest.pixelColor(at), b = hot.pixelColor(at);
      faintest = std::min(faintest, (b.red() - a.red() + b.green() - a.green() + b.blue() - a.blue()) / 3);
    }
    QVERIFY2(faintest >= 3, qPrintable(QString("the halo 15px out lit only %1 on its faintest side").arg(faintest)));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.playKeyGlow.gui.moc"
