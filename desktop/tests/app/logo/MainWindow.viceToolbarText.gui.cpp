// MainWindow GUI e2e — words, glyphs and grips under the skins against the browser: a caption whole after a partial
// repaint, the fit glyph in the selector's pink, the pointer readout in the HUD's heavy green, the incognito lenses and
// the more dots (iconsVice.json), and the resizers unseen at rest and accent lit (css/vice/tiles.css, ground.css, tokens.css).
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"
#include "ChatDock.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/vice/icons.hpp"
#include "../../../src/support/vice/inks.hpp"
#include "../../../src/support/skin/SkinLookStrategy.hpp"
#include "../../../src/support/tip/tipContent.hpp"

#include <QComboBox>
#include <QEnterEvent>
#include <QSplitter>
#include <QLabel>
#include <QToolButton>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static void dress(MainWindow& win, const char* word) {
    win.settings.motionMode = "water";
    win.applySettings(win.settings, /*persist=*/true);
    QTest::qWait(30);
    QTest::keyClicks(QApplication::focusWidget() ? QApplication::focusWidget() : &win, QString::fromLatin1(word));
    QTest::qWait(300);
  }
  static int pinkish(const QImage& img, const QColor& pink) {
    int n = 0;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x)
        if (const QColor c = img.pixelColor(x, y); c.alpha() > 128 && std::abs(c.red() - pink.red()) + std::abs(c.green() - pink.green()) + std::abs(c.blue() - pink.blue()) < 60) ++n;
    return n;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() {
    if (support::isVice()) support::applyViceLook(false);
    if (support::isRetrowave()) support::applyRetrowaveLook(false);
    support::setSkin(support::Skin::DEFAULT);
  }

  // A caption is laid as wide as its words, and a repaint of its right part lands there (a "Co" left of "Color").
  void everyToolbarCaptionStaysWhole() {
    for (const char* word : {"", "retrowave", "bewisenovice"}) {
      MainWindow win(nullptr, /*restoreLast=*/false);
      win.resize(1400, 860);
      openLoaded(win);
      if (*word) dress(win, word);
      QTest::qWait(60);
      int seen = 0;
      for (QLabel* label : win.tools.styleToolbar->findChildren<QLabel*>()) {
        if (!label->isVisible() || label->text().trimmed().isEmpty() || label->textFormat() == Qt::RichText) continue;
        ++seen;
        QVERIFY2(label->width() >= label->sizeHint().width(),
                 qPrintable(QStringLiteral("\"%1\" is %2px of its %3 (%4)").arg(label->text()).arg(label->width()).arg(label->sizeHint().width()).arg(word)));
        const QRect at(label->mapTo(&win, QPoint()), label->size());
        const auto shown = [&] { return win.screen()->grabWindow(win.winId(), at.x(), at.y(), at.width(), at.height()).toImage(); };
        const QImage before = shown();
        label->update(QRect(label->width() / 2, 0, label->width() - label->width() / 2, label->height()));
        QTest::qWait(40);
        QVERIFY2(shown() == before, qPrintable(QStringLiteral("\"%1\" changed on a repaint of its right half (%2)").arg(label->text(), word)));
      }
      QVERIFY2(seen >= 4, "the Line and Point captions were not found");
      cleanup();
    }
  }

  // tiles.css: a selector shows its value in the pink, its glyph too (.ic is currentColor).
  void theFitSelectorsGlyphIsPink() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 860);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dress(win, "bewisenovice");
    QVERIFY(support::isVice());
    QComboBox* fit = win.tools.pageFit;
    QVERIFY(fit);
    const QImage glyph = fit->itemIcon(fit->currentIndex()).pixmap(QSize(42, 42)).toImage().convertToFormat(QImage::Format_ARGB32);
    keepForCompare(fit->grab().toImage(), QStringLiteral("fit-combo-desktop.png"));
    QVERIFY2(pinkish(glyph, support::viceTokensNow().pink) > 20, "the fit glyph is not in the selector's pink");
  }

  // ground.css: .coord-status wears #image-info's heavy face in the money green, from the app sheet, not a local one.
  void thePointerReadoutIsTheHudsFace() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 860);
    openLoaded(win);
    dress(win, "bewisenovice");
    QVERIFY(win.status);
    QVERIFY2(win.status->styleSheet().isEmpty(), "a local sheet outranks the skin's");
    QCOMPARE(win.status->font().family(), win.tools.imageSizeInfo->font().family());
    QCOMPARE(win.status->palette().color(QPalette::WindowText), support::viceTokensNow().money);
    win.status->setText(QStringLiteral("Pixel (57, 377) · Page (0.92, 6.12) in · To edge (10.77, 10.42) in"));
    QTest::qWait(40);
    keepForCompare(win.status->grab().toImage(), QStringLiteral("readout-desktop.png"));
  }

  // iconsVice.json incognito: the lenses are sheen-filled solids under the bridge and shine, bright, not black.
  void theIncognitoLensesAreSheen() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 860);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dress(win, "bewisenovice");
    const QIcon icon = win.acts.incognito->icon();
    for (const QIcon::Mode mode : {QIcon::Normal, QIcon::Disabled}) {
      const QImage img = icon.pixmap(QSize(64, 64), 1.0, mode).toImage().convertToFormat(QImage::Format_ARGB32);
      keepForCompare(img, QStringLiteral("incognito-%1-desktop.png").arg(mode == QIcon::Normal ? "on" : "dead"));
      const QColor lens = img.pixelColor(img.width() * 9 / 32, img.height() * 24 / 32);   // left lens, 9.5/23.5 of 32
      QVERIFY2(lens.alpha() > 200 && lens.lightness() > 80, qPrintable(QStringLiteral("the lens is %1").arg(lens.name())));
    }
  }

  // iconsVice.json more and dots: the three dots are flat #ff6fcf pieces, outlined, on the composer's more button
  // and in the bare glyph.
  void theMoreDotsArePink() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 860);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dress(win, "bewisenovice");
    const QColor dot = support::viceTokensNow().pink;   // glyphs.css: the dots' middle stop is the accent's pink
    for (const char* name : {"more", "dots"}) {
      const QImage art = support::viceIconImage(QString::fromLatin1(name), 2).convertToFormat(QImage::Format_ARGB32);
      keepForCompare(art, QStringLiteral("icon-%1-desktop.png").arg(name));
      QVERIFY2(pinkish(art, dot) > 30, qPrintable(QStringLiteral("%1's dots are not pink").arg(name)));
    }
    win.acts.chat->trigger();
    QTest::qWait(400);
    auto* more = win.findChild<QToolButton*>("chatMore");
    QVERIFY(more && more->isVisible());
    const QImage shot = more->grab().toImage().convertToFormat(QImage::Format_ARGB32);
    keepForCompare(shot, QStringLiteral("chat-more-desktop.png"));
    QVERIFY2(pinkish(shot, dot) >= 3, "the composer's more shows no pink dots");   // three dots of a 16px glyph at 1x
    // Under a grass accent the dots are the grass's vice colour, nothing of the pink left.
    win.settings.accentColor = QStringLiteral("grass");
    win.applySettings(win.settings, /*persist=*/false);
    QTest::qWait(300);
    const QColor grass = support::viceTokensNow().pink;
    QVERIFY2(grass.green() > grass.red(), qPrintable(grass.name()));
    const QImage art = support::viceIconImage(QStringLiteral("more"), 2).convertToFormat(QImage::Format_ARGB32);
    keepForCompare(art, QStringLiteral("icon-more-grass-desktop.png"));
    QVERIFY2(pinkish(art, grass) > 30, "the dots follow the accent");
    QCOMPARE(pinkish(art, QColor("#ff6fcf")), 0);
    const QImage greenMore = more->grab().toImage().convertToFormat(QImage::Format_ARGB32);
    keepForCompare(greenMore, QStringLiteral("chat-more-grass-desktop.png"));
    QVERIFY2(pinkish(greenMore, grass) >= 3, "the composer's more takes the accent too");
  }

  // tokens.css --border-main transparent: the panel's and the chat log's resizers show nothing at rest, the pink lit.
  void theResizersRestUnseenAndLightInTheAccent() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1400, 860);
    openLoaded(win);
    dress(win, "bewisenovice");
    win.acts.chat->trigger();
    QTest::qWait(400);
    QWidget* panel = win.parts.dockChrome.panelGrip;
    auto* split = win.findChild<stencil::gui::ChatDock*>()->findChild<QSplitter*>();
    QVERIFY(panel && split && split->count() > 1);
    const QColor accent = support::skinLook().gripInk(stencil::gui::currentPalette(), support::skinDark()).lit;   // layout/coord/panel.css: --accent
    int n = 0;
    for (QWidget* grip : {panel, static_cast<QWidget*>(split->handle(1))}) {
      QVERIFY(grip->isVisible());
      const QRect at(grip->mapTo(&win, QPoint()), grip->size());
      const QImage rest = win.grab(at).toImage();
      grip->hide();
      const QImage bare = win.grab(at).toImage();
      grip->show();
      QVERIFY2(rest == bare, qPrintable(QStringLiteral("resizer %1 shows at rest").arg(n)));
      QEnterEvent enter(QPointF(2, 2), QPointF(2, 2), grip->mapToGlobal(QPointF(2, 2)));
      QApplication::sendEvent(grip, &enter);
      QTest::qWait(350);
      const QImage lit = win.grab(at).toImage();
      keepForCompare(rest, QStringLiteral("resizer%1-rest-desktop.png").arg(n));
      keepForCompare(lit, QStringLiteral("resizer%1-hover-desktop.png").arg(n));
      QVERIFY2(pinkish(lit.convertToFormat(QImage::Format_ARGB32), accent) > 10, qPrintable(QStringLiteral("resizer %1 is not accent lit").arg(n)));
      QEvent leave(QEvent::Leave);
      QApplication::sendEvent(grip, &leave);
      ++n;
    }
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.viceToolbarText.gui.moc"
