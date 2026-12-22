// MainWindow GUI e2e — A dragged colour paints the project name (browser projectColorButton.js over colorDrag.js):
// the hover-only 🎨 beside the name stands shown for the drag's life and lit as a target while a saved project is open;
// over it the name previews the colour, leaving restores it, a drop commits it; with no project it is no target.
#include "../../MainWindow.gui.hpp"
#include "../../../src/app/project/ProjectTitleController.hpp"
#include "iconDragGui.hpp"
#include "iconDrag.hpp"
#include "colorDrag.hpp"
#include "../../../src/support/control/reveal/controlReveal.hpp"

using namespace stencil::guitest;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static bool paintedOut(const QWidget* w) { return w->property(stencil::support::PAINTED_OUT_PROPERTY).toBool(); }
  static bool lit(const QWidget* w) { return w->property(stencil::support::DROP_TARGET_PROPERTY).toBool(); }
  static QPoint away(MainWindow& win) { return win.mapToGlobal(QPoint(win.width() - 60, win.height() / 2)); }
  static void escape(MainWindow& win) {
    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(&win, &esc);
    QApplication::processEvents();
  }
  static int reveals(MainWindow& win) {
    return win.findChildren<QWidget*>(QString::fromLatin1(stencil::gui::CONTROL_REVEAL_OBJECT_NAME)).size();
  }
  static int colorToasts(MainWindow& win, const QColor& c) {
    int n = 0;
    for (QLabel* l : win.findChildren<QLabel*>()) n += l->text().contains(QStringLiteral("Color set to %1").arg(c.name()));
    return n;
  }
  static bool openSaved(MainWindow& win) {
    QImage img(40, 30, QImage::Format_RGB32);
    img.fill(Qt::darkCyan);
    const QString id = win.parts.chatAppliers.addImageProjectEntry(img, "colour-drop");
    bool landed = false;
    if (id.isEmpty() || !win.projectHost.loadProjectIntoCanvas(id, false, [&landed](bool ok) { landed = ok; })) return false;
    QElapsedTimer clock;   // the picture decodes off the GUI thread
    clock.start();
    while (!landed && clock.elapsed() < 5000) QTest::qWait(20);
    settleLayout(&win, 300);
    return landed;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aColourDragShowsTheProjectColourAndADropPaintsTheName() {
    MainWindow win(nullptr, false);
    win.resize(1400, 860);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QVERIFY(openLoaded(win));
    QVERIFY(openSaved(win));
    QCursor::setPos(away(win));
    win.projectTitle->updateNameHover();
    QWidget* palette = win.nameBar.colorBtn;
    QTRY_VERIFY(palette->isVisible() && paintedOut(palette));
    const QString was = win.projectHost.flows.currentProjectColor();
    const QColor dragged = win.tools.lineColorValue;
    QVERIFY(dragged.isValid() && dragged.name() != was);

    liftIcon(win.tools.lineColorBtn);
    QVERIFY2(!paintedOut(palette) && lit(palette), "the drag shows 🎨 and lights it");
    iconMouse(win.tools.lineColorBtn, QEvent::MouseMove, iconCentre(palette));
    QVERIFY2(win.nameBar.field->styleSheet().contains(dragged.name()), "over it the name previews the colour");
    iconMouse(win.tools.lineColorBtn, QEvent::MouseMove, away(win));
    QVERIFY2(!win.nameBar.field->styleSheet().contains(dragged.name()), "…and leaving restores it");
    escape(win);
    iconMouse(win.tools.lineColorBtn, QEvent::MouseButtonRelease, away(win));
    QTRY_VERIFY2(paintedOut(palette), "cancelled, 🎨 goes back to hover-only");
    QCOMPARE(win.projectHost.flows.currentProjectColor(), was);
    QTest::qWait(400);   // past the chip's double-click window

    liftIcon(win.tools.lineColorBtn);
    dropIcon(win.tools.lineColorBtn, iconCentre(palette));
    QTRY_COMPARE(win.projectHost.flows.currentProjectColor(), dragged.name());
    QTest::qWait(200);
    QTRY_COMPARE(colorToasts(win, dragged), 1);   // one drop, one commit
    QVERIFY2(win.nameBar.field->styleSheet().contains(dragged.name()), "the name wears it");
    QTRY_VERIFY2(paintedOut(palette), "dropped, 🎨 is hover-only again");
  }

  // 🎨 comes and goes with the hover's own in-place reveal, never a pop; a hovered name keeps it without one.
  void theDragRevealsThePaletteInAndOutUnlessTheNameIsHovered() {
    const auto motion = withMotion();
    const auto mode = stencil::support::motionMode();
    const auto restoreMode = qScopeGuard([mode] { stencil::support::setMotionMode(mode); });
    stencil::support::setMotionMode(stencil::support::MotionMode::PARTICLES);
    const bool dustWas = std::exchange(stencil::support::dustOnOffscreen(), true);
    const auto restoreDust = qScopeGuard([dustWas] { stencil::support::dustOnOffscreen() = dustWas; });
    MainWindow win(nullptr, false);
    win.resize(1400, 860);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QVERIFY(openLoaded(win));
    QVERIFY(openSaved(win));
    win.nameBar.hover = false;
    win.projectTitle->refreshProjectNameButtons();
    QWidget* palette = win.nameBar.colorBtn;
    QTRY_VERIFY_WITH_TIMEOUT(palette->isVisible() && paintedOut(palette) && reveals(win) == 0, 3000);

    liftIcon(win.tools.lineColorBtn);
    QVERIFY2(!paintedOut(palette) && reveals(win) > 0, "the drag reveals 🎨 in");
    QTRY_VERIFY_WITH_TIMEOUT(reveals(win) == 0, 3000);
    dropIcon(win.tools.lineColorBtn, away(win));
    QVERIFY2(paintedOut(palette) && reveals(win) > 0, "unhovered, the end reveals it out");
    QTRY_VERIFY_WITH_TIMEOUT(reveals(win) == 0, 3000);
    QTest::qWait(400);

    QCursor::setPos(iconCentre(palette));   // the drag ends over the name, so it stays hovered
    win.projectTitle->updateNameHover();
    QTRY_VERIFY_WITH_TIMEOUT(win.nameBar.hover && !paintedOut(palette) && reveals(win) == 0, 3000);
    liftIcon(win.tools.lineColorBtn);
    QCOMPARE(reveals(win), 0);
    dropIcon(win.tools.lineColorBtn, iconCentre(palette));
    QVERIFY2(!paintedOut(palette) && reveals(win) == 0, "a hovered name keeps 🎨 without a reveal");
  }

  void anIncognitoSessionIsNoTarget() {
    MainWindow win(nullptr, false);
    win.resize(1400, 860);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QVERIFY(openLoaded(win));
    QVERIFY(openSaved(win));
    win.acts.incognito->setChecked(true);
    QTRY_VERIFY(win.projectHost.incognito);
    settleLayout(&win, 200);
    liftIcon(win.tools.lineColorBtn);
    QVERIFY2(!lit(win.nameBar.colorBtn), "incognito: the name takes no colour");
    dropIcon(win.tools.lineColorBtn, away(win));
    win.acts.incognito->setChecked(false);
  }

  void withNoProjectThereIsNoTarget() {
    MainWindow win(nullptr, false);
    win.resize(1400, 860);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QVERIFY(openLoaded(win));
    settleLayout(&win, 200);
    liftIcon(win.tools.lineColorBtn);
    QVERIFY2(!lit(win.nameBar.colorBtn), "no saved project: the name takes no colour");
    dropIcon(win.tools.lineColorBtn, away(win));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.projectColorDrop.gui.moc"
