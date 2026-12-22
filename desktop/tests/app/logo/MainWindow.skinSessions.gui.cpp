// MainWindow GUI e2e — the six session words, one row each (retrowave, vice, destiny, creed, playstencil, feelstencil):
// typed into the bare window a word dresses the app in its session skin, stores its motion, drawing, accent and face as
// the user's own and gives each back on off; its paint filter comes and leaves with it, an empty editor gets its picture
// and word, a second word reopens that project, the hold opens it only with all four, and reduced motion stills a ground.
#include "skinSessionsGui.hpp"

namespace support = stencil::support;
using skinsessions::Look;
using skinsessions::Session;
using skinsessions::litSamples;
using skinsessions::rows;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static Session session(const QString& skin) {
    const Look night{"light", "water", "particles", "grass"}, day{"light", "neon", "neon", "grass"}, play{"dark", "neon", "neon", "violet"};
    const QSize wide(1024, 768);
    if (skin == "retrowave")
      return {skin, skin, "neonOn", "retrowave", skin, night, {"dark", "neon", "neon", "violet"}, wide, 7, support::retrowaveConfig().sceneVersion,
              [] { return support::isRetrowave(); }, [] { return bool(support::retrowaveFrames()); }, support::buildRetrowaveStylesheet,
              [](MainWindow& w) { w.parts.theme.toggleRetrowave(); }, dressedRetrowave};
    if (skin == "vice")
      return {skin, "bewisenovice", "pinkVibe", "beWiseNovice", skin, night, {"dark", "neon", "neon", "pink"}, QSize(720, 1018), 7,
              support::viceConfig().sceneVersion, [] { return support::isVice(); }, [] { return bool(support::viceFrames()); },
              support::buildViceStylesheet, [](MainWindow& w) { w.parts.theme.toggleVice(); }, dressedVice};
    if (skin == "destiny")
      return {support::destinyConfig().projectName, "lookofdestiny", "firework", "lookOfDestiny", "", day, {"dark", "fire", "particles", "crimson"},
              wide, 7, 0, [] { return support::isDestiny(); }, [] { return bool(support::destinyFrames()); }, support::buildDestinyStylesheet,
              [](MainWindow& w) { w.parts.theme.toggleDestiny(); },
              [](MainWindow& w) { QCOMPARE(stencil::gui::iconMarkup("gear"), support::destinyIconSvg("gear")); plainGrab(w); }};
    if (skin == "creed")
      return {support::creedConfig().projectName, "stencilcreed", "waterShow", "stencilCreed", "", day, {"light", "water", "particles", "aqua"},
              wide, 7, 0, [] { return support::isCreed(); }, [] { return bool(support::creedFrames()); }, support::buildCreedStylesheet,
              [](MainWindow& w) { w.parts.theme.toggleCreed(); }, plainGrab};
    const bool feel = skin == "feelstencil";
    return {feel ? support::feelStencilConfig().projectName : support::playStencilConfig().projectName, skin, "", feel ? "feelStencil" : "playStencil", "",
            play, {"light", "transition", "transition", feel ? "grass" : "blue"}, wide, 11, 0,
            [feel] { return feel ? support::isFeelStencil() : support::isPlayStencil(); },
            [feel] { return feel ? bool(support::feelStencilFrames()) : bool(support::playStencilFrames()); },
            feel ? support::buildFeelStencilStylesheet : support::buildPlayStencilStylesheet,
            [feel](MainWindow& w) { feel ? w.parts.theme.toggleFeelStencil() : w.parts.theme.togglePlayStencil(); },
            [](MainWindow& w) { QVERIFY(stencil::gui::iconMarkup("gear") != stencil::gui::lineArtMarkup("gear")); plainGrab(w); }};
  }
  static void seed(MainWindow& win, const Look& l) {
    win.settings.themeMode = l.theme;
    win.settings.motionMode = l.motion;
    win.settings.drawingAnimations = l.drawing;
    win.settings.accentColor = l.accent;
    win.applySettings(win.settings, /*persist=*/true);
  }
  static void plainGrab(MainWindow& w) { QTest::qWait(50); QVERIFY(!w.grab().toImage().isNull()); }
  static void dressedRetrowave(MainWindow& win) {
    QCOMPARE(stencil::gui::themePalette(true).bgPage.name(), QString("#0a0220"));
    QVERIFY(settingsBytes().contains("\"neon\""));
    QJsonObject scenes;
    stencil::gui::fileStore::loadSkin(&scenes);
    QCOMPARE(scenes.value("retrowave").toObject().value("id").toString(), win.projectHost.activeProjectId);
    QTest::qWait(50);
    QTRY_VERIFY2(litSamples(win.grab().toImage(), true) > 50, "the skin's paint is on screen");
  }
  // Vice wears every toolbar glyph its weapon card, none blank, and its tiles are on screen.
  static void dressedVice(MainWindow& win) {
    QTest::qWait(50);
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
        QVERIFY2(ink, qPrintable("a glyph went blank: " + b->objectName() + " " + b->toolTip() + " " + req.name));
        if (!known) continue;
        ++named;
        QVERIFY2(support::hasViceIcon(req.name), qPrintable("no card for " + req.name));
        QCOMPARE(stencil::gui::iconMarkup(req.name), support::viceIconSvg(req.name));
      }
    QVERIFY2(named > 5, "the toolbars' glyphs are the icon set's");
    QVERIFY2(litSamples(win.grab().toImage(), false) > 50, "the skin's paint is on screen");
  }

 private slots:
  void initTestCase() {
    prepareGuiTestCase();
    for (const char* skin : {"retrowave", "vice", "destiny", "creed", "playstencil", "feelstencil"})
      forgetProjectsNamed(session(QString::fromLatin1(skin)).name.toLower());   // lower case, as it compares
    stencil::gui::fileStore::saveSkin(QString(), nullptr);
  }
  void cleanup() {
    using support::Skin;
    if (support::isRetrowave()) { support::setSkin(Skin::DEFAULT); support::applyRetrowaveLook(false); }
    if (support::isVice()) { support::setSkin(Skin::DEFAULT); support::applyViceLook(false); }
    if (support::isDestiny()) { support::setSkin(Skin::DEFAULT); support::applyDestinyLook(false); }
    if (support::isCreed()) { support::setSkin(Skin::DEFAULT); support::applyCreedLook(false); }
    if (support::isPlayStencil()) { support::setSkin(Skin::DEFAULT); support::applyPlayStencilLook(false); }
    if (support::isFeelStencil()) { support::setSkin(Skin::DEFAULT); support::applyFeelStencilLook(false); }
    support::clearMotionOverride();
    support::clearForcedDark();
  }

  void theWordDressesTheWindowStoresItsLookAndGivesItBack_data() { rows(); }
  void theWordDressesTheWindowStoresItsLookAndGivesItBack() {
    QFETCH(QString, skin);
    const Session s = session(skin);
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    seed(win, s.before);
    const QByteArray stored = settingsBytes();
    QVERIFY(!win.canvas->hasImage());
    type(win, s.word);
    QVERIFY2(s.on(), "the word turns the skin on");
    QVERIFY(!stageOf(win)->isOpen());
    QCOMPARE(win.settings.accentColor, s.after.accent);
    QCOMPARE(win.settings.motionMode, s.after.motion);
    QCOMPARE(win.settings.drawingAnimations, s.after.drawing);
    QCOMPARE(win.settings.themeMode, s.after.theme);
    const bool dark = s.after.theme == QLatin1String("dark");
    QVERIFY2(!dark || (win.painted.dark && support::skinDark()), "the skin wears the dark face");
    QCOMPARE(qApp->styleSheet(), stencil::support::solidSheet(s.sheet(dark, s.after.accent)));
    QVERIFY2(s.frames(), "its paint filter is on");
    QCOMPARE(win.canvas->getOriginalImage().size(), s.picture);
    QCOMPARE(int(win.canvas->getLines().size()), s.lines);
    const auto* pr = win.projectHost.findProject(win.projectHost.activeProjectId.toStdString());
    QVERIFY(pr);
    QCOMPARE(QString::fromStdString(pr->meta.name), s.name);
    QJsonObject scenes;
    const QString recorded = stencil::gui::fileStore::loadSkin(&scenes);
    QVERIFY(!recorded.isEmpty());
    if (!s.sceneKey.isEmpty()) QCOMPARE(recorded, s.sceneKey);
    if (s.sceneVersion) QCOMPARE(scenes.value(recorded).toObject().value("version").toInt(), s.sceneVersion);
    s.dressed(win);
    if (QTest::currentTestFailed()) return;

    type(win, s.word);
    QVERIFY(!s.on());
    QVERIFY2(!s.frames(), "the filter leaves with the skin");
    QCOMPARE(win.settings.accentColor, s.before.accent);
    QCOMPARE(win.settings.themeMode, s.before.theme);
    if (skin == "retrowave") QCOMPARE(support::motionMode(), support::MotionMode::WATER);
    QCOMPARE(stencil::gui::iconMarkup("gear"), stencil::gui::lineArtMarkup("gear"));
    QVERIFY(win.findChildren<support::FeelStencilLift*>().isEmpty());
    QCOMPARE(qApp->styleSheet(), stencil::support::solidSheet(stencil::gui::buildStylesheet(s.before.theme == QLatin1String("dark"), s.before.accent)));
    QCOMPARE(settingsBytes(), stored);   // written back exactly as the word found it
  }

  void aSecondWordReopensTheProjectItsPictureMade_data() { rows(); }
  void aSecondWordReopensTheProjectItsPictureMade() {
    QFETCH(QString, skin);
    const Session s = session(skin);
    QJsonObject none;
    stencil::gui::fileStore::saveSkin(QString(), &none);   // no scene recorded yet: the first word paints one
    QString made;
    {
      MainWindow win(nullptr, /*restoreLast=*/false);
      QVERIFY(shown(win));
      if (skin == "retrowave") seed(win, s.after);
      s.toggle(win);
      QVERIFY(s.on());
      QTRY_VERIFY(!win.projectHost.activeProjectId.isEmpty());
      made = win.projectHost.activeProjectId;
      s.toggle(win);
      QVERIFY(!s.on());
    }
    MainWindow again(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(again));
    QVERIFY(!again.canvas->hasImage());
    s.toggle(again);
    QTRY_VERIFY(again.canvas->hasImage());
    QTRY_COMPARE(again.projectHost.activeProjectId, made);   // the same picture: its project, not a new one
    s.toggle(again);
  }

  // One setting short of the word's four (the other face; then the wrong drawing) plays another show; all four, its own.
  void theHoldOpensItOnlyWithAllFour_data() { rows(); }
  void theHoldOpensItOnlyWithAllFour() {
    QFETCH(QString, skin);
    const Session s = session(skin);
    const Look& a = s.after;
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    const QString otherFace = a.theme == QLatin1String("dark") ? "light" : "dark", wrongDrawing = a.drawing == "neon" ? "particles" : "neon";
    for (const Look& shortOne : {Look{otherFace, a.motion, a.drawing, a.accent}, Look{a.theme, a.motion, wrongDrawing, a.accent}}) {
      seed(win, shortOne);
      if (s.heldOff.isEmpty()) QVERIFY(stageOf(win)->heldShow() != s.heldOn);
      else QCOMPARE(stageOf(win)->heldShow(), s.heldOff);
    }
    seed(win, a);
    QCOMPARE(stageOf(win)->heldShow(), s.heldOn);
    holdLogo(win, win.tools.logoBtn);
    QVERIFY2(s.on(), "its accent, motion, drawing and face: the skin");
    QVERIFY(!stageOf(win)->isOpen());
    s.toggle(win);
    QVERIFY(!s.on());
  }

  void reducedMotionStillsTheGround_data() { rows(/*grounded=*/true); }
  void reducedMotionStillsTheGround() {
    QFETCH(QString, skin);
    const Session s = session(skin);
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    s.toggle(win);
    QVERIFY(s.on());
    win.update();
    QTest::qWait(120);
    const auto still = [&skin] {
      if (skin == "destiny") return support::destinyFrames()->groundCount() == 0 && !support::destinyFrames()->isDrifting();
      if (skin == "creed") return support::creedFrames()->groundCount() == 0 && !support::creedFrames()->isMoving();
      if (skin == "playstencil") return support::playStencilFrames()->groundCount() == 0 && !support::playStencilFrames()->isMoving();
      return support::feelStencilFrames()->groundCount() == 0 && !support::feelStencilFrames()->isMoving();
    };
    QVERIFY2(still(), "STENCIL_NO_ANIM: the ground is painted still, none tracked, its clock asleep");
    s.toggle(win);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.skinSessions.gui.moc"
#include "../../../src/support/sheets/solidBorders.hpp"   // the applied sheet is the skin's made whole
