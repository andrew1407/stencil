// MainWindow GUI e2e — Visuals ▸ Top menu look's clicks by real mouse, wherever on a section they land: its icon
// row's gaps and its caption strip (a press there bubbles up to the section), a left-out section's pencil, and a
// press away from an open name field. Browser twin: e2e/tests/browser/toolbarLook/feel.spec.js.
#include "../../MainWindow.gui.hpp"
#include "../../../src/dialogs/toolbarLook/ToolbarLookDialog.hpp"
#include "../../../src/dialogs/toolbarLook/ToolbarLookBoard.hpp"
#include "toolbarLayout.hpp"

#include <QLineEdit>
#include <QWindow>

namespace sp = stencil::support;
using stencil::gui::ToolbarLookBoard;
using stencil::gui::ToolbarLookDialog;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  QWidget* sectionOf(ToolbarLookBoard* board, const char* id) {
    for (QWidget* x : board->findChildren<QWidget*>("tlSection")) if (x->isVisibleTo(board) && x->property("tlSectionId") == id) return x;
    return nullptr;
  }
  // Through the window, as the platform delivers it: the widget under the point takes it, a mouse-transparent one passing it on.
  static void click(QWidget* on, QPoint at) {
    QWindow* win = on->window()->windowHandle();
    QTest::mouseClick(win, Qt::LeftButton, {}, on->mapTo(on->window(), at));
  }
  static void click(QWidget* on) { click(on, on->rect().center()); }
  static const sp::ToolbarLayoutSection* data(ToolbarLookBoard* board, const char* id) {
    for (const auto& s : board->layoutData().sections) if (s.id == id) return &s;
    return nullptr;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aClickOnAnyPartOfASectionShowsOrHidesIt() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1400, 900);
    w.show();
    ToolbarLookDialog dlg(QString(), &w);
    dlg.show();
    QApplication::processEvents();
    ToolbarLookBoard* board = dlg.board();
    QWidget* image = sectionOf(board, "image");
    QVERIFY(image);
    // The gap between its first two icons: the press lands on the icon row, not on the section itself.
    QWidget* row = image->findChild<QWidget*>("tlItems");
    QList<QWidget*> icons;
    for (QWidget* b : row->findChildren<QWidget*>("tlItem", Qt::FindDirectChildrenOnly)) icons << b;
    QVERIFY(icons.size() >= 2);
    const QPoint gap((icons[0]->geometry().right() + icons[1]->geometry().left()) / 2, icons[0]->geometry().center().y());
    QCOMPARE(row->childAt(gap), static_cast<QWidget*>(nullptr));
    click(row, gap);
    QTRY_VERIFY2(data(board, "image")->hidden, "a click in the gap between two icons hides the section");
    // The caption strip's free end, right of the pencil.
    QWidget* header = image->findChild<QLabel*>("tlSectionTitle")->parentWidget();
    click(header, QPoint(header->width() - 3, header->height() / 2));
    QTRY_VERIFY2(!data(board, "image")->hidden, "and one on its caption strip shows it again");
  }

  void aLeftOutSectionIsNotRenamedAndAPressAwayEndsARename() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1400, 900);
    w.show();
    ToolbarLookDialog dlg(QString(), &w);
    dlg.show();
    QApplication::processEvents();
    ToolbarLookBoard* board = dlg.board();
    board->toggleSection("meta");
    QWidget* pencil = sectionOf(board, "meta")->findChild<QWidget*>("tlRename");
    click(pencil);
    QApplication::processEvents();
    QVERIFY2(!board->findChild<QLineEdit*>("tlRenameField"), "a left-out section is not renamed");
    QTRY_VERIFY2(!data(board, "meta")->hidden, "its pencil's click is the section's: it shows it");
    // Renaming, a press on another section only ends the rename, the new name kept; the section stays as it was.
    click(sectionOf(board, "meta")->findChild<QWidget*>("tlRename"));
    auto* field = board->findChild<QLineEdit*>("tlRenameField");
    QVERIFY(field);
    field->setText(QStringLiteral("About"));
    QWidget* image = sectionOf(board, "image");
    click(image, QPoint(image->width() - 4, image->height() - 4));
    QTRY_COMPARE(data(board, "meta")->title, QStringLiteral("About"));
    QVERIFY2(!data(board, "image")->hidden, "the press only ended the rename");
    QTRY_VERIFY(!board->findChild<QLineEdit*>("tlRenameField"));
  }

  // The icon that opens this window is never left out: dropped into a left-out section, it brings the section back,
  // as the stored layout would on Save.
  void theLockedIconDroppedIntoALeftOutSectionShowsIt() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1400, 900);
    w.show();
    ToolbarLookDialog dlg(QString(), &w);
    dlg.show();
    QApplication::processEvents();
    ToolbarLookBoard* board = dlg.board();
    board->toggleSection("image");
    QVERIFY(data(board, "image")->hidden);
    QWidget* visuals = nullptr;
    for (QWidget* b : board->findChildren<QWidget*>("tlItem")) if (b->isVisible() && b->property("tlItemId") == "visuals") visuals = b;
    QVERIFY(visuals);
    const QPoint grip = visuals->rect().center();
    QTest::mousePress(visuals, Qt::LeftButton, {}, grip);
    QTest::mouseMove(visuals, grip + QPoint(12, 12));
    const auto target = [&] { QWidget* image = sectionOf(board, "image"); return image->mapTo(board, image->rect().center()); };
    for (int i = 0; i < 3; ++i) QTest::mouseMove(board, target());   // the gap reflows the board: aimed again
    QTest::mouseRelease(board, Qt::LeftButton, {}, target());
    QApplication::processEvents();
    const sp::ToolbarLayoutSection* image = data(board, "image");
    QVERIFY2(std::any_of(image->items.begin(), image->items.end(), [](const auto& it) { return it.id == QLatin1String("visuals"); }),
             "the drop landed in the section");
    QVERIFY2(!image->hidden, "and the section shows again");
    QVERIFY(board->layoutData() == sp::normalizeToolbarLayout(board->layoutData()));
  }

  // A drag whose release can never come (the window left, the board hidden) goes back: no picture or closed hand stays.
  void aDragTheWindowLeavesGoesBack() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1400, 900);
    w.show();
    ToolbarLookDialog dlg(QString(), &w);
    dlg.show();
    QApplication::processEvents();
    ToolbarLookBoard* board = dlg.board();
    const sp::ToolbarLayout before = board->layoutData();
    for (const QEvent::Type gone : {QEvent::WindowDeactivate, QEvent::Hide}) {
      QWidget* item = nullptr;
      for (QWidget* b : board->findChildren<QWidget*>("tlItem")) if (!item && b->isVisible()) item = b;
      QVERIFY(item);
      const QPoint grip = item->rect().center();
      QTest::mousePress(item, Qt::LeftButton, {}, grip);
      QTest::mouseMove(item, grip + QPoint(12, 12));
      QTest::mouseMove(board, board->rect().center());
      QVERIFY2(QApplication::overrideCursor(), "the drag runs under the closed hand");
      QEvent left(gone);
      QApplication::sendEvent(board, &left);
      QVERIFY2(!QApplication::overrideCursor(), "the hand is let go");
      QVERIFY2(QWidget::mouseGrabber() != board, "and the mouse with it");
      QApplication::processEvents();
      QVERIFY(board->layoutData() == before);
      QTest::mouseRelease(board, Qt::LeftButton, {}, board->rect().center());
    }
  }

  void aDoubleClickOnASectionShowsItAndEverythingInIt() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1400, 900);
    w.show();
    ToolbarLookDialog dlg(QString(), &w);
    dlg.show();
    QApplication::processEvents();
    ToolbarLookBoard* board = dlg.board();
    for (const char* id : {"lineColor", "lineThickness", "lineStyle"}) board->toggleItem(id);   // a swatch, a number, a select
    board->toggleSection("line");
    QWidget* line = sectionOf(board, "line");
    const QPoint corner(line->width() - 4, line->height() - 4);
    QTest::mouseDClick(line->window()->windowHandle(), Qt::LeftButton, {}, line->mapTo(line->window(), corner));
    QTRY_VERIFY2(!data(board, "line")->hidden, "a double click shows the section");
    for (const auto& it : data(board, "line")->items) QVERIFY2(!it.hidden, qPrintable(it.id + " is shown too"));
    // On an icon too: the double is the section's, so the icon does not toggle back.
    board->toggleItem("lineColor");
    QWidget* number = nullptr;
    for (QWidget* b : line->findChildren<QWidget*>("tlItem")) if (b->property("tlItemId") == "lineThickness") number = b;
    QTest::mouseDClick(number->window()->windowHandle(), Qt::LeftButton, {}, number->mapTo(number->window(), number->rect().center()));
    QApplication::processEvents();
    for (const auto& it : data(board, "line")->items) QVERIFY2(!it.hidden, qPrintable(it.id + " is shown after a double click on an icon"));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.toolbarLookClicks.gui.moc"
