// MainWindow GUI e2e — one slot under the canvas (browser mainContent.js .canvas-foot, unitDisplay.js POINTER_OUTSIDE):
// the drop hint while nothing is open, the cursor read-out once a picture is, saying so when the pointer is off it, and
// the slot one height on and off the picture in every skin, and the whole slot gone in fullscreen.
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"

#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static constexpr const char* OUTSIDE = "Pointer outside the image — move over it to read its coordinates";

  static QString hoverAt(MainWindow& win, const QPoint& p) {
    QMouseEvent move(QEvent::MouseMove, QPointF(p), win.canvas->mapToGlobal(p), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(win.canvas, &move);
    QTest::qWait(20);
    return win.status->text();
  }
  static void leave(MainWindow& win) {
    QEvent left(QEvent::Leave);
    QApplication::sendEvent(win.canvas, &left);
    QTest::qWait(20);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() {
    if (stencil::support::isVice()) stencil::support::applyViceLook(false);
    if (stencil::support::isRetrowave()) stencil::support::applyRetrowaveLook(false);
    if (stencil::support::isAqua()) stencil::support::applyAquaLook(false);
    if (stencil::support::isWebcore()) stencil::support::applyWebcoreLook(false);
    if (stencil::support::isCreed()) stencil::support::applyCreedLook(false);
    if (stencil::support::isDestiny()) stencil::support::applyDestinyLook(false);
    if (stencil::support::isPlayStencil()) stencil::support::applyPlayStencilLook(false);
    if (stencil::support::isFeelStencil()) stencil::support::applyFeelStencilLook(false);
    stencil::support::setSkin(stencil::support::Skin::DEFAULT);
  }

  void theSlotHoldsTheHintOrTheReadout() {
    for (const char* word : {"", "retrowave", "bewisenovice"}) {
      MainWindow win(nullptr, /*restoreLast=*/false);
      win.resize(1300, 860);
      win.show();
      QVERIFY(QTest::qWaitForWindowExposed(&win));
      dress(win, word);
      if (win.canvas->hasImage()) win.canvas->clearImage();
      win.refreshActions();
      const QString skin = QString::fromLatin1(*word ? word : "plain");
      QTRY_VERIFY2(!win.status->isVisible(), qPrintable(skin + ": the read-out stands on an empty editor"));
      QTRY_VERIFY2(win.tools.dropHint->isVisible(), qPrintable(skin + ": an empty editor shows no hint"));

      win.openPathFromOS(guiTestImage());
      QTRY_VERIFY(win.canvas->hasImage());
      QTRY_VERIFY2(win.status->isVisible(), qPrintable(skin + ": a picture open hides the read-out"));
      QTRY_VERIFY2(!win.tools.dropHint->isVisible(), qPrintable(skin + ": the hint stays beside a picture"));
      QTRY_COMPARE(win.status->text(), QString::fromUtf8(OUTSIDE));
      QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
      const int tall = win.status->height();
      const int canvasTall = win.scroll->height();
      QVERIFY(hoverAt(win, QPoint(win.canvas->width() / 2, win.canvas->height() / 2)).contains(QLatin1String("Pixel (")));
      QCOMPARE(win.status->height(), tall);
      leave(win);
      QCOMPARE(win.status->text(), QString::fromUtf8(OUTSIDE));
      QCOMPARE(win.status->height(), tall);
      QCOMPARE(win.scroll->height(), canvasTall);
      win.projectHost.flows.resetToBlankEditor();
      QTRY_VERIFY(!win.canvas->hasImage());
      QTRY_VERIFY2(!win.status->isVisible() && win.status->text().isEmpty(), qPrintable(skin + ": the read-out outlives its picture"));
    }
  }

  // In every skin and face the read-out wears the hint's own box (frame.css .coord-status): its fill and its corner,
  // and in the plain skin its dashed rim.
  void theReadoutWearsTheHintsBox() {
    for (const char* word : {"", "retrowave", "bewisenovice", "somefruitcompany", "webcore"})
      for (const char* face : {"dark", "light"}) {
        MainWindow win(nullptr, /*restoreLast=*/false);
        win.settings.themeMode = QString::fromLatin1(face);
        win.applySettings(win.settings, /*persist=*/false);
        win.resize(1300, 860);
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));
        dress(win, word);
        if (win.canvas->hasImage()) win.canvas->clearImage();
        win.updateImageSizeInfo();
        QTRY_VERIFY(win.tools.dropHint->isVisible());
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        const QImage hint = win.tools.dropHint->grab().toImage();
        if (qEnvironmentVariableIsSet("STENCIL_COMPARE_DIR"))
          hint.save(qEnvironmentVariable("STENCIL_COMPARE_DIR") + QStringLiteral("/hint-%1-%2.png").arg(QLatin1String(*word ? word : "plain"), QLatin1String(face)));
        win.openPathFromOS(guiTestImage());
        QTRY_VERIFY(win.canvas->hasImage());
        QTRY_VERIFY(win.status->isVisible());
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        const QImage readout = win.status->grab().toImage();
        const QString where = QStringLiteral("%1 %2").arg(QLatin1String(*word ? word : "plain"), QLatin1String(face));
        const auto at = [](const QImage& img, int x, int y) {
          return img.pixelColor(qRound(x * img.devicePixelRatio()), qRound(y * img.devicePixelRatio()));
        };
        const QColor fill = at(readout, win.status->width() - 8, win.status->height() / 2);
        // Retrowave lights the box from inside (a 12 px blur), and the read-out stands lower than the hint
        // (30 px to 38), so its midline sits nearer the light: one level apart. Every other skin: the same pixel.
        const QColor hintFill = at(hint, win.tools.dropHint->width() - 8, win.tools.dropHint->height() / 2);
        const int slack = qstrcmp(word, "retrowave") == 0 ? 1 : 0;
        QVERIFY2(qAbs(fill.red() - hintFill.red()) <= slack && qAbs(fill.green() - hintFill.green()) <= slack &&
                     qAbs(fill.blue() - hintFill.blue()) <= slack,
                 qPrintable(where + QStringLiteral(": the read-out's fill is not the hint's")));
        QVERIFY2(at(readout, 3, 3) == at(hint, 3, 3), qPrintable(where + QStringLiteral(": the read-out's corner is not the hint's")));
        cleanup();
        if (*word) continue;
        int lit = 0, all = 0;
        for (int x = qRound(8 * readout.devicePixelRatio()); x < readout.width() - qRound(8 * readout.devicePixelRatio()); ++x, ++all)
          lit += readout.pixelColor(x, 0) != fill;
        QVERIFY2(lit > all / 5 && lit < all * 9 / 10, qPrintable(where + QStringLiteral(": the rim is not dashed (%1 of %2 lit)").arg(lit).arg(all)));
      }
  }

  // Retrowave's tall neon caps and its bulb share the words' middle (backdrop.css .drop-hint), the bulb in yellow.
  void underRetrowaveTheHintsWordsSitOnTheLampsLine() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.settings.themeMode = QStringLiteral("dark");
    win.applySettings(win.settings, /*persist=*/false);
    win.resize(1300, 860);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dress(win, "retrowave");
    if (win.canvas->hasImage()) win.canvas->clearImage();
    win.updateImageSizeInfo();
    QTest::qWait(150);
    const QImage shot = win.tools.dropHint->grab().toImage();
    const qreal dpr = shot.devicePixelRatio();
    // The middle of the lit rows between `x0` and `x1` (logical px): the ink's centre line.
    const auto middle = [&](int x0, int x1) {
      int top = -1, bottom = -1;
      for (int y = qRound(4 * dpr); y < shot.height() - qRound(4 * dpr); ++y)
        for (int x = qRound(x0 * dpr); x < qRound(x1 * dpr); ++x)
          if (const QColor c = shot.pixelColor(x, y); std::max({c.red(), c.green(), c.blue()}) > 150) {
            if (top < 0) top = y;
            bottom = y;
            break;
          }
      return (top + bottom) / 2.0 / dpr;
    };
    const QRect words = win.tools.dropHintText->geometry();
    const QRect lamp(words.left(), words.top(), 14, words.height());   // inline, the words' first picture
    const double lampAt = middle(lamp.left(), lamp.right()), wordsAt = middle(words.left() + 22, words.left() + 200);
    QVERIFY2(std::abs(lampAt - wordsAt) <= 1.0, qPrintable(QStringLiteral("the words' middle %1, the lamp's %2").arg(wordsAt).arg(lampAt)));
    bool yellow = false;
    for (int y = qRound(lamp.top() * dpr); y < qRound(lamp.bottom() * dpr) && !yellow; ++y)
      for (int x = qRound(lamp.left() * dpr); x < qRound(lamp.right() * dpr); ++x)
        if (const QColor c = shot.pixelColor(x, y); c.red() > 200 && c.green() > 170 && c.blue() < 120) yellow = true;
    QVERIFY2(yellow, "the bulb does not burn yellow");
  }

  // An open swaps the hint for the read-out in one beat: a fold still closing grew the canvas after the arrival had
  // measured it, and the poured picture jumped as it landed (the fit an arrival reads is the one that stays).
  void aBlankLandsWhereItStays() {
    const auto motion = withMotion();
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1100, 760);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QTest::qWait(100);
    win.parts.sourceOpener.createBlankImage(Qt::white, 800, 600);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    const QRect measured(win.canvas->mapToGlobal(QPoint(0, 0)), win.canvas->size());
    QTest::qWait(700);
    QCOMPARE(QRect(win.canvas->mapToGlobal(QPoint(0, 0)), win.canvas->size()), measured);
  }

  // Browser fullscreen.css .canvas-foot: no read-out over the canvas, even where a skin's ground shows through it.
  void fullscreenHidesTheReadoutInEverySkin() {
    for (const char* word : {"", "retrowave", "bewisenovice", "somefruitcompany", "webcore", "stencilcreed", "lookofdestiny",
                             "playstencil", "feelstencil"}) {
      MainWindow win(nullptr, /*restoreLast=*/false);
      win.resize(1100, 760);
      win.show();
      QVERIFY(QTest::qWaitForWindowExposed(&win));
      dress(win, word);
      win.openPathFromOS(guiTestImage());
      QTRY_VERIFY(win.canvas->hasImage());
      QAction* fs = actionByText(&win, "Full Screen");
      QVERIFY(fs);
      fs->trigger();
      QTRY_VERIFY(!win.tools.canvasFoot->isVisible());
      const QString skin = QString::fromLatin1(*word ? word : "plain");
      hoverAt(win, QPoint(win.canvas->width() / 2, win.canvas->height() / 2));
      QVERIFY2(!win.status->isVisible() && !win.tools.canvasFoot->isVisible(), qPrintable(skin + ": the read-out shows in fullscreen"));
      fs->trigger();
      QTRY_VERIFY2(win.status->isVisible(), qPrintable(skin + ": the read-out stays gone after fullscreen"));
      cleanup();
    }
  }

  // Browser .drop-hint: the bulb inline before the first word, on line one, and the paste combo one unbreakable run.
  void theLampLeadsLineOneAndTheComboStaysWhole() {
    for (const char* word : {"", "retrowave", "somefruitcompany", "webcore", "bewisenovice"}) {
      MainWindow win(nullptr, /*restoreLast=*/false);
      win.resize(1100, 760);
      win.show();
      QVERIFY(QTest::qWaitForWindowExposed(&win));
      dress(win, word);
      QTextDocument doc;
      doc.setDefaultFont(win.tools.dropHintText->font());
      doc.setHtml(win.tools.dropHintText->text());
      for (int width = 160; width <= 900; width += 7) {
        doc.setTextWidth(width);
        QList<int> lines;   // the line each picture stands on
        int first = -1;
        for (QTextBlock b = doc.begin(); b.isValid(); b = b.next())
          for (auto it = b.begin(); !it.atEnd(); ++it)
            if (const QTextFragment f = it.fragment(); f.charFormat().isImageFormat()) {
              if (first < 0) first = f.position();
              lines << b.layout()->lineForTextPosition(f.position() - b.position()).lineNumber();
            }
        QCOMPARE(lines.size(), 2);   // the bulb, then the combo as one picture
        QCOMPARE(first, 0);
        QCOMPARE(lines.first(), 0);
      }
    }
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.canvasFoot.gui.moc"
