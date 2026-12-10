// MainWindow GUI e2e — The playstencil and feelstencil words, one row each: typed into the bare window a word dresses the
// app in its session skin, stores Transition motion, Transition drawing, its accent and the light face as the user's own
// and gives each back on off; its paint filter comes and leaves with it, an empty editor gets its picture and word, a
// second word reopens that project, the hold opens it only with all four, and reduced motion stills its ground.
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"
#include "theme.hpp"
#include "iconSet.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/playstencil/config.hpp"
#include "../../../src/support/playstencil/frames.hpp"
#include "../../../src/support/playstencil/sheet.hpp"
#include "../../../src/support/feelstencil/config.hpp"
#include "../../../src/support/feelstencil/frames.hpp"
#include "../../../src/support/feelstencil/lift.hpp"
#include "../../../src/support/feelstencil/sheet.hpp"

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  struct Session {
    QString name, word, accent, heldOn;
    std::function<bool()> on, frames, moving;
    std::function<int()> grounds;
    std::function<QString(bool, const QString&)> sheet;
    std::function<void(MainWindow&)> toggle;
  };
  static Session session(const QString& name) {
    if (name == QLatin1String("playstencil"))
      return {support::playStencilConfig().projectName, "playstencil", "blue", "playStencil", [] { return support::isPlayStencil(); },
              [] { return support::playStencilFrames(); }, [] { return support::playStencilFrames()->isMoving(); },
              [] { return support::playStencilFrames()->groundCount(); }, support::buildPlayStencilStylesheet,
              [](MainWindow& w) { w.parts.theme.togglePlayStencil(); }};
    return {support::feelStencilConfig().projectName, "feelstencil", "grass", "feelStencil", [] { return support::isFeelStencil(); },
            [] { return support::feelStencilFrames(); }, [] { return support::feelStencilFrames()->isMoving(); },
            [] { return support::feelStencilFrames()->groundCount(); }, support::buildFeelStencilStylesheet,
            [](MainWindow& w) { w.parts.theme.toggleFeelStencil(); }};
  }
  static void rows() {
    QTest::addColumn<QString>("skin");
    QTest::newRow("playstencil") << QStringLiteral("playstencil");
    QTest::newRow("feelstencil") << QStringLiteral("feelstencil");
  }
  static void seed(MainWindow& win, const QString& theme, const QString& motion, const QString& drawing, const QString& accent) {
    win.settings.themeMode = theme;
    win.settings.motionMode = motion;
    win.settings.drawingAnimations = drawing;
    win.settings.accentColor = accent;
    win.applySettings(win.settings, /*persist=*/true);
  }

 private slots:
  void initTestCase() {
    prepareGuiTestCase();
    for (const QString& name : {support::playStencilConfig().projectName, support::feelStencilConfig().projectName})
      forgetProjectsNamed(name.toLower());   // lower case, as it compares
    stencil::gui::fileStore::saveSkin(QString(), nullptr);
  }
  void cleanup() {
    if (support::isPlayStencil()) { support::setSkin(support::Skin::DEFAULT); support::applyPlayStencilLook(false); }
    if (support::isFeelStencil()) { support::setSkin(support::Skin::DEFAULT); support::applyFeelStencilLook(false); }
    support::clearMotionOverride();
    support::clearForcedDark();
  }

  void theWordDressesTheWindowStoresItsLookAndGivesItBack_data() { rows(); }
  void theWordDressesTheWindowStoresItsLookAndGivesItBack() {
    QFETCH(QString, skin);
    const Session s = session(skin);
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    seed(win, QStringLiteral("dark"), QStringLiteral("neon"), QStringLiteral("neon"), QStringLiteral("violet"));
    const QByteArray stored = settingsBytes();
    QVERIFY(!win.canvas->hasImage());
    type(win, s.word);
    QVERIFY2(s.on(), "the word turns the skin on");
    QVERIFY(!stageOf(win)->isOpen());
    QCOMPARE(win.settings.accentColor, s.accent);
    QCOMPARE(win.settings.motionMode, QString("transition"));
    QCOMPARE(win.settings.drawingAnimations, QString("transition"));
    QCOMPARE(win.settings.themeMode, QString("light"));
    QCOMPARE(qApp->styleSheet(), s.sheet(false, s.accent));
    QVERIFY2(s.frames(), "its paint filter is on");
    QCOMPARE(win.canvas->getOriginalImage().size(), QSize(1024, 768));
    QCOMPARE(int(win.canvas->getLines().size()), 11);
    const auto* pr = win.projectHost.findProject(win.projectHost.activeProjectId.toStdString());
    QVERIFY(pr);
    QCOMPARE(QString::fromStdString(pr->meta.name), s.name);
    QVERIFY(stencil::gui::iconMarkup("gear") != stencil::gui::lineArtMarkup("gear"));
    QTest::qWait(50);
    QVERIFY(!win.grab().toImage().isNull());

    type(win, s.word);
    QVERIFY(!s.on());
    QVERIFY2(!s.frames(), "the filter leaves with the skin");
    QCOMPARE(win.settings.accentColor, QString("violet"));
    QCOMPARE(win.settings.themeMode, QString("dark"));
    QCOMPARE(stencil::gui::iconMarkup("gear"), stencil::gui::lineArtMarkup("gear"));
    QVERIFY(win.findChildren<support::FeelStencilLift*>().isEmpty());
    QCOMPARE(settingsBytes(), stored);   // written back exactly as the word found it
  }

  void aSecondWordReopensTheProjectItsPictureMade_data() { rows(); }
  void aSecondWordReopensTheProjectItsPictureMade() {
    QFETCH(QString, skin);
    const Session s = session(skin);
    QJsonObject none;
    stencil::gui::fileStore::saveSkin(QString(), &none);
    QString made;
    {
      MainWindow win(nullptr, /*restoreLast=*/false);
      QVERIFY(shown(win));
      s.toggle(win);
      QVERIFY(s.on());
      QTRY_VERIFY(!win.projectHost.activeProjectId.isEmpty());
      made = win.projectHost.activeProjectId;
      s.toggle(win);
      QVERIFY(!s.on());
    }
    MainWindow again(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(again));
    s.toggle(again);
    QTRY_VERIFY(again.canvas->hasImage());
    QTRY_COMPARE(again.projectHost.activeProjectId, made);
    s.toggle(again);
  }

  void theHoldOpensItOnlyWithAllFour_data() { rows(); }
  void theHoldOpensItOnlyWithAllFour() {
    QFETCH(QString, skin);
    const Session s = session(skin);
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    seed(win, QStringLiteral("dark"), QStringLiteral("transition"), QStringLiteral("transition"), s.accent);
    QVERIFY(stageOf(win)->heldShow() != s.heldOn);
    seed(win, QStringLiteral("light"), QStringLiteral("transition"), QStringLiteral("neon"), s.accent);
    QVERIFY(stageOf(win)->heldShow() != s.heldOn);
    seed(win, QStringLiteral("light"), QStringLiteral("transition"), QStringLiteral("transition"), s.accent);
    QCOMPARE(stageOf(win)->heldShow(), s.heldOn);
    holdLogo(win, win.tools.logoBtn);
    QVERIFY2(s.on(), "its accent, Transition motion, Transition drawing and the light face: the skin");
    s.toggle(win);
    QVERIFY(!s.on());
  }

  void reducedMotionStillsTheGround_data() { rows(); }
  void reducedMotionStillsTheGround() {
    QFETCH(QString, skin);
    const Session s = session(skin);
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    s.toggle(win);
    QVERIFY(s.on());
    win.update();
    QTest::qWait(120);
    QVERIFY2(s.grounds() == 0 && !s.moving(), "STENCIL_NO_ANIM: the ground is painted still, none tracked, its clock asleep");
    s.toggle(win);
  }

  // tiles.css :hover: a hovered feelstencil toolbar tile is lifted over its neighbours, and let go when the pointer leaves.
  void aHoveredFeelStencilTileIsLifted() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    openLoaded(win);
    win.parts.theme.toggleFeelStencil();
    QToolButton* tile = nullptr;
    for (QToolButton* b : win.findChild<QToolBar*>("mainToolbar")->findChildren<QToolButton*>())
      if (!tile && b->isVisible() && b->isEnabled() && support::FeelStencilLift::isSmallTile(b)) tile = b;
    QVERIFY(tile);
    QEnterEvent enter(QPointF(4, 4), QPointF(), QPointF());
    QCoreApplication::sendEvent(tile, &enter);
    QTest::qWait(50);
    support::FeelStencilLift* layer = support::feelStencilFrames()->liftOf(&win);
    QCOMPARE(layer->hot(), static_cast<QWidget*>(tile));
    const QImage lifted = win.grab(layer->reach(tile)).toImage();
    QVERIFY(!lifted.isNull());
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(tile, &leave);
    QVERIFY(!layer->hot());
    win.parts.theme.toggleFeelStencil();
    QVERIFY(win.findChildren<support::FeelStencilLift*>().isEmpty());
  }

  // tiles.css .ic: a glyph on a tile off the toolbar (the panel's chevron) in the tile's ink, its own art back after.
  void aFeelStencilTileGlyphWearsTheTileInk() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    openLoaded(win);
    auto* chevron = win.findChild<QToolButton*>("panelCollapseBtn");
    QVERIFY(chevron);
    win.parts.theme.toggleFeelStencil();
    chevron->grab();
    const QImage glyph = chevron->icon().pixmap(QSize(16, 16), 2.0).toImage();
    int inked = 0, white = 0;
    for (int y = 0; y < glyph.height(); ++y)
      for (int x = 0; x < glyph.width(); ++x)
        if (qAlpha(glyph.pixel(x, y)) > 200) { ++inked; white += qGray(qUnpremultiply(glyph.pixel(x, y))) > 240; }
    QVERIFY2(inked > 0 && white * 10 > inked * 9, "the chevron white on its green tile");
    QVERIFY(support::feelStencilFrames()->wornGlyphs() >= 1);
    win.parts.theme.toggleFeelStencil();
    QVERIFY(!support::feelStencilFrames());
  }

  // tiles.css: the Controls pill's word and chevron white on the tile (never the window's black); settings.css keeps a
  // washed-out Settings key's outline (incognito, locked once a picture is open).
  void feelStencilKeysWearTheBrowsersInks() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    openLoaded(win);
    win.parts.theme.toggleFeelStencil();
    const QImage pill = win.tools.controlsPill->grab().toImage().convertToFormat(QImage::Format_ARGB32);
    int dark = 0;
    for (int y = 0; y < pill.height(); ++y)
      for (int x = 0; x < pill.width(); ++x) dark += QColor::fromRgba(pill.pixel(x, y)).lightness() < 60;
    QCOMPARE(dark, 0);
    QToolButton* incognito = nullptr;
    for (QToolButton* b : win.findChildren<QToolButton*>()) if (b->defaultAction() == win.acts.incognito && b->isVisible()) incognito = b;
    QVERIFY(incognito && !incognito->isEnabled());
    const QImage key = incognito->grab().toImage();
    QVERIFY2(key.pixel(key.width() / 2, 0) != key.pixel(key.width() / 2, 3), "an outline rims the washed-out key");
    win.parts.theme.toggleFeelStencil();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.playFeel.gui.moc"
