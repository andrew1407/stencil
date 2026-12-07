// MainWindow GUI e2e — The destiny and creed words, one row each: typed into the bare window a word dresses the app in
// its session skin, stores its motion, Particles drawing, accent and face as the user's own and gives each back on off;
// its paint filter comes and leaves with it, its glyphs are its own, an empty editor gets its picture and word, a second
// word reopens that project, and the hold opens it only with all four.
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"
#include "theme.hpp"
#include "iconSet.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/destiny/config.hpp"
#include "../../../src/support/destiny/frames.hpp"
#include "../../../src/support/destiny/icons.hpp"
#include "../../../src/support/destiny/sheet.hpp"
#include "../../../src/support/creed/config.hpp"
#include "../../../src/support/creed/frames.hpp"
#include "../../../src/support/creed/sheet.hpp"

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  struct Session {
    QString name, word, accent, motion, theme, heldOff, heldOn;
    int sceneVersion;
    std::function<bool()> on, frames, moving;
    std::function<int()> grounds;
    std::function<QString(bool, const QString&)> sheet;
    std::function<void(MainWindow&)> toggle;
  };
  static Session session(const QString& name) {
    if (name == QLatin1String("destiny"))
      return {support::destinyConfig().projectName, "lookofdestiny", "crimson", "fire", "dark", "firework", "lookOfDestiny",
              support::destinyConfig().sceneVersion, [] { return support::isDestiny(); }, [] { return support::destinyFrames(); },
              [] { return support::destinyFrames()->isDrifting(); }, [] { return support::destinyFrames()->groundCount(); },
              support::buildDestinyStylesheet, [](MainWindow& w) { w.parts.theme.toggleDestiny(); }};
    return {support::creedConfig().projectName, "stencilcreed", "aqua", "water", "light", "waterShow", "stencilCreed",
            support::creedConfig().sceneVersion, [] { return support::isCreed(); }, [] { return support::creedFrames(); },
            [] { return support::creedFrames()->isMoving(); }, [] { return support::creedFrames()->groundCount(); },
            support::buildCreedStylesheet, [](MainWindow& w) { w.parts.theme.toggleCreed(); }};
  }
  static void rows() {
    QTest::addColumn<QString>("skin");
    QTest::newRow("destiny") << QStringLiteral("destiny");
    QTest::newRow("creed") << QStringLiteral("creed");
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
    for (const char* name : {"look of destiny", "stencil creed"}) forgetProjectsNamed(QLatin1String(name));   // lower case, as it compares
    stencil::gui::fileStore::saveSkin(QString(), nullptr);
  }
  void cleanup() {
    if (support::isDestiny()) { support::setSkin(support::Skin::DEFAULT); support::applyDestinyLook(false); }
    if (support::isCreed()) { support::setSkin(support::Skin::DEFAULT); support::applyCreedLook(false); }
    support::clearMotionOverride();
    support::clearForcedDark();
  }

  void theWordDressesTheWindowStoresItsLookAndGivesItBack_data() { rows(); }
  void theWordDressesTheWindowStoresItsLookAndGivesItBack() {
    QFETCH(QString, skin);
    const Session s = session(skin);
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    seed(win, QStringLiteral("light"), QStringLiteral("neon"), QStringLiteral("neon"), QStringLiteral("grass"));
    const QByteArray stored = settingsBytes();
    QVERIFY(!win.canvas->hasImage());
    type(win, s.word);
    QVERIFY2(s.on(), "the word turns the skin on");
    QVERIFY(!stageOf(win)->isOpen());
    QCOMPARE(win.settings.accentColor, s.accent);
    QCOMPARE(win.settings.motionMode, s.motion);
    QCOMPARE(win.settings.drawingAnimations, QString("particles"));
    QCOMPARE(win.settings.themeMode, s.theme);
    const bool dark = s.theme == QLatin1String("dark");
    QCOMPARE(qApp->styleSheet(), s.sheet(dark, s.accent));
    QVERIFY2(s.frames(), "its paint filter is on");
    QCOMPARE(win.canvas->getOriginalImage().size(), QSize(1024, 768));
    QCOMPARE(int(win.canvas->getLines().size()), 7);
    const auto* pr = win.projectHost.findProject(win.projectHost.activeProjectId.toStdString());
    QVERIFY(pr);
    QCOMPARE(QString::fromStdString(pr->meta.name), s.name);
    QJsonObject scenes;
    QVERIFY(!stencil::gui::fileStore::loadSkin(&scenes).isEmpty());
    if (skin == QLatin1String("destiny")) QCOMPARE(stencil::gui::iconMarkup("gear"), support::destinyIconSvg("gear"));
    QTest::qWait(50);
    QVERIFY(!win.grab().toImage().isNull());

    type(win, s.word);
    QVERIFY(!s.on());
    QVERIFY2(!s.frames(), "the filter leaves with the skin");
    QCOMPARE(win.settings.accentColor, QString("grass"));
    QCOMPARE(win.settings.themeMode, QString("light"));
    QCOMPARE(stencil::gui::iconMarkup("gear"), stencil::gui::lineArtMarkup("gear"));
    QCOMPARE(qApp->styleSheet(), stencil::gui::buildStylesheet(false, QStringLiteral("grass")));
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
    const QString other = s.theme == QLatin1String("dark") ? QStringLiteral("light") : QStringLiteral("dark");
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    seed(win, other, s.motion, QStringLiteral("particles"), s.accent);
    QCOMPARE(stageOf(win)->heldShow(), s.heldOff);
    seed(win, s.theme, s.motion, QStringLiteral("neon"), s.accent);
    QCOMPARE(stageOf(win)->heldShow(), s.heldOff);
    seed(win, s.theme, s.motion, QStringLiteral("particles"), s.accent);
    QCOMPARE(stageOf(win)->heldShow(), s.heldOn);
    holdLogo(win, win.tools.logoBtn);
    QVERIFY2(s.on(), "its accent, motion, Particles drawing and face: the skin");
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

  // tiles.css: destiny's worded draw keys light under the pointer exactly as a selector does (user report).
  void aDestinyDrawKeyLightsLikeASelector() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    openLoaded(win);
    win.parts.theme.toggleDestiny();
    QToolBar* bar = win.findChild<QToolBar*>("mainToolbar");
    QWidget *key = nullptr, *combo = nullptr;
    for (QToolButton* b : bar->findChildren<QToolButton*>()) if (b->isVisible() && b->objectName() == QLatin1String("drawFaceBtn")) key = b;
    for (QComboBox* c : bar->findChildren<QComboBox*>()) if (c->isVisible()) combo = c;
    QVERIFY(key && combo);
    const auto rim = [](QWidget* w) { const QImage im = w->grab().toImage(); return QColor(im.pixel(0, im.height() / 2)).name(); };
    const auto hovered = [&](QWidget* w) {
      QTest::mouseMove(w, QPoint(w->width() / 2, w->height() / 2));
      QTest::qWait(200);
      return rim(w);
    };
    const QString rest = rim(key);
    QCOMPARE(hovered(key), hovered(combo));
    QVERIFY2(hovered(key) != rest, "the key's rim lights");
    win.parts.theme.toggleDestiny();
  }

  // Each word's own toolbar art still plays its glyph's hover motion: creed's rings were untraced and undo stood still
  // (user report), and destiny's forged wipe was a clip-path QSvgRenderer ignores.
  void aSkinsToolGlyphPlaysItsHoverMotion_data() { rows(); }
  void aSkinsToolGlyphPlaysItsHoverMotion() {
    QFETCH(QString, skin);
    const Session s = session(skin);
    const auto motion = withMotion();
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    openLoaded(win);
    s.toggle(win);
    win.acts.undo->setEnabled(true);
    QToolButton* undo = nullptr;
    for (QToolButton* b : win.findChild<QToolBar*>("mainToolbar")->findChildren<QToolButton*>())
      if (b->isVisible() && b->defaultAction() == win.acts.undo) undo = b;
    QVERIFY(undo);
    QTest::qWait(150);
    QVERIFY2(stencil::gui::iconRequestForKey(undo->icon().cacheKey(), nullptr), "the skin's glyph traces back to `undo`");
    const QImage rest = undo->grab().toImage();
    undo->setAttribute(Qt::WA_UnderMouse, true);
    QEnterEvent enter(QPointF(4, 4), QPointF(), QPointF());
    QCoreApplication::sendEvent(undo, &enter);
    QTest::qWait(60);
    QVERIFY2(undo->grab().toImage() != rest, "the arrow is mid-draw");
    undo->setAttribute(Qt::WA_UnderMouse, false);
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(undo, &leave);
    s.toggle(win);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.destinyCreed.gui.moc"
