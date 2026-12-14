// MainWindow GUI e2e — A row dragged out of an open selector list (support/drag/listItemDrag) rides as the row the
// list shows: the menu's own opaque ground under its words at full strength, its corners as the skin rounds the lit row,
// in every skin and both themes, nothing of the picture showing through. STENCIL_DRAG_SHOTS names a folder for the shots.
#include "../../MainWindow.gui.hpp"
#include "iconDragGui.hpp"
#include "iconDrag.hpp"
#include "dragOverlays.hpp"
#include "skinPrefs.hpp"
#include "../../../src/support/sheets/rowRadius.hpp"

#include <QHoverEvent>
#include <cmath>

namespace sp = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  static QPoint canvasMid(const MainWindow& win) { return win.scroll->mapToGlobal(win.scroll->rect().center()); }

  // The least alpha inside the ghost's face, its rounded corners aside.
  static int faceAlpha(sp::DragGhost* ghost) {
    // Painted alone over nothing: grab() would lay the window's ground under it first.
    QImage img(ghost->size(), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    ghost->render(&img, QPoint(), QRegion(), QWidget::DrawChildren);
    const int dpr = 1;
    const QSize face = ghost->faceSize();
    const QRect inner = QRect(QPoint((ghost->width() - face.width()) / 2, (ghost->height() - face.height()) / 2), face)
                            .adjusted(8, 3, -8, -3);
    int least = 255;
    for (int y = inner.top(); y <= inner.bottom(); ++y)
      for (int x = inner.left(); x <= inner.right(); ++x) least = std::min(least, qAlpha(img.pixel(x * dpr, y * dpr)));
    return least;
  }

  // The lit row's painted corner, px: its top-left 9x9 keeps the unlit look over r^2 (1 - pi/4) px; -1 when the lit
  // row looks as the unlit one does.
  static double litCorner(QListView* list, const QModelIndex& idx, const QString& shot) {
    QWidget* port = list->viewport();
    QWidget* menu = list->window();
    const QRect cell = list->visualRect(idx);
    const auto grabCell = [&] { return menu->grab(QRect(port->mapTo(menu, cell.topLeft()), cell.size())).toImage(); };
    const QImage plain = grabCell();
    QHoverEvent hover(QEvent::HoverMove, QPointF(cell.center()), QPointF(port->mapToGlobal(cell.center())), QPointF(-1, -1));
    QApplication::sendEvent(port, &hover);
    QTest::qWait(20);
    const QImage lit = grabCell();
    if (!shot.isEmpty()) lit.save(shot);
    const auto gap = [&](int x, int y) {
      const QColor a = plain.pixelColor(x, y), b = lit.pixelColor(x, y);
      return std::abs(a.red() - b.red()) + std::abs(a.green() - b.green()) + std::abs(a.blue() - b.blue());
    };
    if (gap(cell.width() / 2, 1) < 40) return -1;
    int unlit = 0;
    for (int y = 0; y < 9; ++y)
      for (int x = 0; x < 9; ++x) unlit += gap(x, y) < 24;
    return std::sqrt(unlit / (1 - M_PI / 4));
  }

  static void checkGhost(sp::Skin skin, const QString& theme) {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(openLoaded(win) && win.canvas->hasImage());
    win.settings.themeMode = theme;
    win.applyTheme();
    if (skin != sp::Skin::DEFAULT) win.parts.theme.toggleSkin(skin, /*entered=*/false);
    settleLayout(&win, 150);
    auto* combo = static_cast<stencil::gui::SearchComboBox*>(win.tools.imageFilter);
    combo->showPopup();
    QListView* list = combo->popupList();
    QModelIndex invert;
    for (int r = 0; r < list->model()->rowCount(); ++r)
      if (list->model()->index(r, 0).data(Qt::UserRole).toString() == QStringLiteral("invert")) invert = list->model()->index(r, 0);
    QVERIFY(invert.isValid());
    QWidget* port = list->viewport();
    const QString dir = qEnvironmentVariable("STENCIL_DRAG_SHOTS");
    if (!dir.isEmpty()) QDir().mkpath(dir);
    const QString file = QStringLiteral("ghost-%1-%2").arg(*sp::skinName(skin) ? sp::skinName(skin) : "default", theme);
    const double painted = litCorner(list, invert, dir.isEmpty() ? QString() : dir + QLatin1Char('/') + file + QStringLiteral("-row.png"));
    iconMouse(port, QEvent::MouseButtonPress, port->mapToGlobal(list->visualRect(invert).center()));
    iconMouse(port, QEvent::MouseMove, canvasMid(win));
    QList<sp::DragGhost*> ghosts;
    for (QWidget* w : win.findChildren<QWidget*>())
      if (auto* g = dynamic_cast<sp::DragGhost*>(w)) ghosts << g;
    QCOMPARE(ghosts.size(), 1);
    QTest::qWait(30);
    const QString name = QStringLiteral("%1 %2").arg(QLatin1String(sp::skinName(skin)), theme);
    if (!dir.isEmpty()) {
      win.grab().save(dir + QLatin1Char('/') + file + QStringLiteral(".png"));
      static_cast<QWidget*>(ghosts.first())->grab().save(dir + QLatin1Char('/') + file + QStringLiteral("-alone.png"));
    }
    sp::DragGhost* ghost = ghosts.first();
    QVERIFY2(ghost->cornerRadius() == sp::rowRadiusPx(), qPrintable(QStringLiteral("%1: corner %2").arg(name).arg(ghost->cornerRadius())));
    // vice's lit row is its leaning bar art (border-image), which no radius rounds: the ghost keeps the row rule's.
    QVERIFY2(painted < 0 || skin == sp::Skin::VICE || std::abs(painted - ghost->cornerRadius()) < 1.5,
             qPrintable(QStringLiteral("%1: the lit row rounds %2px, its ghost %3").arg(name).arg(painted).arg(ghost->cornerRadius())));
    // A square ghost covers its very corner; a round one leaves it to the rim's see-through shine.
    QImage img(ghost->size(), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    ghost->render(&img, QPoint(), QRegion(), QWidget::DrawChildren);
    const QPoint corner((ghost->width() - ghost->faceSize().width()) / 2, (ghost->height() - ghost->faceSize().height()) / 2);
    QCOMPARE(qAlpha(img.pixel(corner)) == 255, ghost->cornerRadius() == 0);
    qInfo("%s: lit row %.2fpx, ghost %d", qPrintable(name), painted, ghost->cornerRadius());
    const int least = faceAlpha(ghost);
    QVERIFY2(least == 255, qPrintable(QStringLiteral("%1: the row's ghost is see-through (alpha %2)").arg(name).arg(least)));
    iconMouse(port, QEvent::MouseButtonRelease, port->mapToGlobal(list->visualRect(invert).center()));
    QApplication::processEvents();
    combo->hidePopup();
    if (skin != sp::Skin::DEFAULT) win.parts.theme.toggleSkin(skin, /*entered=*/false);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() { stencil::gui::fileStore::saveSkin({}); }

  void aDraggedRowIsOpaqueInEitherTheme() {
    for (const QString& theme : {QStringLiteral("light"), QStringLiteral("dark")}) checkGhost(sp::Skin::DEFAULT, theme);
  }

  void aDraggedRowIsOpaqueInEverySkin() {
    for (const sp::SkinName& n : sp::SKIN_NAMES) checkGhost(n.skin, QStringLiteral("light"));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.rowGhost.gui.moc"
