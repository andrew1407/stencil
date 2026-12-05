// MainWindow GUI e2e — Visuals ▸ Top menu look's drags, by real mouse: the closed hand for the whole of one,
// the dashed gap, ＋ for a new section, an item into the gap between two, a section held by its free corner,
// and Escape putting it back. Browser twin: e2e/tests/browser/toolbarLook/drag.spec.js.
#include "../../MainWindow.gui.hpp"
#include "../../../src/dialogs/toolbarLook/ToolbarLookDialog.hpp"
#include "../../../src/dialogs/toolbarLook/ToolbarLookBoard.hpp"
#include "motionPrefs.hpp"
#include "toolbarLayout.hpp"

#include <QPropertyAnimation>
#include <QScopeGuard>

#include <functional>

namespace sp = stencil::support;
using stencil::gui::ToolbarLookBoard;
using stencil::gui::ToolbarLookDialog;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }


  // Over ＋ the tile lights where it stands: the gap goes blank but keeps its room, as the row it left closing
  // reflowed the board and carried the tile out from under the pointer (user report).
  void thePlusTileLightsWhereItStands() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1400, 900);
    w.show();
    ToolbarLookDialog dlg(QString(), &w);
    dlg.show();
    QApplication::processEvents();
    ToolbarLookBoard* board = dlg.board();
    QFrame* plus = nullptr;
    for (QFrame* f : board->findChildren<QFrame*>("tlNew")) if (f->isVisible()) plus = f;
    QWidget* visuals = nullptr;
    for (QWidget* b : board->findChildren<QWidget*>("tlItem")) if (b->isVisible() && b->property("tlItemId") == "visuals") visuals = b;
    QVERIFY(plus && visuals);
    const QPoint grip = visuals->rect().center();
    QTest::mousePress(visuals, Qt::LeftButton, {}, grip);
    QTest::mouseMove(visuals, grip + QPoint(12, 12));
    const QRect before = plus->geometry();
    for (int i = 0; i < 2; ++i) QTest::mouseMove(board, plus->mapTo(board, plus->rect().center()));
    QVERIFY2(plus->property("hot").toBool(), "the tile lights under the item");
    QCOMPARE(plus->geometry(), before);
    QFrame* gap = board->findChild<QFrame*>("tlPlaceholder");
    QVERIFY2(gap && gap->isVisible() && gap->property("away").toBool(), "the gap blank, its room kept");
    QTest::mouseRelease(board, Qt::LeftButton, {}, plus->mapTo(board, plus->rect().center()));
    QApplication::processEvents();
    QCOMPARE(board->layoutData().sections.last().items.first().id, QStringLiteral("visuals"));
  }

  void aDropOnTheBoardMovesWhatItCarries() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1400, 900);
    w.show();
    ToolbarLookDialog dlg(QString(), &w);
    dlg.show();
    QApplication::processEvents();
    ToolbarLookBoard* board = dlg.board();
    QFrame* plus = nullptr;
    for (QFrame* f : board->findChildren<QFrame*>("tlNew")) if (f->isVisible()) plus = f;
    QVERIFY(plus);
    QWidget* chat = nullptr;
    for (QWidget* b : board->findChildren<QWidget*>("tlItem")) if (b->isVisible() && b->property("tlItemId") == "chat") chat = b;
    QVERIFY(chat);
    // A real press, a move past the start distance, the way over to ＋, and the release.
    const QPoint grip = chat->rect().center();
    QTest::mousePress(chat, Qt::LeftButton, {}, grip);
    QTest::mouseMove(chat, grip + QPoint(12, 12));
    QVERIFY2(QApplication::overrideCursor() && QApplication::overrideCursor()->shape() == Qt::ClosedHandCursor,
             "the closed hand for the whole of the drag");
    QFrame* gap = board->findChild<QFrame*>("tlPlaceholder");
    QVERIFY2(gap && gap->isVisible(), "a dashed gap holds the carried one's place");
    const QPoint target = plus->mapTo(board, plus->rect().center());
    QTest::mouseMove(board, target);
    QTest::mouseMove(board, plus->mapTo(board, plus->rect().center()));   // it grew under the item: aimed again
    QVERIFY2(plus->property("hot").toBool(), "the tile lights while an item is over it");
    QTest::mouseRelease(board, Qt::LeftButton, {}, plus->mapTo(board, plus->rect().center()));
    QVERIFY2(!QApplication::overrideCursor(), "and the cursor is given back at the drop");
    QApplication::processEvents();
    const sp::ToolbarLayout l = board->layoutData();
    QCOMPARE(l.sections.last().title, QStringLiteral("New Section"));
    QCOMPARE(l.sections.last().items.first().id, QStringLiteral("chat"));
    QVERIFY2(!dlg.result().isEmpty(), "a changed layout is what Save stores");
  }

  void realDragsLandWhereTheyAreDroppedAndEscapePutsThemBack() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1400, 900);
    w.show();
    ToolbarLookDialog dlg(QString(), &w);
    dlg.show();
    QApplication::processEvents();
    ToolbarLookBoard* board = dlg.board();
    const auto find = [&](const char* name, const char* key, const char* id) {
      for (QWidget* x : board->findChildren<QWidget*>(name)) if (x->isVisible() && x->property(key) == id) return x;
      return static_cast<QWidget*>(nullptr);
    };
    const auto order = [&](const char* sec) {
      QStringList ids;
      for (const auto& s : board->layoutData().sections) if (s.id == sec) for (const auto& it : s.items) ids << it.id;
      return ids;
    };
    const auto carry = [&](QWidget* from, QPoint grip, const std::function<QPoint()>& to) {
      QTest::mousePress(from, Qt::LeftButton, {}, grip);
      QTest::mouseMove(from, grip + QPoint(12, 12));
      for (int i = 0; i < 3; ++i) QTest::mouseMove(board, to());   // the gap reflows the board: aimed again
    };
    // An item into the gap between two neighbours.
    QWidget* points = find("tlItem", "tlItemId", "showPoints");
    carry(points, points->rect().center(), [&] {
      QWidget* a = find("tlItem", "tlItemId", "copyImage");
      QWidget* b = find("tlItem", "tlItemId", "shareImage");
      return QPoint((a->mapTo(board, QPoint(a->width(), 0)).x() + b->mapTo(board, QPoint()).x()) / 2, a->mapTo(board, a->rect().center()).y());
    });
    QTest::mouseRelease(board, Qt::LeftButton, {}, board->mapFromGlobal(QCursor::pos()));
    QTRY_COMPARE(order("image").mid(0, 3), (QStringList{"saveImage", "copyImage", "showPoints"}));
    QApplication::processEvents();
    // A section, held by its free corner, before Image.
    QWidget* settingsSec = find("tlSection", "tlSectionId", "settings");
    carry(settingsSec, QPoint(settingsSec->width() - 4, settingsSec->height() - 4),
          [&] { QWidget* image = find("tlSection", "tlSectionId", "image"); return image->mapTo(board, QPoint(4, image->height() / 2)); });
    QTest::mouseRelease(board, Qt::LeftButton, {}, board->mapFromGlobal(QCursor::pos()));
    QTRY_COMPARE(board->layoutData().sections.first().id, QStringLiteral("settings"));
    QApplication::processEvents();
    // Escape mid-drag puts it all back.
    const sp::ToolbarLayout before = board->layoutData();
    QWidget* undo = find("tlItem", "tlItemId", "undo");
    carry(undo, undo->rect().center(), [&] { QWidget* data = find("tlSection", "tlSectionId", "data"); return data->mapTo(board, data->rect().center()); });
    QTest::keyClick(board, Qt::Key_Escape);
    QVERIFY(!QApplication::overrideCursor());
    QVERIFY(board->layoutData() == before);
    QVERIFY2(undo->isVisible(), "the carried item is back in its row");
  }

  void theOthersGlideAsideForTheGap() {
    const QByteArray noAnim = qgetenv("STENCIL_NO_ANIM");
    qunsetenv("STENCIL_NO_ANIM");
    const auto restore = qScopeGuard([&] { if (!noAnim.isNull()) qputenv("STENCIL_NO_ANIM", noAnim); });
    if (sp::motionReduced()) QSKIP("motion is off in this state");
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1400, 900);
    w.show();
    ToolbarLookDialog dlg(QString(), &w);
    dlg.show();
    QApplication::processEvents();
    ToolbarLookBoard* board = dlg.board();
    const auto find = [&](const char* id) {
      for (QWidget* x : board->findChildren<QWidget*>("tlItem")) if (x->isVisible() && x->property("tlItemId") == id) return x;
      return static_cast<QWidget*>(nullptr);
    };
    QWidget* save = find("saveImage");
    QWidget* copy = find("copyImage");
    QVERIFY(save && copy);
    const QPoint copyWas = copy->pos();
    QWidget* home = save->parentWidget()->parentWidget();
    auto* title = home->findChild<QWidget*>("tlSectionTitle");
    QEnterEvent enter(QPointF(4, 4), QPointF(), QPointF());
    QApplication::sendEvent(home, &enter);
    QVERIFY(title->property("lit").toBool());
    QTest::mousePress(save, Qt::LeftButton, {}, save->rect().center());
    QTest::mouseMove(save, save->rect().center() + QPoint(12, 12));
    QTest::mouseMove(board, copy->mapTo(board, QPoint(copy->width() - 2, copy->height() / 2)));   // past copy: the gap after it
    const auto* glide = copy->findChild<QPropertyAnimation*>("tlSlide");
    QVERIFY2(glide && glide->state() == QAbstractAnimation::Running, "the neighbour glides aside for the gap, not jumps");
    QVERIFY2(copy->pos().x() > copyWas.x() - 4, "it starts from where it stood");
    QVERIFY2(home->property("dragging").toBool() && !title->property("lit").toBool(),
             "the section it left wears no hover while the drag runs: only the gap's lights");
    QWidget* image = board->findChild<QFrame*>("tlPlaceholder")->parentWidget()->parentWidget();
    QVERIFY2(image->property("target").toBool(), "the section the gap stands in wears the accent ring");
    QTRY_VERIFY2(!copy->findChild<QPropertyAnimation*>("tlSlide"), "and lands");
    QVERIFY2(copy->pos().x() < copyWas.x(), "in the place the carried one left");
    QTest::keyClick(board, Qt::Key_Escape);
    QVERIFY(!image->property("target").toBool());
    QVERIFY2(!home->property("dragging").toBool(), "and hover comes back once it ends");
  }

  void aToggleUnderAStillPointerKeepsItHoveredAndAQuickSecondClickCounts() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1400, 900);
    w.show();
    ToolbarLookDialog dlg(QString(), &w);
    dlg.show();
    QApplication::processEvents();
    ToolbarLookBoard* board = dlg.board();
    const auto meta = [&] {
      for (QWidget* x : board->findChildren<QWidget*>("tlSection")) if (x->isVisibleTo(board) && x->property("tlSectionId") == "meta") return x;
      return static_cast<QWidget*>(nullptr);
    };
    const auto isOff = [&] { for (const auto& sec : board->layoutData().sections) if (sec.id == "meta") return sec.hidden; return false; };
    const QPoint corner(meta()->width() - 4, meta()->height() - 4);
    QCursor::setPos(meta()->mapToGlobal(corner));
    if (QCursor::pos() != meta()->mapToGlobal(corner)) QSKIP("this platform does not move the pointer");
    const QPointF onWindow = dlg.windowHandle()->mapFromGlobal(QPointF(QCursor::pos()));
    QEnterEvent arrive(onWindow, onWindow, QPointF(QCursor::pos()));   // the pointer arriving, as the platform reports it
    QApplication::sendEvent(dlg.windowHandle(), &arrive);
    QWidget* was = meta();
    QVERIFY(was->underMouse());
    QTest::mouseClick(meta(), Qt::LeftButton, {}, corner);
    QTRY_VERIFY(isOff());
    QApplication::processEvents();
    QVERIFY2(meta() == was && meta()->underMouse(), "restyled where it stands: the section under the still pointer stays hovered");
    QVERIFY2(meta()->findChild<QWidget*>("tlSectionTitle")->property("lit").toBool(), "and its caption lit");
    QCOMPARE(dlg.windowHandle()->cursor().shape(), Qt::OpenHandCursor);
    // The second click of a quick pair arrives as a double-click: it shows the section, and all in it.
    const QPointF at(corner), global(meta()->mapToGlobal(corner));
    QMouseEvent dbl(QEvent::MouseButtonDblClick, at, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(meta(), &dbl);
    QMouseEvent up(QEvent::MouseButtonRelease, at, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(meta(), &up);
    QTRY_VERIFY2(!isOff(), "a quick second click shows it again, whole");
    // In a left-out section an icon is not its own: it grabs as the section does, and its click is the section's.
    board->toggleSection("meta");
    QWidget* links = nullptr;
    for (QWidget* b : meta()->findChildren<QWidget*>("tlItem")) if (b->property("tlItemId") == "links") links = b;
    QVERIFY(links && isOff());
    QCOMPARE(links->cursor().shape(), Qt::OpenHandCursor);
    QTest::mouseClick(links, Qt::LeftButton);
    QTRY_VERIFY2(!isOff(), "a click on one of its icons shows the section");
    for (const auto& sec : board->layoutData().sections)
      for (const auto& it : sec.items) if (it.id == "links") QVERIFY2(!it.hidden, "and leaves the icon as it was");
    QCOMPARE(links->cursor().shape(), Qt::PointingHandCursor);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.toolbarLookDrag.gui.moc"
