// MainWindow GUI e2e — destiny's and creed's own toolbar art: destiny's worded draw keys light like a selector, and each
// word's tool glyph plays its hover motion, and creed's dead Reset All wears one whole rim. The words' session rows (dress, store, reopen, hold, still ground) are
// MainWindow.skinSessions.gui.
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
#include "../../../src/dialogs/settings/SettingsDialog.hpp"

#include <QSet>
#include <QtMath>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static void rows() {
    QTest::addColumn<QString>("skin");
    QTest::newRow("destiny") << QStringLiteral("destiny");
    QTest::newRow("creed") << QStringLiteral("creed");
  }
  static void toggle(MainWindow& w, const QString& skin) {
    if (skin == QLatin1String("destiny")) w.parts.theme.toggleDestiny();
    else w.parts.theme.toggleCreed();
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
    const auto motion = withMotion();
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    openLoaded(win);
    toggle(win, skin);
    win.acts.undo->setEnabled(true);
    QToolButton* undo = nullptr;
    for (QToolButton* b : win.findChild<QToolBar*>("mainToolbar")->findChildren<QToolButton*>())
      if (b->isVisible() && b->defaultAction() == win.acts.undo) undo = b;
    QVERIFY(undo);
    QTest::qWait(150);
    QTRY_VERIFY2(stencil::gui::iconRequestForKey(undo->icon().cacheKey(), nullptr), "the skin's glyph traces back to `undo`");
    const QImage rest = undo->grab().toImage();
    undo->setAttribute(Qt::WA_UnderMouse, true);
    QEnterEvent enter(QPointF(4, 4), QPointF(), QPointF());
    QCoreApplication::sendEvent(undo, &enter);
    QTest::qWait(60);
    QTRY_VERIFY2(undo->grab().toImage() != rest, "the arrow is mid-draw");
    undo->setAttribute(Qt::WA_UnderMouse, false);
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(undo, &leave);
    toggle(win, skin);
  }
  // Visuals ▸ Reset All under creed: flush right under Edit… (the footer clears the body's scrollbar gutter and a row's
  // pad), and its dead rim one colour along each side: a translucent QSS border broke at its corners (user report).
  void creedsDeadResetAllIsOneWholeRimUnderEdit() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    win.parts.theme.toggleCreed();
    stencil::gui::SettingsDialog settings(win.settings, &win);
    settings.show();
    QVERIFY(QTest::qWaitForWindowExposed(&settings));
    auto* edit = settings.findChild<QPushButton*>("toolbarLookEdit");
    QPushButton* reset = nullptr;
    for (QPushButton* b : settings.findChildren<QPushButton*>()) if (b->text() == QLatin1String("Reset All")) reset = b;
    QVERIFY(edit && reset);
    const auto rightOf = [&](QWidget* b) { return b->mapTo(&settings, QPoint(b->width(), 0)).x(); };
    QCOMPARE(rightOf(reset), rightOf(edit));
    reset->setEnabled(false);   // dead: the face under test (creed's own accent may leave it live)
    QApplication::processEvents();
    const QImage im = reset->grab().toImage();
    const qreal dpr = im.devicePixelRatio();
    const int inset = qCeil(5 * dpr), mid = im.height() / 2;   // from where the 5px corners meet the sides
    QSet<QRgb> top, left;
    for (int x = inset; x < im.width() - inset; ++x) top.insert(im.pixel(x, 0));
    for (int y = inset; y < im.height() - inset; ++y) left.insert(im.pixel(0, y));
    QVERIFY2(top.size() == 1 && left.size() == 1, "one colour along the top and down the side");
    QCOMPARE(QColor(im.pixel(im.width() / 2, 0)).name(), QColor(im.pixel(0, mid)).name());
    settings.close();
    win.parts.theme.toggleCreed();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.destinyCreed.gui.moc"
