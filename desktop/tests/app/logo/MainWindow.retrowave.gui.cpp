// MainWindow GUI e2e — The retrowave word: typed into the bare window it dresses the app in the neon session skin,
// stores Neon, Neon drawing, Violet and the dark face as the user's own and gives each back on off unless moved; its
// one paint filter lights the frames and leaves with the skin; an empty editor gets its night picture and word, and
// a second word reopens that project while its picture is current; the hold opens it only with all four.
#include "../../MainWindow.gui.hpp"
#include "LogoStage.hpp"
#include "skinPrefs.hpp"
#include "theme.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/retrowave/frames.hpp"
#include "../../../src/support/retrowave/sheet.hpp"
#include "../../../src/support/retrowave/config.hpp"

#include <QApplication>
#include <QFile>
#include <QTimer>

using stencil::gui::LogoStage;
namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  static LogoStage* stageOf(MainWindow& win) { return win.findChild<LogoStage*>("logoStage"); }
  static bool shown(MainWindow& win) {
    win.resize(1000, 760);
    win.show();
    return QTest::qWaitForWindowExposed(&win);
  }
  static QByteArray settingsBytes() {
    QFile f(stencil::gui::fileStore::settingsPath());
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
  }
  static void type(MainWindow& win, const QString& word) {
    QWidget* to = QApplication::focusWidget() ? QApplication::focusWidget() : &win;
    QTest::keyClicks(to, word);
  }
  static void seed(MainWindow& win, const QString& theme, const QString& motion, const QString& drawing, const QString& accent) {
    win.settings.themeMode = theme;
    win.settings.motionMode = motion;
    win.settings.drawingAnimations = drawing;
    win.settings.accentColor = accent;
    win.applySettings(win.settings, /*persist=*/true);
  }
  static void forgetRetrowaveProjects() {
    std::vector<stencil::gui::Project> kept;
    for (const stencil::gui::Project& p : stencil::gui::fileStore::loadProjects()) {
      if (QString::fromStdString(p.meta.name).trimmed().toLower() != QLatin1String("retrowave")) kept.push_back(p);
      else QFile::remove(p.imagePath);
    }
    stencil::gui::fileStore::saveProjects(kept);
    stencil::gui::fileStore::saveSkin(QString(), nullptr);
  }
  static void holdLogo(MainWindow& win) {
    auto* hold = stageOf(win)->findChild<QTimer*>("logoHold");
    const QPoint c = win.tools.logoBtn->rect().center();
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(c), win.tools.logoBtn->mapToGlobal(c),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(win.tools.logoBtn, &press);
    QVERIFY(hold->isActive());
    hold->setInterval(1);
    QTest::qWait(60);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); forgetRetrowaveProjects(); }
  void cleanup() {
    if (support::isRetrowave()) { support::setSkin(support::Skin::DEFAULT); support::applyRetrowaveLook(false); }
    support::clearMotionOverride();
    support::clearForcedDark();
  }

  void theWordDressesTheWindowStoresItsLookAndGivesItBack() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    seed(win, QStringLiteral("light"), QStringLiteral("water"), QStringLiteral("particles"), QStringLiteral("grass"));
    const QByteArray stored = settingsBytes();
    QVERIFY(!win.canvas->hasImage());
    type(win, QStringLiteral("retrowave"));
    QVERIFY2(support::isRetrowave(), "the word turns the skin on");
    QVERIFY(!stageOf(win)->isOpen());
    QCOMPARE(win.settings.accentColor, QString("violet"));
    QCOMPARE(win.settings.motionMode, QString("neon"));
    QCOMPARE(win.settings.drawingAnimations, QString("neon"));
    QCOMPARE(win.settings.themeMode, QString("dark"));
    QVERIFY2(win.painted.dark && support::skinDark(), "the skin wears the dark face");
    QCOMPARE(qApp->styleSheet(), support::buildRetrowaveStylesheet(true, QStringLiteral("violet")));
    QVERIFY2(support::retrowaveFrames(), "one paint filter lights the frames");
    QCOMPARE(stencil::gui::themePalette(true).bgPage.name(), QString("#0a0220"));
    QVERIFY(settingsBytes().contains("\"neon\""));
    QCOMPARE(win.canvas->getOriginalImage().size(), QSize(1024, 768));
    QCOMPARE(int(win.canvas->getLines().size()), 7);
    const auto* pr = win.projectHost.findProject(win.projectHost.activeProjectId.toStdString());
    QVERIFY(pr);
    QCOMPARE(QString::fromStdString(pr->meta.name), QString("retrowave"));
    QJsonObject scenes;
    QCOMPARE(stencil::gui::fileStore::loadSkin(&scenes), QString("retrowave"));
    QCOMPARE(scenes.value("retrowave").toObject().value("id").toString(), win.projectHost.activeProjectId);
    QCOMPARE(scenes.value("retrowave").toObject().value("version").toInt(), support::retrowaveConfig().sceneVersion);

    // The frames are lit: the toolbar's tube burns in the accent's neon over the night.
    QTest::qWait(50);
    const QImage shot = win.grab().toImage();
    int neon = 0;
    for (int y = 0; y < shot.height(); y += 3)
      for (int x = 0; x < shot.width(); x += 3) {
        const QColor c = shot.pixelColor(x, y);
        if (c.red() > 120 && c.blue() > 200 && c.green() < 120) ++neon;
      }
    QVERIFY2(neon > 50, "violet neon is on screen");

    type(win, QStringLiteral("retrowave"));
    QVERIFY(!support::isRetrowave());
    QVERIFY2(!support::retrowaveFrames(), "the filter leaves with the skin");
    QCOMPARE(win.settings.accentColor, QString("grass"));
    QCOMPARE(win.settings.themeMode, QString("light"));
    QCOMPARE(support::motionMode(), support::MotionMode::WATER);
    QCOMPARE(qApp->styleSheet(), stencil::gui::buildStylesheet(false, QStringLiteral("grass")));
    QCOMPARE(settingsBytes(), stored);   // written back exactly as the word found it
  }

  void aSecondWordReopensTheProjectItsPictureMade() {
    QJsonObject none;
    stencil::gui::fileStore::saveSkin(QString(), &none);   // no scene recorded yet: the first word paints one
    QString made;
    {
      MainWindow win(nullptr, /*restoreLast=*/false);
      QVERIFY(shown(win));
      seed(win, QStringLiteral("dark"), QStringLiteral("neon"), QStringLiteral("neon"), QStringLiteral("violet"));
      win.parts.theme.toggleRetrowave();
      QVERIFY(support::isRetrowave());
      QTRY_VERIFY(!win.projectHost.activeProjectId.isEmpty());
      made = win.projectHost.activeProjectId;
      win.parts.theme.toggleRetrowave();
      QVERIFY(!support::isRetrowave());
    }

    MainWindow again(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(again));
    QVERIFY(!again.canvas->hasImage());
    again.parts.theme.toggleRetrowave();
    QTRY_VERIFY(again.canvas->hasImage());
    QTRY_COMPARE(again.projectHost.activeProjectId, made);   // the same picture: its project, not a new one
    again.parts.theme.toggleRetrowave();
  }

  void theHoldOpensItOnlyWithAllFour() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    seed(win, QStringLiteral("light"), QStringLiteral("neon"), QStringLiteral("neon"), QStringLiteral("violet"));
    QCOMPARE(stageOf(win)->heldShow(), QString("neonOn"));   // the light face: still the neon show
    seed(win, QStringLiteral("dark"), QStringLiteral("neon"), QStringLiteral("particles"), QStringLiteral("violet"));
    QCOMPARE(stageOf(win)->heldShow(), QString("neonOn"));
    seed(win, QStringLiteral("dark"), QStringLiteral("neon"), QStringLiteral("neon"), QStringLiteral("violet"));
    QCOMPARE(stageOf(win)->heldShow(), QString("retrowave"));
    holdLogo(win);
    QVERIFY2(support::isRetrowave(), "violet, Neon, Neon-drawn and dark: the skin");
    QVERIFY(!stageOf(win)->isOpen());
    win.parts.theme.toggleRetrowave();
    QVERIFY(!support::isRetrowave());
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.retrowave.gui.moc"
