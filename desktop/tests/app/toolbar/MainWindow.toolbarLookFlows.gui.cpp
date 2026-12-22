// MainWindow GUI e2e — Visuals ▸ Top menu look end to end: the Settings row's Edit… window saves into the
// window's toolbar, the window's width and wrapping, a click on a section, and an image-only icon moved out
// of the Image section still waiting for an image. Browser twin: e2e/tests/browser/toolbarLook/editor.spec.js.
#include "../../MainWindow.gui.hpp"
#include "../../steppedFrames.gui.hpp"
#include "../../../src/dialogs/toolbarLook/ToolbarLookDialog.hpp"
#include "../../../src/dialogs/toolbarLook/ToolbarLookBoard.hpp"
#include "toolbarLayout.hpp"
#include "motionPrefs.hpp"
#include "../../../src/support/icon/iconMotionTypes.hpp"
#include "../../../src/support/motion/ShimmerOverlay.hpp"

#include <QGraphicsOpacityEffect>
#include <QScopeGuard>
#include <QToolButton>

#include <QLabel>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QGuiApplication>
#include <QScreen>
#include "../../../src/support/modal/modalChrome.hpp"

namespace sp = stencil::support;
using stencil::gui::ToolbarLookBoard;
using stencil::gui::ToolbarLookDialog;

namespace {
  QString captionOf(QWidget* wdg) {
    for (; wdg; wdg = wdg->parentWidget())
      if (auto* label = wdg->findChild<QLabel*>("sectionLabel", Qt::FindDirectChildrenOnly))
        return label->property("sectionTitle").toString();
    return QString();
  }
  bool isHidden(const sp::ToolbarLayout& l, const QString& id) {
    for (const auto& s : l.sections)
      for (const auto& it : s.items)
        if (it.id == id) return it.hidden;
    return false;
  }
}  // namespace

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void theSettingsRowsEditWindowSavesIntoTheToolbar() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    stencil::gui::SettingsDialog settings(w.settings, &w);
    settings.setOnChange([&w](const stencil::gui::Settings& s) { w.applySettings(s, /*persist=*/false); });
    auto* edit = settings.findChild<QPushButton*>("toolbarLookEdit");
    QVERIFY2(edit, "the list ends with Top menu look ▸ Edit…");
    if (qEnvironmentVariableIsSet("STENCIL_TL_GRAB")) {   // a look at the list's end, for a human
      settings.show();
      QApplication::processEvents();
      if (auto* area = settings.findChild<QScrollArea*>()) area->verticalScrollBar()->setValue(area->verticalScrollBar()->maximum());
      QApplication::processEvents();
      settings.grab().save(qEnvironmentVariable("STENCIL_TL_GRAB") + QStringLiteral(".settings.png"));
    }
    bool saved = false;
    QTimer::singleShot(0, [&] {
      ToolbarLookDialog* look = nullptr;
      QTRY_VERIFY((look = qobject_cast<ToolbarLookDialog*>(QApplication::activeModalWidget())));
      look->board()->toggleItem("undo");
      QApplication::processEvents();
      auto* save = look->findChild<QPushButton*>("toolbarLookSave");
      QVERIFY(save);
      QVERIFY2(save->isEnabled(), "Save wakes once something changed");
      save->click();
      saved = true;
    });
    edit->click();
    QVERIFY(saved);
    QVERIFY2(isHidden(sp::parseToolbarLayout(w.settings.toolbarLayout), "undo"), "the window's settings took it");
    QVERIFY2(!w.buttonForAction(w.acts.undo), "and the toolbar shows no undo");
  }

  void overTheSettingsWindowItIsAsWideAsTheEditor() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1400, 900);
    w.show();
    stencil::gui::SettingsDialog settings(w.settings, &w);
    ToolbarLookDialog look(QString(), &settings);
    // The editor window's width, capped by the screen, less the side gap (the offscreen screen is narrow).
    const int screenW = QGuiApplication::primaryScreen()->availableGeometry().width();
    QCOMPARE(look.width(), qBound(stencil::gui::MODAL_WIDTH, qMin(w.width(), screenW) - 40, 1280));
    QVERIFY2(look.width() > settings.width(), "sized from the editor window, not the narrow dialog under it");
  }

  void aLongSectionWrapsUnderItsOneCaption() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1000, 800);
    w.show();
    sp::ToolbarLayout l = sp::defaultToolbarLayout();
    for (const char* id : {"console", "script", "filter", "compare", "showPoints", "lineColor", "pageSize", "units", "flip", "undo", "redo", "help"})
      l = sp::moveToolbarItem(l, id, "image");
    ToolbarLookDialog dlg(sp::toolbarLayoutJson(l), &w);
    dlg.show();
    QApplication::processEvents();
    QFrame* image = nullptr;
    for (QFrame* f : dlg.board()->findChildren<QFrame*>("tlSection")) if (f->isVisible() && f->property("tlSectionId") == "image") image = f;
    QVERIFY(image);
    QSet<int> rows;
    for (QWidget* b : image->findChildren<QWidget*>("tlItem")) rows.insert(b->mapTo(image, QPoint()).y());
    QVERIFY2(rows.size() > 1, "its items take more than one row");
    QVERIFY2(image->geometry().right() <= dlg.board()->width(), "and the section stays inside the board");
    if (qEnvironmentVariableIsSet("STENCIL_TL_GRAB")) dlg.grab().save(qEnvironmentVariable("STENCIL_TL_GRAB") + QStringLiteral(".long.png"));
  }

  void aClickAnywhereOnASectionShowsOrHidesIt() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1400, 900);
    w.show();
    ToolbarLookDialog dlg(QString(), &w);
    dlg.show();
    QApplication::processEvents();
    ToolbarLookBoard* board = dlg.board();
    const auto frameOf = [&](const char* id) {
      for (QFrame* f : board->findChildren<QFrame*>("tlSection")) if (f->isVisible() && f->property("tlSectionId") == id) return f;
      return static_cast<QFrame*>(nullptr);
    };
    const auto isHiddenSection = [&](const char* id) {
      for (const auto& sec : board->layoutData().sections) if (sec.id == id) return sec.hidden;
      return false;
    };
    QFrame* meta = frameOf("meta");
    QVERIFY(meta);
    // The caption lights with its section, not only under the pointer itself.
    auto* title = meta->findChild<QWidget*>("tlSectionTitle");
    QEnterEvent enter(QPointF(meta->width() - 4, meta->height() - 4), QPointF(), QPointF());
    QApplication::sendEvent(meta, &enter);
    QVERIFY2(title->property("lit").toBool(), "the pointer anywhere on the section lights its caption");
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(meta, &leave);
    QVERIFY(!title->property("lit").toBool());
    QVERIFY2(title->testAttribute(Qt::WA_TransparentForMouseEvents), "the caption has no hover of its own");
    QTest::mouseClick(meta, Qt::LeftButton, {}, title->mapTo(meta, title->rect().center()));   // on its caption
    QTRY_VERIFY2(isHiddenSection("meta"), "a click on the caption is the section's");
    QApplication::processEvents();
    meta = frameOf("meta");
    QTest::mouseClick(meta, Qt::LeftButton, {}, QPoint(meta->width() - 4, meta->height() - 4));
    QTRY_VERIFY(!isHiddenSection("meta"));
    QApplication::processEvents();
    meta = frameOf("meta");
    QTest::mouseClick(meta, Qt::LeftButton, {}, QPoint(meta->width() - 4, meta->height() - 4));   // its free corner
    QTRY_VERIFY2(isHiddenSection("meta"), "a click on the section's own body hides it");
    QApplication::processEvents();
    meta = frameOf("meta");
    QTest::mouseClick(meta, Qt::LeftButton, {}, QPoint(meta->width() - 4, meta->height() - 4));
    QTRY_VERIFY2(!isHiddenSection("meta"), "and a second shows it again");
    QApplication::processEvents();
    QWidget* links = nullptr;
    for (QWidget* b : board->findChildren<QWidget*>("tlItem")) if (b->isVisible() && b->property("tlItemId") == "links") links = b;
    QVERIFY(links);
    QTest::mouseClick(links, Qt::LeftButton);
    QTRY_VERIFY2(isHidden(board->layoutData(), "links"), "a click on an item is the item's");
    QVERIFY(!isHiddenSection("meta"));
  }

  void anImageOnlyIconMovedOutStillWaitsForAnImage() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1000, 760);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    stencil::gui::Settings s = w.settings;
    s.toolbarLayout = sp::toolbarLayoutJson(sp::moveToolbarItem(sp::defaultToolbarLayout(), "saveImage", "data", 0));
    w.applySettings(s, /*persist=*/false);
    QWidget* save = nullptr;
    for (QToolButton* b : w.findChildren<QToolButton*>()) if (b->defaultAction() == w.acts.saveImage) save = b;
    QVERIFY(save);
    QCOMPARE(captionOf(save), QStringLiteral("Data"));
    QVERIFY2(!save->isVisibleTo(&w), "no image: hidden like the rest of the image actions");
    w.openPathFromOS(guiTestImage());
    QTRY_VERIFY(w.findChild<CanvasWidget*>()->hasImage());
    QTRY_VERIFY2(save->isVisibleTo(&w), "an image brings it in, in the section it was moved to");
    QCOMPARE(captionOf(save), QStringLiteral("Data"));
  }

  void anItemAnswersAsTheMenusIconsDo() {
    const auto motion = withMotion();
    if (sp::motionReduced()) QSKIP("motion is off in this state");
    const SteppedFrames frames;   // a fade looked at between two beats is still mid-fade, however loaded the machine
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1400, 900);
    w.show();
    ToolbarLookDialog dlg(QString(), &w);
    dlg.show();
    QApplication::processEvents();
    ToolbarLookBoard* board = dlg.board();
    const auto item = [&](const char* id) {
      for (QWidget* b : board->findChildren<QWidget*>("tlItem")) if (b->isVisible() && b->property("tlItemId") == id) return b;
      return static_cast<QWidget*>(nullptr);
    };
    QWidget* redo = item("redo");
    QVERIFY(redo);
    QCOMPARE(redo->cursor().shape(), Qt::PointingHandCursor);
    QCOMPARE(redo->parentWidget()->parentWidget()->cursor().shape(), Qt::OpenHandCursor);
    QVERIFY2(redo->parentWidget()->parentWidget()->toolTip().isEmpty() && redo->toolTip() == "Redo", "the hint says the rest: no section tip, an icon's is its name");
    QVERIFY2(redo->findChild<QWidget*>("shimmerOverlay"), "a shown item sweeps on hover, as the menu's buttons do");
    // Its glyph is the menu's own themed icon, and the item's hover sets its motion going.
    auto* glyph = redo->findChild<QToolButton*>("tlGlyph");
    QVERIFY(glyph && !glyph->icon().isNull());
    QEnterEvent enter(QPointF(4, 4), QPointF(), QPointF());
    QApplication::sendEvent(redo, &enter);
    QVERIFY2(glyph->findChild<QObject*>(stencil::gui::ICON_MOTION_ANIM_NAME), "the glyph moves as the menu's icon does");
    // A click fades it out rather than snapping it grey; a left-out one neither sweeps nor fills on hover.
    board->toggleItem("redo");
    QApplication::processEvents();
    QVERIFY2(item("redo") == redo, "restyled where it stands, never rebuilt: the pointer keeps its hover and cursor");
    auto* fx = qobject_cast<QGraphicsOpacityEffect*>(redo->graphicsEffect());
    QVERIFY(fx);
    QVERIFY2(fx->opacity() > ToolbarLookBoard::ITEM_OFF_OPACITY + 0.05, "it starts from its shown face");
    QTRY_COMPARE_WITH_TIMEOUT(fx->opacity(), ToolbarLookBoard::ITEM_OFF_OPACITY, 20000);
    QVERIFY(redo->property("off").toBool() && redo->property(stencil::gui::NO_SHIMMER_PROPERTY).toBool());
    QVERIFY(!redo->findChild<QWidget*>("shimmerOverlay")->isVisibleTo(redo));
    board->toggleItem("redo");
    QApplication::processEvents();
    fx = qobject_cast<QGraphicsOpacityEffect*>(redo->graphicsEffect());
    QVERIFY2(fx && fx->opacity() < 0.95, "and fades back in");
    QTRY_VERIFY2_WITH_TIMEOUT(!redo->graphicsEffect(), "to its whole face, the fade gone", 20000);
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.toolbarLookFlows.gui.moc"
