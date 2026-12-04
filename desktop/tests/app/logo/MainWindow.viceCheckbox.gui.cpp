// MainWindow GUI e2e — a vice checkbox at rest and under the pointer: the light pink box, black rim and dark tick
// stay, a hover only brightens the rim, and the pointer on its caption lights it steadily, never blinking.
#include "../../MainWindow.gui.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/vice/inks.hpp"

#include <QCheckBox>
#include <QLabel>
#include <QScreen>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static void dress(MainWindow& win) {
    win.settings.motionMode = "water";
    win.applySettings(win.settings, /*persist=*/true);
    QTest::qWait(30);
    QTest::keyClicks(QApplication::focusWidget() ? QApplication::focusWidget() : &win, QStringLiteral("bewisenovice"));
    QTest::qWait(300);
  }
  static QImage shot(MainWindow& win, QWidget* w) {
    const QRect at(w->mapTo(&win, QPoint()), w->size());
    return win.screen()->grabWindow(win.winId(), at.x(), at.y(), at.width(), at.height()).toImage().convertToFormat(QImage::Format_RGB32);
  }
  static int darkTick(const QImage& img) {   // the tick's dark pixels inside the box's middle
    int n = 0;
    for (int y = img.height() / 4; y < img.height() * 3 / 4; ++y)
      for (int x = img.width() / 4; x < img.width() * 3 / 4; ++x) n += img.pixelColor(x, y).lightness() < 90;
    return n;
  }
  static void save(const QImage& img, const QString& name) {
    if (qEnvironmentVariableIsSet("STENCIL_COMPARE_DIR")) img.save(qEnvironmentVariable("STENCIL_COMPARE_DIR") + '/' + name);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanupTestCase() {
    if (support::isVice()) support::applyViceLook(false);
    support::setSkin(support::Skin::DEFAULT);
  }


  void aHoveredCheckboxKeepsItsTick() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    openLoaded(win);
    dress(win);
    QVERIFY(support::isVice());
    QCheckBox* box = win.tools.showPointsCheck;
    QVERIFY(box && box->isVisible() && box->isChecked());
    QLabel* caption = nullptr;
    for (QLabel* l : box->parentWidget()->findChildren<QLabel*>(QStringLiteral("toggleCaption"))) caption = l;
    QVERIFY(caption);
    // Real pointer moves through the window, so Qt's own Enter/Leave and hover dispatch run (never a faked state).
    const auto pointTo = [&win](const QPoint& at) { QTest::mouseMove(win.windowHandle(), at); };
    pointTo(QPoint(2, win.height() - 2));
    QTest::qWait(200);
    const QImage rest = shot(win, box);
    save(rest.scaled(rest.size() * 4), QStringLiteral("checkbox-rest-desktop.png"));
    QVERIFY2(darkTick(rest) > 4, "at rest the tick is dark");
    pointTo(box->mapTo(&win, box->rect().center()));
    QTest::qWait(250);
    QVERIFY(box->underMouse());
    const QImage hover = shot(win, box);
    save(hover.scaled(hover.size() * 4), QStringLiteral("checkbox-hover-desktop.png"));
    QVERIFY2(darkTick(hover) > 4, "hovered, the tick stays dark");
    QVERIFY2(hover != rest, "the hover shows: a ring of the pink");
    pointTo(caption->mapTo(&win, caption->rect().center()));
    QList<QImage> frames;
    for (int i = 0; i < 12; ++i) {
      QTest::qWait(40);
      frames << shot(win, box);
    }
    save(frames.last().scaled(frames.last().size() * 4), QStringLiteral("checkbox-caption-hover-desktop.png"));
    for (int i = 4; i < frames.size(); ++i) QVERIFY2(frames[i] == frames.last(), qPrintable(QStringLiteral("the box blinks under its caption (frame %1)").arg(i)));
    QVERIFY2(darkTick(frames.last()) > 4, "under its caption, the tick stays dark");
    QVERIFY(caption->underMouse() && !box->underMouse());
    pointTo(QPoint(2, win.height() - 2));
    box->setChecked(false);
    QTest::qWait(300);
    const QImage offRest = shot(win, box);
    save(offRest.scaled(offRest.size() * 4), QStringLiteral("checkbox-off-rest-desktop.png"));
    pointTo(box->mapTo(&win, box->rect().center()));
    QTest::qWait(250);
    const QImage offHover = shot(win, box);
    save(offHover.scaled(offHover.size() * 4), QStringLiteral("checkbox-off-hover-desktop.png"));
    box->setChecked(true);
    pointTo(QPoint(2, win.height() - 2));
    // The fill is the accent's vice colour: under grass, green, the tick still dark.
    win.settings.accentColor = QStringLiteral("grass");
    win.applySettings(win.settings, /*persist=*/false);
    QTest::qWait(400);
    const QImage grass = shot(win, box);
    save(grass.scaled(grass.size() * 4), QStringLiteral("checkbox-grass-desktop.png"));
    const QColor fill = grass.pixelColor(grass.width() / 2, grass.height() / 5);
    QVERIFY2(fill.green() > fill.red() && fill.green() > fill.blue(), qPrintable(fill.name()));
    QVERIFY2(darkTick(grass) > 4, "under grass the tick stays dark");
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.viceCheckbox.gui.moc"
