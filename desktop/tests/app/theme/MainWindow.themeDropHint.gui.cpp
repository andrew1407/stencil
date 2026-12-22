// MainWindow GUI e2e — The drop hint's keycaps per theme and platform, and the accent's rendered colour.
// Shared ground (helpers, the loaded window, the motion pins) is in MainWindow.gui.hpp.
#include "../../MainWindow.gui.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"

#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // The drop hint's keycaps are PAINTED pictures holding literal colours, so the line is rebuilt on a
  // theme change; and Qt binds a configured "Ctrl" to Command on a Mac, so the cap must say Command.
  void dropHintKeycapsFollowTheThemeAndThePlatform() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1100, 720);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QVERIFY(win.tools.dropHintText);

    const QString dark = win.tools.dropHintText->text();
    QVERIFY2(dark.contains(QLatin1String(stencil::gui::KEYCAP_CLASS)),
             "the paste combo must be drawn as keycaps, not spelled out");
#ifdef Q_OS_MACOS
    QVERIFY2(dark.contains(QStringLiteral("alt=\"⌘V\"")),
             "a Mac's paste cap is Command, never the Control caret");
#endif

    Settings flipped = win.settings;
    flipped.themeMode = win.painted.dark ? "light" : "dark";
    win.applySettings(flipped, /*persist=*/false);
    QVERIFY2(win.tools.dropHintText->text() != dark,
             "the caps carry their colours in the picture — a theme change must repaint them");

    // …and the SENTENCE sits centred beside them: each cap is middle-aligned on the line it shares.
    QLabel* hint = win.tools.dropHintText;
    win.resize(1500, 720);   // one line, so the caps share the prose's
    QTest::qWait(40);
    QImage ink(hint->size() * 2, QImage::Format_ARGB32_Premultiplied);
    ink.setDevicePixelRatio(2);
    ink.fill(Qt::transparent);
    hint->render(&ink, QPoint(), QRegion(), QWidget::DrawChildren);
    int right = -1;
    for (int x = ink.width() - 1; x >= 0 && right < 0; --x)
      for (int y = 0; y < ink.height(); ++y)
        if (qAlpha(ink.pixel(x, y)) > 40) { right = x; break; }
    QVERIFY2(right > 200, "the hint painted nothing to measure");
    const auto rows = [&](int from, int to) {   // the inked rows' middle across columns from..to
      int top = -1, bot = -1;
      for (int y = 0; y < ink.height(); ++y)
        for (int x = from; x < to; ++x)
          if (qAlpha(ink.pixel(x, y)) > 40) { if (top < 0) top = y; bot = y; break; }
      return (top + bot) / 2.0;
    };
    // Qt middle-aligns an inline image on the line box, a hair under the prose's own middle: 2px at most.
    const double off = rows(0, 200) - rows(right - 40, right + 1);
    QVERIFY2(qAbs(off) <= 4.0, qPrintable(QString("the prose sits %1 device px off the caps' middle").arg(off)));
  }

  // browser .drop-hint is one flow: the caps follow "…with" straight after its last word, on its line, and wrap with
  // the sentence rather than standing apart in a column of their own. Default and vice, wide and wrapped.
  void theKeysFollowTheLastWords() {
    for (const bool vice : {false, true}) {
      for (const int width : {1500, 480}) {
        MainWindow win(nullptr, /*restoreLast=*/false);
        win.resize(width, 720);
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));
        if (vice) {
          win.settings.motionMode = "water";
          win.applySettings(win.settings, /*persist=*/true);
          QTest::qWait(30);
          QTest::keyClicks(QApplication::focusWidget() ? QApplication::focusWidget() : &win, QStringLiteral("bewisenovice"));
          QTest::qWait(300);
          QTRY_VERIFY(stencil::support::isVice());
        }
        QLabel* hint = win.tools.dropHintText;
        QTextDocument doc;
        doc.setDefaultFont(hint->font());
        doc.setHtml(hint->text());
        doc.setTextWidth(hint->contentsRect().width());
        doc.size();   // lays the blocks out: their lines exist only after it
        const QTextCursor with = doc.find(QStringLiteral("with"), 0, QTextDocument::FindCaseSensitively);
        QVERIFY(!with.isNull());
        int cap = -1;
        for (QTextBlock b = doc.begin(); b.isValid(); b = b.next())   // the last picture: the bulb leads the words
          for (auto it = b.begin(); !it.atEnd(); ++it)
            if (it.fragment().charFormat().isImageFormat()) cap = it.fragment().position();
        QVERIFY2(cap >= 0, "no keycap in the hint");
        const QTextBlock words = with.block(), caps = doc.findBlock(cap);
        QVERIFY2(words == caps, qPrintable(QStringLiteral("the caps stand in a block of their own (vice %1, %2px)").arg(vice).arg(width)));
        const QTextLine line = words.layout()->lineForTextPosition(with.position() - words.position());
        if (width < 1000) QVERIFY2(words.layout()->lineCount() > 1, "the narrow window did not wrap the hint");
        QVERIFY2(line.isValid() && line.lineNumber() == words.layout()->lineForTextPosition(cap - words.position()).lineNumber(),
                 "the caps wrapped away from the last words");
        const qreal gap = line.cursorToX(cap - words.position()) - line.cursorToX(with.position() - words.position());
        QVERIFY2(gap >= 0 && gap <= 12, qPrintable(QStringLiteral("the caps start %1px after \"with\"").arg(gap)));
        if (vice) stencil::support::applyViceLook(false);
        stencil::support::setSkin(stencil::support::Skin::DEFAULT);
      }
    }
  }

  // macOS reads our raw pixels as already in the display's space, so theme.cpp encodes into it; this
  // pins the result to what Chrome puts on screen for --accent (#7c3aed → #743ee4, measured).
  void accentMatchesTheBrowsersRenderedColour() {
    // The palette IS the browser's, byte for byte, on every platform: encoding into Display P3 on macOS
    // was a second conversion. The values below are those in theme.css and common/config/constants.json.
    QCOMPARE(stencil::gui::accentPrimary("violet").name(), QStringLiteral("#7c3aed"));
    QCOMPARE(stencil::gui::themePalette(true).bgPage.name(), QStringLiteral("#1a1a1a"));
    QCOMPARE(stencil::gui::themePalette(false).bgPage.name(), QStringLiteral("#f0f0f0"));
    QCOMPARE(stencil::gui::themePalette(false).danger.name(), QStringLiteral("#d6293e"));
    QCOMPARE(stencil::gui::themePalette(true).danger.name(), QStringLiteral("#f0697a"));
  }

};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.themeDropHint.gui.moc"
