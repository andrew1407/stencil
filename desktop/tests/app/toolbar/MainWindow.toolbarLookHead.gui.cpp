// MainWindow GUI e2e — a Top menu look section's head: renaming shows only the field and its ✓/✗, an empty name
// is refused, a title colour paints the caption and brings its reset chip, which clears it, and outlasts every skin.
// Browser twin: tests/ui/toolbarLook/boardRename.test.js.
#include "../../MainWindow.gui.hpp"
#include "../../MainWindowSkin.gui.hpp"
#include "../../../src/dialogs/toolbarLook/ToolbarLookDialog.hpp"
#include "../../../src/dialogs/toolbarLook/ToolbarLookBoard.hpp"
#include "toolbarLayout.hpp"
#include "retrowave/glow.hpp"
#include "retrowave/tokens.hpp"

#include <QPainter>

#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QToolButton>

namespace sp = stencil::support;
using stencil::gui::ToolbarLookBoard;
using stencil::gui::ToolbarLookDialog;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static QWidget* sectionOf(ToolbarLookBoard* board, const char* id) {
    for (QWidget* x : board->findChildren<QWidget*>("tlSection")) if (x->isVisibleTo(board) && x->property("tlSectionId") == id) return x;
    return nullptr;
  }
  static const sp::ToolbarLayoutSection* data(ToolbarLookBoard* board, const char* id) {
    for (const auto& s : board->layoutData().sections) if (s.id == id) return &s;
    return nullptr;
  }
  static QToolButton* chip(QWidget* in, const char* name) { return in->findChild<QToolButton*>(QLatin1String(name)); }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void anEmptySectionNameIsRefusedAndRenamingShowsOnlyCheckAndCross() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1400, 900);
    w.show();
    ToolbarLookDialog dlg(QString(), &w);
    dlg.show();
    QApplication::processEvents();
    ToolbarLookBoard* board = dlg.board();
    QWidget* meta = sectionOf(board, "meta");
    const QSize rest = meta->size();
    const int headHeight = chip(meta, "tlRename")->parentWidget()->height();
    QTest::mouseClick(chip(meta, "tlRename"), Qt::LeftButton);
    auto* field = board->findChild<QLineEdit*>("tlRenameField");
    QVERIFY(field);
    QApplication::processEvents();
    QCOMPARE(meta->size(), rest);   // the field takes the caption's place: the section neither grows nor shrinks
    QCOMPARE(field->parentWidget()->height(), headHeight);
    QTRY_COMPARE(QApplication::focusWidget(), static_cast<QWidget*>(field));   // the caret is in it, ready to type
    for (const char* gone : {"tlRename", "tlColor", "tlColorReset"}) QVERIFY2(!chip(meta, gone)->isVisibleTo(meta), gone);
    QToolButton* ok = chip(meta, "tlRenameOk");
    QVERIFY(ok && chip(meta, "tlRenameCancel"));
    QVERIFY2(!ok->isEnabled(), "no change yet: ✓ is dim");
    field->setText(QStringLiteral("   "));
    QVERIFY2(!ok->isEnabled(), "an empty name: ✓ is dim");
    QCOMPARE(ok->toolTip(), QStringLiteral("A section needs a name"));
    QVERIFY(field->property("invalid").toBool());
    QTest::keyClick(field, Qt::Key_Return);
    QApplication::processEvents();
    QVERIFY2(board->findChild<QLineEdit*>("tlRenameField") == field, "Enter on an empty name keeps the field open");
    field->setText(QStringLiteral("About"));
    QVERIFY(ok->isEnabled());
    QTest::mouseClick(ok, Qt::LeftButton);
    QTRY_COMPARE(data(board, "meta")->title, QStringLiteral("About"));
    QTRY_VERIFY(!board->findChild<QLineEdit*>("tlRenameField"));
  }

  void theCrossDropsARename() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1400, 900);
    w.show();
    ToolbarLookDialog dlg(QString(), &w);
    dlg.show();
    QApplication::processEvents();
    ToolbarLookBoard* board = dlg.board();
    const QString was = data(board, "meta")->title;
    QTest::mouseClick(chip(sectionOf(board, "meta"), "tlRename"), Qt::LeftButton);
    board->findChild<QLineEdit*>("tlRenameField")->setText(QStringLiteral("Other"));
    QTest::mouseClick(chip(sectionOf(board, "meta"), "tlRenameCancel"), Qt::LeftButton);
    QTRY_VERIFY(!board->findChild<QLineEdit*>("tlRenameField"));
    QCOMPARE(data(board, "meta")->title, was);
  }

  void aTitleColourBringsItsResetWhichClearsIt() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1400, 900);
    w.show();
    ToolbarLookDialog dlg(QString(), &w);
    dlg.show();
    QApplication::processEvents();
    ToolbarLookBoard* board = dlg.board();
    QWidget* image = sectionOf(board, "image");
    QToolButton* reset = chip(image, "tlColorReset");
    const QImage ink = chip(image, "tlColor")->icon().pixmap(14).toImage();
    QVERIFY2(!reset->isVisibleTo(image), "the theme's colour: no reset");
    board->recolor("image", QStringLiteral("#F0A"));
    QCOMPARE(data(board, "image")->color, QStringLiteral("#ff00aa"));
    QVERIFY(image->findChild<QLabel*>("tlSectionTitle")->styleSheet().contains(QStringLiteral("color:#ff00aa")));
    QCOMPARE(chip(image, "tlColor")->icon().pixmap(14).toImage(), ink);   // the palette chip keeps its own ink
    QTRY_VERIFY2(reset->isVisibleTo(image), "a colour of its own: its reset shows");
    auto* resetAll = dlg.findChild<QPushButton*>("toolbarLookReset");
    QVERIFY2(resetAll && resetAll->isEnabled(), "a coloured title is not the default look: Reset All wakes");
    QTest::mouseClick(reset, Qt::LeftButton);
    QVERIFY2(data(board, "image")->color.isEmpty(), "back to the theme's");
    QVERIFY(!image->findChild<QLabel*>("tlSectionTitle")->styleSheet().contains(QStringLiteral("color:#")));
    QTRY_VERIFY2(!reset->isVisibleTo(image), "and the reset leaves");
    QVERIFY2(!resetAll->isEnabled(), "nothing left to reset");
    const QString json = sp::toolbarLayoutJson(board->layoutData());
    QVERIFY2(json.isEmpty(), "a cleared colour is the default layout again");
  }

  // Red against blue over a title's retrowave glow alone, the text left out: which light it is lit in.
  static int redOverBlue(const QLabel* label) {
    QImage img(label->size() + QSize(80, 80), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    sp::paintTextGlow(p, label, QPoint(40, 40), sp::retrowaveTokensNow(true), 1.0);
    p.end();
    long red = 0, blue = 0;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x) { const QColor c = img.pixelColor(x, y); red += c.red(); blue += c.blue(); }
    return red > blue ? 1 : -1;
  }

  // A coloured title keeps its colour in every skin; an uncoloured one wears each skin's own (user report).
  void aTitleColourOutlastsEverySkinWhileThePlainOnesFollowIt() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1600, 1000);
    QVERIFY(shown(w));
    stencil::gui::Settings s = w.settings;
    s.toolbarLayout = sp::toolbarLayoutJson(sp::colorToolbarSection(sp::defaultToolbarLayout(), "page", "#ff3333"));
    w.applySettings(s, /*persist=*/false);
    QApplication::processEvents();
    auto ink = [&w](const char* title) {
      for (QLabel* l : w.findChildren<QLabel*>("sectionLabel"))
        if (l->property("sectionTitle") == title) { l->ensurePolished(); return l->palette().color(QPalette::WindowText).name(); }
      return QString();
    };
    QSet<QString> plain{ink("Zoom")};
    QStringList off;
    for (const sp::SkinName& n : sp::SKIN_NAMES) {
      w.parts.theme.toggleSkin(n.skin);
      QTest::qWait(150);
      if (ink("Page") != "#ff3333") off << QStringLiteral("%1: %2").arg(n.name, ink("Page"));
      plain << ink("Zoom");
      if (n.skin == sp::Skin::RETROWAVE)
        for (QLabel* l : w.findChildren<QLabel*>("sectionLabel")) {
          if (l->property("sectionTitle") == "Page" && redOverBlue(l) < 0) off << QStringLiteral("retrowave: the red title glows in the neon");
          if (l->property("sectionTitle") == "Zoom" && redOverBlue(l) > 0) off << QStringLiteral("retrowave: a plain title lost the neon");
        }
      w.parts.theme.toggleSkin(n.skin);
      QTest::qWait(50);
    }
    QVERIFY2(off.isEmpty(), qPrintable(off.join("; ")));
    QCOMPARE(ink("Page"), QStringLiteral("#ff3333"));
    QVERIFY2(plain.size() > 3, "an uncoloured title takes each skin's own colour");
    QVERIFY(!plain.contains("#ff3333"));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.toolbarLookHead.gui.moc"
