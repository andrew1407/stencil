// MainWindow GUI e2e — The vice word: typed into the bare window it dresses the app in the pink-night session skin,
// stores Neon, Neon drawing, Pink and the dark face as the user's own and gives each back on off; its paint filter
// comes and leaves with it; every toolbar glyph wears its weapon card and none goes blank; an empty editor gets the
// map and its word, a second word reopens that project; the hold opens it only with all four.
#include "../../MainWindow.gui.hpp"
#include "LogoStage.hpp"
#include "skinPrefs.hpp"
#include "theme.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "iconSet.hpp"
#include "../../../src/support/vice/map.hpp"
#include "../../../src/support/vice/frames.hpp"
#include "../../../src/support/vice/icons.hpp"
#include "../../../src/support/vice/sheet.hpp"

#include <QApplication>
#include <QFile>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>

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
  static void forgetViceProjects() {
    std::vector<stencil::gui::Project> kept;
    for (const stencil::gui::Project& p : stencil::gui::fileStore::loadProjects()) {
      if (QString::fromStdString(p.meta.name).trimmed().toLower() != QLatin1String("vice")) kept.push_back(p);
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

  // Each toolbar button whose glyph the icon set baked: its name and whether it draws anything.
  static void checkGlyphs(MainWindow& win) {
    int named = 0;
    for (QToolBar* bar : win.findChildren<QToolBar*>())
      for (QToolButton* b : bar->findChildren<QToolButton*>()) {
        // The mark's own icon is blanked on purpose: LogoHoverFx paints the mark over it.
        if (!b->isVisible() || b->icon().isNull() || b == win.tools.logoBtn) continue;
        const QImage img = b->icon().pixmap(QSize(18, 18), 2.0).toImage();
        bool ink = false;
        for (int y = 0; y < img.height() && !ink; ++y)
          for (int x = 0; x < img.width() && !ink; ++x) ink = qAlpha(img.pixel(x, y)) > 0;
        stencil::gui::IconRequest req;
        const bool known = stencil::gui::iconRequestForKey(b->icon().cacheKey(), &req);
        QVERIFY2(ink, qPrintable("a glyph went blank: " + b->objectName() + " " + b->toolTip() + " " + req.name + " in " +
                                 (b->parentWidget() ? b->parentWidget()->objectName() : QString())));
        if (!known) continue;
        ++named;
        QVERIFY2(support::hasViceIcon(req.name), qPrintable("no card for " + req.name));
        QCOMPARE(stencil::gui::iconMarkup(req.name), support::viceIconSvg(req.name));
      }
    QVERIFY2(named > 5, "the toolbars' glyphs are the icon set's");
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); forgetViceProjects(); }
  void cleanup() {
    if (support::isVice()) { support::setSkin(support::Skin::DEFAULT); support::applyViceLook(false); }
    support::clearMotionOverride();
    support::clearForcedDark();
  }

  void theWordDressesTheWindowStoresItsLookAndGivesItBack() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    seed(win, QStringLiteral("light"), QStringLiteral("water"), QStringLiteral("particles"), QStringLiteral("grass"));
    const QByteArray stored = settingsBytes();
    QVERIFY(!win.canvas->hasImage());
    type(win, QStringLiteral("bewisenovice"));
    QVERIFY2(support::isVice(), "the word turns the skin on");
    QVERIFY(!stageOf(win)->isOpen());
    QCOMPARE(win.settings.accentColor, QString("pink"));
    QCOMPARE(win.settings.motionMode, QString("neon"));
    QCOMPARE(win.settings.drawingAnimations, QString("neon"));
    QCOMPARE(win.settings.themeMode, QString("dark"));
    QVERIFY2(win.painted.dark && support::skinDark(), "the skin wears the dark face");
    QCOMPARE(qApp->styleSheet(), support::buildViceStylesheet(true, QStringLiteral("pink")));
    QVERIFY2(support::viceFrames(), "one paint filter draws the cards, rims and tiles");
    QCOMPARE(win.canvas->getOriginalImage().size(), QSize(720, 1018));
    QCOMPARE(int(win.canvas->getLines().size()), 7);
    const auto* pr = win.projectHost.findProject(win.projectHost.activeProjectId.toStdString());
    QVERIFY(pr);
    QCOMPARE(QString::fromStdString(pr->meta.name), QString("vice"));
    QJsonObject scenes;
    QCOMPARE(stencil::gui::fileStore::loadSkin(&scenes), QString("vice"));
    QCOMPARE(scenes.value("vice").toObject().value("version").toInt(), support::viceConfig().sceneVersion);
    QTest::qWait(50);
    checkGlyphs(win);

    // The tiles are painted: the legend's deep blue stands on screen.
    const QImage shot = win.grab().toImage();
    int blue = 0;
    for (int y = 0; y < shot.height(); y += 3)
      for (int x = 0; x < shot.width(); x += 3)
        if (shot.pixelColor(x, y) == QColor("#1c5583")) ++blue;
    QVERIFY2(blue > 50, "the legend tiles are on screen");

    type(win, QStringLiteral("bewisenovice"));
    QVERIFY(!support::isVice());
    QVERIFY2(!support::viceFrames(), "the filter leaves with the skin");
    QCOMPARE(win.settings.accentColor, QString("grass"));
    QCOMPARE(win.settings.themeMode, QString("light"));
    QCOMPARE(qApp->styleSheet(), stencil::gui::buildStylesheet(false, QStringLiteral("grass")));
    QCOMPARE(settingsBytes(), stored);   // written back exactly as the word found it
  }

  void aSecondWordReopensTheProjectItsPictureMade() {
    QJsonObject none;
    stencil::gui::fileStore::saveSkin(QString(), &none);
    QString made;
    {
      MainWindow win(nullptr, /*restoreLast=*/false);
      QVERIFY(shown(win));
      win.parts.theme.toggleVice();
      QVERIFY(support::isVice());
      QTRY_VERIFY(!win.projectHost.activeProjectId.isEmpty());
      made = win.projectHost.activeProjectId;
      win.parts.theme.toggleVice();
      QVERIFY(!support::isVice());
    }
    MainWindow again(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(again));
    again.parts.theme.toggleVice();
    QTRY_VERIFY(again.canvas->hasImage());
    QTRY_COMPARE(again.projectHost.activeProjectId, made);
    again.parts.theme.toggleVice();
  }

  void theHoldOpensItOnlyWithAllFour() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    seed(win, QStringLiteral("light"), QStringLiteral("neon"), QStringLiteral("neon"), QStringLiteral("pink"));
    QCOMPARE(stageOf(win)->heldShow(), QString("pinkVibe"));
    seed(win, QStringLiteral("dark"), QStringLiteral("neon"), QStringLiteral("particles"), QStringLiteral("pink"));
    QCOMPARE(stageOf(win)->heldShow(), QString("pinkVibe"));
    seed(win, QStringLiteral("dark"), QStringLiteral("neon"), QStringLiteral("neon"), QStringLiteral("pink"));
    QCOMPARE(stageOf(win)->heldShow(), QString("beWiseNovice"));
    holdLogo(win);
    QVERIFY2(support::isVice(), "pink, Neon, Neon-drawn and dark: the skin");
    win.parts.theme.toggleVice();
    QVERIFY(!support::isVice());
  }
};

QTEST_MAIN(MainWindowGuiTest)
#include "MainWindow.vice.gui.moc"
