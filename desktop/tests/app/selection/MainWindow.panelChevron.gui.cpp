// MainWindow GUI e2e — The points panel's show/hide chevron is the browser's #toggle-coord-panel: a 28px square whose
// 16px chevron stands centred in both directions (`>` open on the header, `<` folded on the canvas edge), the glyph's
// ink the browser's size (measured live under vice: 7.8 × 12.5 css px, its outline included); centred in every skin.
#include "../../MainWindow.gui.hpp"
#include "../../MainWindowSkin.gui.hpp"
#include "skinPrefs.hpp"

#include <QDir>
#include <QHash>

#include <algorithm>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private:
  static constexpr int SCALE = 4;   // rendered at 4x, so a quarter pixel of drift shows
  struct Ink { QRectF box; QSizeF button; };
  // The glyph's ink in css px: whatever inside the face (past the border's corners) is far from the face's own colour.
  static Ink inkOf(QToolButton* b, const QString& shot) {
    QImage img(b->size() * SCALE, QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(SCALE);
    img.fill(Qt::transparent);
    b->render(&img);
    img.setDevicePixelRatio(1);
    const QString dir = qEnvironmentVariable("STENCIL_TIP_SHOTS");
    if (!dir.isEmpty()) img.save(QDir(dir).filePath(shot));
    // Inside the middle 14 px: room for the glyph (~8 x 12.5), clear of the border, its corners and the drop.
    const QRect mid(img.width() / 2 - 7 * SCALE, img.height() / 2 - 7 * SCALE, 14 * SCALE, 14 * SCALE);
    QHash<QRgb, int> seen;   // the face: the commonest colour there
    for (int y = mid.top(); y <= mid.bottom(); ++y)
      for (int x = mid.left(); x <= mid.right(); ++x) ++seen[img.pixel(x, y)];
    const QColor face = QColor::fromRgb(std::max_element(seen.begin(), seen.end()).key());
    int x0 = img.width(), y0 = img.height(), x1 = -1, y1 = -1;
    for (int y = mid.top(); y <= mid.bottom(); ++y)
      for (int x = mid.left(); x <= mid.right(); ++x) {
        const QColor c = img.pixelColor(x, y);
        if (std::abs(c.red() - face.red()) + std::abs(c.green() - face.green()) + std::abs(c.blue() - face.blue()) <= 90) continue;
        x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x); y1 = std::max(y1, y);
      }
    return {QRectF(QPointF(x0, y0) / SCALE, QPointF(x1 + 1, y1 + 1) / SCALE), QSizeF(b->size())};
  }
  static void wear(MainWindow& win, const QString& skin) {
    auto& t = win.parts.theme;
    if (support::isWebcore()) t.toggleWebcore(false);
    if (support::isAqua()) t.toggleAqua(false);
    if (support::isRetrowave()) t.toggleRetrowave(false);
    if (support::isVice()) t.toggleVice(false);
    if (skin == "webcore") t.toggleWebcore(false);
    if (skin == "aqua") t.toggleAqua(false);
    if (skin == "retrowave") t.toggleRetrowave(false);
    if (skin == "vice") t.toggleVice(false);
  }
  static void checkCentred(const Ink& ink, const QString& what) {
    QVERIFY2(ink.box.isValid(), qPrintable(what + ": no glyph painted"));
    const QPointF off = ink.box.center() - QPointF(ink.button.width() / 2, ink.button.height() / 2);
    QVERIFY2(std::abs(off.x()) <= 1 && std::abs(off.y()) <= 1,
             qPrintable(QStringLiteral("%1: the glyph sits %2, %3 px off the button's centre").arg(what).arg(off.x()).arg(off.y())));
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() { stencil::gui::fileStore::saveSkin({}); }

  void theChevronIsCentredAndTheBrowsersSize() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    win.settings.themeMode = QStringLiteral("dark");
    win.settings.accentColor = QStringLiteral("pink");
    win.applySettings(win.settings, /*persist=*/false);
    stencil::core::Line line;
    line.points = {{20, 20}, {60, 20}};
    openLoaded(win)->setLines({line});
    win.canvas->selectLineByIndex(0);
    for (const QString skin : {"default", "vice", "aqua", "retrowave", "webcore"}) {
      wear(win, skin);
      const bool vice = skin == QLatin1String("vice");
      win.acts.panel->setChecked(true);
      settleLayout(&win, 120);
      QToolButton* open = win.selPanel->findChild<QToolButton*>(QStringLiteral("panelCollapseBtn"));
      QVERIFY(open && open->isVisible());
      QCOMPARE(open->size(), QSize(28, 28));
      QCOMPARE(open->iconSize(), QSize(16, 16));
      const Ink o = inkOf(open, QStringLiteral("chevron-open-%1-desktop.png").arg(skin));
      checkCentred(o, skin + " open >");
      win.acts.panel->setChecked(false);
      settleLayout(&win, 120);
      QToolButton* closed = win.tools.panelReopenBtn;
      QVERIFY(closed && closed->isVisible());
      QCOMPARE(closed->size(), QSize(28, 28));
      const Ink c = inkOf(closed, QStringLiteral("chevron-closed-%1-desktop.png").arg(skin));
      checkCentred(c, skin + " closed <");
      QVERIFY2(std::abs(o.box.width() - c.box.width()) <= 0.5 && std::abs(o.box.height() - c.box.height()) <= 0.5,
               "the two directions are one glyph, mirrored");
      if (vice) {   // the browser's ink under vice, measured live
        QVERIFY2(std::abs(o.box.width() - 7.83) <= 1 && std::abs(o.box.height() - 12.5) <= 1,
                 qPrintable(QStringLiteral("vice: the glyph's ink is %1 x %2 px, the browser's 7.8 x 12.5").arg(o.box.width()).arg(o.box.height())));
      }
    }
    wear(win, QStringLiteral("default"));
  }

  // The panel slides away from under a still pointer, so no Leave comes: the hide key the pointer pressed goes unlit as
  // the fold starts, and neither the flight's picture nor the playstencil halo keep it hovered.
  void theHideKeyIsUnlitAsThePanelFolds() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1200, 800);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    openLoaded(win);
    dress(win, "playstencil");
    QVERIFY(support::isPlayStencil());
    win.acts.panel->setChecked(true);
    settleLayout(&win, 120);
    QToolButton* hide = win.selPanel->findChild<QToolButton*>(QStringLiteral("panelCollapseBtn"));
    QVERIFY(hide && hide->isVisible());
    hide->setAttribute(Qt::WA_UnderMouse, true);   // what the pointer's Enter leaves set
    QEnterEvent in(QPointF(5, 5), QPointF(5, 5), hide->mapToGlobal(QPointF(5, 5)));
    QCoreApplication::sendEvent(hide, &in);
    int leaves = 0;
    struct Count : QObject {
      int& n;
      explicit Count(int& n) : n(n) {}
      bool eventFilter(QObject*, QEvent* e) override { n += e->type() == QEvent::Leave; return false; }
    } count(leaves);
    hide->installEventFilter(&count);
    win.acts.panel->setChecked(false);
    QVERIFY2(!hide->underMouse(), "the hide key was still hovered as the panel left");
    QCOMPARE(leaves, 1);
    hide->removeEventFilter(&count);
    hide->setAttribute(Qt::WA_UnderMouse, true);   // the pointer moves a hair while the panel slides out from under it
    QEnterEvent again(QPointF(6, 6), QPointF(6, 6), hide->mapToGlobal(QPointF(6, 6)));
    QCoreApplication::sendEvent(hide, &again);
    QVERIFY2(!hide->underMouse(), "the leaving panel's hide key lit again under a moving pointer");
    settleLayout(&win, 400);
    stencil::gui::fileStore::saveSkin({});
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.panelChevron.gui.moc"
