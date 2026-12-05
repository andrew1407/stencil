// MainWindow GUI e2e — The retrowave and vice words, one row each: typed into the bare window a word dresses the app
// in its night session skin, stores Neon, Neon drawing, its accent and the dark face as the user's own and gives each
// back on off; its paint filter comes and leaves with it (retrowave's lights the frames, vice's wears every glyph its
// weapon card, none blank); an empty editor gets its picture and word, a second word reopens that project, and the
// hold opens it only with all four.
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"
#include "theme.hpp"
#include "iconSet.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/retrowave/frames.hpp"
#include "../../../src/support/retrowave/sheet.hpp"
#include "../../../src/support/retrowave/config.hpp"
#include "../../../src/support/vice/map.hpp"
#include "../../../src/support/vice/frames.hpp"
#include "../../../src/support/vice/icons.hpp"
#include "../../../src/support/vice/sheet.hpp"

#include <QToolBar>
#include <QToolButton>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // One night skin as the cases drive it; `neon` marks retrowave's extra checks.
  struct Night {
    QString name, word, accent, heldOff, heldOn;
    QSize picture;
    int sceneVersion;
    bool neon;
    std::function<bool()> on, frames;
    std::function<QString(bool, const QString&)> sheet;
    std::function<void(MainWindow&)> toggle;
  };
  static Night night(const QString& name) {
    if (name == QLatin1String("retrowave"))
      return {name, name, "violet", "neonOn", "retrowave", QSize(1024, 768), support::retrowaveConfig().sceneVersion,
              true, [] { return support::isRetrowave(); }, [] { return support::retrowaveFrames(); },
              support::buildRetrowaveStylesheet, [](MainWindow& w) { w.parts.theme.toggleRetrowave(); }};
    return {name, "bewisenovice", "pink", "pinkVibe", "beWiseNovice", QSize(720, 1018), support::viceConfig().sceneVersion,
            false, [] { return support::isVice(); }, [] { return support::viceFrames(); },
            support::buildViceStylesheet, [](MainWindow& w) { w.parts.theme.toggleVice(); }};
  }
  static void rows() {
    QTest::addColumn<QString>("skin");
    QTest::newRow("retrowave") << QStringLiteral("retrowave");
    QTest::newRow("vice") << QStringLiteral("vice");
  }

  static void seed(MainWindow& win, const QString& theme, const QString& motion, const QString& drawing, const QString& accent) {
    win.settings.themeMode = theme;
    win.settings.motionMode = motion;
    win.settings.drawingAnimations = drawing;
    win.settings.accentColor = accent;
    win.applySettings(win.settings, /*persist=*/true);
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

  // Retrowave's tube burns in violet neon over the night; vice's legend tiles stand in their deep blue.
  static int litSamples(const QImage& shot, bool neon) {
    int n = 0;
    for (int y = 0; y < shot.height(); y += 3)
      for (int x = 0; x < shot.width(); x += 3) {
        const QColor c = shot.pixelColor(x, y);
        n += neon ? (c.red() > 120 && c.blue() > 200 && c.green() < 120) : c == QColor("#1c5583");
      }
    return n;
  }

 private slots:
  void initTestCase() {
    prepareGuiTestCase();
    for (const char* name : {"retrowave", "vice"}) forgetProjectsNamed(QLatin1String(name));
    stencil::gui::fileStore::saveSkin(QString(), nullptr);
  }
  void cleanup() {
    if (support::isRetrowave()) { support::setSkin(support::Skin::DEFAULT); support::applyRetrowaveLook(false); }
    if (support::isVice()) { support::setSkin(support::Skin::DEFAULT); support::applyViceLook(false); }
    support::clearMotionOverride();
    support::clearForcedDark();
  }

  void theWordDressesTheWindowStoresItsLookAndGivesItBack_data() { rows(); }
  void theWordDressesTheWindowStoresItsLookAndGivesItBack() {
    QFETCH(QString, skin);
    const Night n = night(skin);
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    seed(win, QStringLiteral("light"), QStringLiteral("water"), QStringLiteral("particles"), QStringLiteral("grass"));
    const QByteArray stored = settingsBytes();
    QVERIFY(!win.canvas->hasImage());
    type(win, n.word);
    QVERIFY2(n.on(), "the word turns the skin on");
    QVERIFY(!stageOf(win)->isOpen());
    QCOMPARE(win.settings.accentColor, n.accent);
    QCOMPARE(win.settings.motionMode, QString("neon"));
    QCOMPARE(win.settings.drawingAnimations, QString("neon"));
    QCOMPARE(win.settings.themeMode, QString("dark"));
    QVERIFY2(win.painted.dark && support::skinDark(), "the skin wears the dark face");
    QCOMPARE(qApp->styleSheet(), n.sheet(true, n.accent));
    QVERIFY2(n.frames(), "its paint filter is on");
    if (n.neon) {
      QCOMPARE(stencil::gui::themePalette(true).bgPage.name(), QString("#0a0220"));
      QVERIFY(settingsBytes().contains("\"neon\""));
    }
    QCOMPARE(win.canvas->getOriginalImage().size(), n.picture);
    QCOMPARE(int(win.canvas->getLines().size()), 7);
    const auto* pr = win.projectHost.findProject(win.projectHost.activeProjectId.toStdString());
    QVERIFY(pr);
    QCOMPARE(QString::fromStdString(pr->meta.name), n.name);
    QJsonObject scenes;
    QCOMPARE(stencil::gui::fileStore::loadSkin(&scenes), n.name);
    if (n.neon) QCOMPARE(scenes.value(n.name).toObject().value("id").toString(), win.projectHost.activeProjectId);
    QCOMPARE(scenes.value(n.name).toObject().value("version").toInt(), n.sceneVersion);
    QTest::qWait(50);
    if (!n.neon) checkGlyphs(win);
    QVERIFY2(litSamples(win.grab().toImage(), n.neon) > 50, "the skin's paint is on screen");

    type(win, n.word);
    QVERIFY(!n.on());
    QVERIFY2(!n.frames(), "the filter leaves with the skin");
    QCOMPARE(win.settings.accentColor, QString("grass"));
    QCOMPARE(win.settings.themeMode, QString("light"));
    if (n.neon) QCOMPARE(support::motionMode(), support::MotionMode::WATER);
    QCOMPARE(qApp->styleSheet(), stencil::gui::buildStylesheet(false, QStringLiteral("grass")));
    QCOMPARE(settingsBytes(), stored);   // written back exactly as the word found it
  }

  void aSecondWordReopensTheProjectItsPictureMade_data() { rows(); }
  void aSecondWordReopensTheProjectItsPictureMade() {
    QFETCH(QString, skin);
    const Night n = night(skin);
    QJsonObject none;
    stencil::gui::fileStore::saveSkin(QString(), &none);   // no scene recorded yet: the first word paints one
    QString made;
    {
      MainWindow win(nullptr, /*restoreLast=*/false);
      QVERIFY(shown(win));
      if (n.neon) seed(win, QStringLiteral("dark"), QStringLiteral("neon"), QStringLiteral("neon"), n.accent);
      n.toggle(win);
      QVERIFY(n.on());
      QTRY_VERIFY(!win.projectHost.activeProjectId.isEmpty());
      made = win.projectHost.activeProjectId;
      n.toggle(win);
      QVERIFY(!n.on());
    }
    MainWindow again(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(again));
    if (n.neon) QVERIFY(!again.canvas->hasImage());
    n.toggle(again);
    QTRY_VERIFY(again.canvas->hasImage());
    QTRY_COMPARE(again.projectHost.activeProjectId, made);   // the same picture: its project, not a new one
    n.toggle(again);
  }

  void theHoldOpensItOnlyWithAllFour_data() { rows(); }
  void theHoldOpensItOnlyWithAllFour() {
    QFETCH(QString, skin);
    const Night n = night(skin);
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    seed(win, QStringLiteral("light"), QStringLiteral("neon"), QStringLiteral("neon"), n.accent);
    QCOMPARE(stageOf(win)->heldShow(), n.heldOff);   // the light face: still the accent's show
    seed(win, QStringLiteral("dark"), QStringLiteral("neon"), QStringLiteral("particles"), n.accent);
    QCOMPARE(stageOf(win)->heldShow(), n.heldOff);
    seed(win, QStringLiteral("dark"), QStringLiteral("neon"), QStringLiteral("neon"), n.accent);
    QCOMPARE(stageOf(win)->heldShow(), n.heldOn);
    holdLogo(win, win.tools.logoBtn);
    QVERIFY2(n.on(), "its accent, Neon, Neon-drawn and dark: the skin");
    if (n.neon) QVERIFY(!stageOf(win)->isOpen());
    n.toggle(win);
    QVERIFY(!n.on());
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.neonSkins.gui.moc"
