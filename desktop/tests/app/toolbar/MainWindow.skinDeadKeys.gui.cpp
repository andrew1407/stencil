// MainWindow GUI e2e — the skins' dead keys and empty card as the browser draws them (css/<skin>/tiles.css): destiny's
// dead Draw pair an unlit slot, creed's without the cap's bevel, playstencil's dead glyph filling its box at 2x,
// a dead glyph in its words' ink, as currentColor draws it; retrowave's card a neon tube; and a double-click putting
// Thickness and Size back (browser dblReset.js).
#include "../../MainWindow.gui.hpp"
#include "../../MainWindowSkin.gui.hpp"
#include "control/dblReset.hpp"
#include "feelstencil/inks.hpp"
#include "playstencil/icons.hpp"
#include "retrowave/tokens.hpp"
#include "skin/SkinLookStrategy.hpp"
#include "../../../src/app/selection/SelectedLineBar.hpp"

#include <QDialog>
#include <QLineEdit>
#include <QSpinBox>

namespace support = stencil::support;

namespace {
  // The ink's rows: the topmost and bottommost with any alpha.
  std::pair<int, int> inkRows(const QImage& img) {
    int top = -1, bottom = -1;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x)
        if (qAlpha(img.pixel(x, y)) > 40) { if (top < 0) top = y; bottom = y; break; }
    return {top, bottom};
  }
  // The most opaque pixel: the ink a glyph was drawn in.
  QColor inkOf(const QImage& img) {
    QColor best(0, 0, 0, 0);
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x)
        if (qAlpha(img.pixel(x, y)) > best.alpha()) best = QColor::fromRgba(qUnpremultiply(img.pixel(x, y)));
    return best;
  }
  bool sameInk(const QColor& a, const QColor& b) {
    return std::abs(a.red() - b.red()) + std::abs(a.green() - b.green()) + std::abs(a.blue() - b.blue()) < 12 && std::abs(a.alpha() - b.alpha()) < 6;
  }
}  // namespace

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  // The skin's sample, then nothing open: Start and Line lie dead, the card shows.
  static void wearClosed(MainWindow& win, support::Skin skin) {
    win.parts.theme.toggleSkin(skin);
    QTest::qWait(400);
    QTimer::singleShot(300, [] { if (auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget())) d->accept(); });
    win.acts.closeProject->trigger();
    QTest::qWait(600);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void deadDrawKeysLieDeadInEverySkin() {
    MainWindow win(nullptr, false);
    QVERIFY(shown(win));
    wearClosed(win, support::Skin::DESTINY);
    QToolButton* start = win.tools.startDrawBtn;
    QVERIFY(start && !start->isEnabled());
    const QImage slot = start->grab().toImage();
    QVERIFY2(qRed(slot.pixel(slot.width() / 2, slot.height() - 4)) < 90, "destiny: a dead Start is an unlit slot, not burning red");
    win.parts.theme.toggleSkin(support::Skin::DESTINY);
    QTest::qWait(300);

    wearClosed(win, support::Skin::CREED);
    QVERIFY(!start->isEnabled());
    const QImage cap = start->grab().toImage();
    const QRgb lit = cap.pixel(cap.width() / 2, 2), under = cap.pixel(cap.width() / 2, 5);
    QVERIFY2(qRed(lit) <= qRed(under) + 12, "creed: a dead key wears no bevel along its top");
    win.parts.theme.toggleSkin(support::Skin::CREED);
    QTest::qWait(300);

    wearClosed(win, support::Skin::PLAYSTENCIL);
    const QImage dead = support::playStencilToolIcon(QStringLiteral("play"), false, 18, 2.0)
                            .pixmap(QSize(18, 18), 2.0, QIcon::Disabled).toImage();
    const auto [top, bottom] = inkRows(dead);
    QVERIFY2(top >= 0 && bottom - top > dead.height() / 2, "playstencil: a dead glyph at 2x fills its box, not a corner of it");
    win.parts.theme.toggleSkin(support::Skin::PLAYSTENCIL);
    QTest::qWait(300);
  }

  void aDeadGlyphTakesItsWordsInk() {
    MainWindow win(nullptr, false);
    QVERIFY(shown(win));
    for (const support::Skin skin : {support::Skin::FEELSTENCIL, support::Skin::RETROWAVE, support::Skin::VICE}) {
      wearClosed(win, skin);
      QToolButton* start = win.tools.startDrawBtn;
      QVERIFY(!start->isEnabled());
      const QColor words = start->palette().color(QPalette::Disabled, QPalette::ButtonText);
      const QColor glyph = inkOf(start->icon().pixmap(QSize(18, 18), 2.0, QIcon::Disabled).toImage());
      QVERIFY2(sameInk(glyph, words), qPrintable(QStringLiteral("skin %1: a dead Start's glyph %2 is its words' %3")
                                                     .arg(int(skin)).arg(glyph.name(QColor::HexArgb), words.name(QColor::HexArgb))));
      if (skin == support::Skin::FEELSTENCIL) {   // the zoom group dead with nothing open: fit a dead tile, the box too
        QToolButton* out = nullptr;
        for (QToolButton* b : win.findChildren<QToolButton*>()) if (b->defaultAction() == win.acts.zoomOut) out = b;
        QVERIFY(out && !win.tools.zoomFitBtn->isEnabled());
        const QImage fit = win.tools.zoomFitBtn->grab().toImage(), minus = out->grab().toImage();
        QCOMPARE(QColor(fit.pixel(3, fit.height() / 2)), QColor(minus.pixel(3, minus.height() / 2)));
        const QImage box = win.zoom->grab().toImage();
        QVERIFY2(qRed(box.pixel(4, box.height() / 2)) < 235, "feelstencil: a dead zoom box is the dead tile, not a white field");
        const QColor dead = inkOf(support::skinLook().toolIcon(QStringLiteral("redo"), false, 18, 2.0).pixmap(QSize(18, 18), 2.0, QIcon::Disabled).toImage());
        QVERIFY2(sameInk(dead, support::feelStencilTokensNow().disabledText), "feelstencil: a dead tile's glyph is --disabled-text, not grey");
      }
      win.parts.theme.toggleSkin(skin);
      QTest::qWait(300);
    }
  }

  void retrowavesEmptyCardIsANeonTube() {
    MainWindow win(nullptr, false);
    QVERIFY(shown(win));
    wearClosed(win, support::Skin::RETROWAVE);
    const auto rest = support::skinLook().idleFace(false, 32, 1.0, -1);
    const auto hot = support::skinLook().idleFace(true, 32, 1.0, -1);
    QVERIFY2(rest && hot, "the card is the skin's tile, never the dashed theme card");
    const QColor neon = support::retrowaveTokensNow().a;
    QCOMPARE(rest->rim, neon);
    QCOMPARE(rest->ink, neon);
    QCOMPARE(rest->rimPx, 1.5);
    QVERIFY(rest->light && hot->light && rest->wordsGlow);
    QVERIFY2(!rest->glyph.isNull(), "its glyph is lit in the neon");
    win.parts.theme.toggleSkin(support::Skin::RETROWAVE);
    QTest::qWait(300);
  }

  void aDoubleClickPutsTheSizesBack() {
    support::installDblReset();
    MainWindow win(nullptr, false);
    QVERIFY(shown(win));
    QSpinBox* thick = win.tools.lineThickness;
    const int want = thick->property(support::RESET_DEFAULT_PROPERTY).toInt();
    thick->setValue(want + 5);
    QLineEdit* text = thick->findChild<QLineEdit*>();
    QVERIFY(text);
    QTest::mouseDClick(text, Qt::LeftButton, Qt::NoModifier, text->rect().center());
    QTRY_COMPARE(thick->value(), want);

    QSpinBox* own = win.selectedLineBar->thicknessField();
    own->setValue(thick->value() + 3);
    QTest::mouseDClick(own->findChild<QLineEdit*>(), Qt::LeftButton);
    QTRY_COMPARE(own->value(), thick->value());
    QSpinBox* size = win.selectedLineBar->pointSizeField();
    size->setValue(win.tools.pointSize->value() + 2);
    QTest::mouseDClick(size->findChild<QLineEdit*>(), Qt::LeftButton);
    QTRY_COMPARE(size->value(), win.tools.pointSize->value());
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.skinDeadKeys.gui.moc"
