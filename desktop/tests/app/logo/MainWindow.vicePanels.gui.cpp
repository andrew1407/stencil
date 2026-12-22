// MainWindow GUI e2e — the vice skin's panels against the browser's (css/vice/ground.css, tiles.css, chat.css): words
// under a graphics effect still paint on screen, a hovered danger tile takes the green bar, the points card holds its
// table inside its slant, and a table's scrollbar runs below its head.
#include "../../MainWindow.gui.hpp"
#include "skinPrefs.hpp"
#include "SelectionPanel.hpp"
#include "ChatDock.hpp"
#include "../../../src/support/retrowave/ground.hpp"
#include "../../../src/support/skin/skinAppliers.hpp"
#include "../../../src/support/vice/inks.hpp"
#include "../../../src/support/vice/paint.hpp"

#include <QAbstractItemView>
#include <QComboBox>
#include <QToolButton>
#include <QPushButton>
#include <QFrame>
#include <QHeaderView>
#include <QLabel>
#include <QLayout>
#include <QPainterPath>
#include <QScreen>
#include <QScrollBar>
#include <QTableWidget>
#include <QVBoxLayout>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static void dress(MainWindow& win) {
    win.settings.motionMode = "water";
    win.applySettings(win.settings, /*persist=*/true);
    QTest::qWait(30);
    QTest::keyClicks(QApplication::focusWidget() ? QApplication::focusWidget() : &win, QStringLiteral("bewisenovice"));
  }
  static int count(const QImage& img, const std::function<bool(const QColor&)>& is) {
    int n = 0;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x) n += is(img.pixelColor(x, y));
    return n;
  }
  static bool isPink(const QColor& c) { return c.red() > 200 && c.green() < 170 && c.blue() > 150; }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }
  void cleanup() {
    if (support::isVice()) { support::setSkin(support::Skin::DEFAULT); support::applyViceLook(false); }
  }

  // A bubble sits under its entrance's opacity effect, as a chip and a popup row do: its shadowed words once painted nothing.
  void wordsUnderAnEffectPaint() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dress(win);
    QVERIFY(support::isVice());
    win.acts.chat->trigger();
    QTest::qWait(400);
    auto* dock = win.findChild<stencil::gui::ChatDock*>();
    QVERIFY(dock && dock->isVisible());
    dock->appendUser("crop ten percent off every edge");
    QTest::qWait(400);
    auto* card = dock->findChild<QFrame*>("chatCardUser");
    QVERIFY(card && card->isVisible() && card->graphicsEffect());
    const QImage shot = win.grab(QRect(card->mapTo(&win, QPoint()), card->size())).toImage();
    QVERIFY2(count(shot, [](const QColor& c) { return c.lightness() > 200; }) > 100, "the words show through the effect");
  }

  // windows.css [role="listbox"]: every row of a selector's list is the menu's pink heavy word, not just the chosen one.
  void aSelectorsRowsArePink() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1280, 860);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dress(win);
    QVERIFY(support::isVice());
    QComboBox* box = nullptr;
    for (QComboBox* b : win.findChildren<QComboBox*>())
      if (!box && b->isVisible() && b->count() > 3 && !b->isEditable()) box = b;
    QVERIFY(box);
    box->showPopup();
    QTest::qWait(300);
    QWidget* list = nullptr;
    for (QWidget* top : QApplication::topLevelWidgets())
      if (top->isVisible() && top != &win && !top->inherits("QMenu"))
        if (auto* v = top->findChild<QAbstractItemView*>()) list = v->viewport();
    QVERIFY(list);
    const QImage rows = list->grab().toImage();
    const int rowH = rows.height() / box->count();
    QVERIFY2(count(rows.copy(0, rowH * 2, rows.width(), rowH), isPink) > 20, "an unchosen row's word is pink");
    box->hidePopup();
  }

  // tiles.css: danger reddens the resting tile alone; under the pointer it is the green bar like any other.
  void aHoveredDangerTileIsGreen() {
    const support::ViceTokens& t = support::viceTokensNow();
    QImage img(60, 40, QImage::Format_ARGB32_Premultiplied);
    for (const bool hover : {false, true}) {
      img.fill(Qt::transparent);
      support::ViceTileState s;
      s.danger = true;
      s.hover = hover;
      { QPainter p(&img); support::paintViceTile(p, QRectF(img.rect()), s, t); }
      QCOMPARE(img.pixelColor(30, 20).rgb(), (hover ? t.green : t.danger).rgb());
    }
  }

  // ground.css pads the card past its slant: the table and the tabs never cross it.
  void thePointsTableStaysInsideItsCard() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.resize(1280, 860);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dress(win);
    QVERIFY(support::isVice());
    QTest::qWait(300);
    auto* panel = win.findChild<stencil::gui::SelectionPanel*>();
    auto* body = win.findChild<QFrame*>("selPanelCard");
    QVERIFY(panel && body && body->isVisible());
    const QPainterPath card = support::viceCardPath(QRectF(support::frameBoxOf(panel)), /*dropsRight=*/false);
    const QRect inside = body->contentsRect().marginsRemoved(body->layout()->contentsMargins());
    for (const QPoint corner : {inside.topLeft(), inside.topRight(), inside.bottomLeft(), inside.bottomRight()})
      QVERIFY2(card.contains(QPointF(body->mapTo(panel, corner))), "each corner of the content inside the slant");
    QWidget* head = win.findChild<QWidget*>("selPanelTitle");
    const QRect tabs = head->contentsRect().marginsRemoved(head->layout()->contentsMargins());
    QVERIFY2(card.contains(QPointF(head->mapTo(panel, tabs.bottomLeft()))), "the tabs inside it too");
  }

  // A fold rewrites the title row's margins (setFoldedHeader): the skin's inset stays over them, and comes off them whole.
  void aFoldedTitleKeepsItsInset() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QLayout* row = win.findChild<QWidget*>("selPanelTitle")->layout();
    const QMargins plain = row->contentsMargins();
    dress(win);
    QTest::qWait(300);
    const QMargins worn = row->contentsMargins();
    QVERIFY2(support::isVice() && worn != plain, "the skin insets the title");
    win.findChild<stencil::gui::SelectionPanel*>()->setFoldedHeader(true);
    QTest::qWait(60);
    QTRY_COMPARE(row->contentsMargins(), worn + QMargins(0, 0, 0, 10));
    cleanup();
    QCOMPARE(row->contentsMargins(), plain + QMargins(0, 0, 0, 10));
  }

  // The browser's head is sticky over its body: the thumb starts under it.
  void aTablesScrollbarRunsBelowItsHead() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dress(win);
    QVERIFY(support::isVice());
    QTableWidget table(40, 3);
    table.setObjectName("projectsTable");   // a table that keeps its own bar
    table.resize(300, 220);
    table.show();
    QVERIFY(QTest::qWaitForWindowExposed(&table));
    QTest::qWait(50);
    QScrollBar* bar = table.verticalScrollBar();
    QVERIFY(bar->isVisible());
    const int head = table.horizontalHeader()->height();
    const QImage img = bar->grab().toImage();
    QVERIFY2(count(img.copy(0, 0, img.width(), head), isPink) == 0, "nothing of the thumb beside the head");
    QVERIFY2(count(img.copy(0, head, img.width(), img.height() - head), isPink) > 0, "the thumb below it");
  }

  // The points table's bar stands outside it, in the card's padding, on no track: below the thumb the card shows,
  // and the black head runs to the table's own right edge (browser css/vice/ground.css).
  void thePointsBarStandsOutsideTheTable() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dress(win);
    QWidget card;
    card.setObjectName("selPanelCard");
    card.setAutoFillBackground(true);
    QPalette red = card.palette();
    red.setColor(QPalette::Window, Qt::red);
    card.setPalette(red);
    card.resize(360, 260);
    auto* table = new QTableWidget(40, 3, &card);
    table->setObjectName("pointsTable");
    table->setGeometry(10, 10, 300, 220);
    card.show();
    QVERIFY(QTest::qWaitForWindowExposed(&card));
    QTest::qWait(50);
    table->verticalScrollBar()->setValue(0);
    QScrollBar* bar = table->verticalScrollBar()->isVisible() ? table->verticalScrollBar() : card.findChild<QScrollBar*>("viceOuterBar");
    QVERIFY(bar && bar->isVisible());
    const QImage img = card.grab().toImage();
    const qreal k = img.width() / qreal(card.width());
    const QPoint track = bar->mapTo(&card, QPoint(bar->width() / 2, bar->height() - 3));
    QCOMPARE(img.pixelColor(int(track.x() * k), int(track.y() * k)), QColor(Qt::red));
    QHeaderView* head = table->horizontalHeader();
    QCOMPARE(head->mapTo(table, QPoint(head->width(), 0)).x(), table->width() - table->frameWidth());
  }

  // chat.css: an error card's configure is a plain blue legend tile with white words, clear of the text above it,
  // and its retry the compact 34 x 23 header tile.
  void anErrorCardsActionsAreLegendTiles() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    dress(win);
    win.acts.chat->trigger();
    QTest::qWait(400);
    auto* dock = win.findChild<stencil::gui::ChatDock*>();
    QVERIFY(dock);
    dock->appendUnreachable("The assistant is turned off \u2014 choose a provider to enable it.", "make it sepia");
    QTest::qWait(500);
    auto* cta = dock->findChild<QPushButton*>("chatConfigureCta");
    auto* retry = dock->findChild<QToolButton*>("chatRetry");
    auto* card = dock->findChild<QFrame*>("chatCardError");
    QVERIFY(cta && retry && card);
    const QImage tile = cta->grab().toImage();
    if (qEnvironmentVariableIsSet("STENCIL_COMPARE_DIR")) win.grab(QRect(card->mapTo(&win, QPoint()), card->size()).adjusted(-12, -8, 12, 8)).save(qEnvironmentVariable("STENCIL_COMPARE_DIR") + "/chat-error-desktop.png");
    const support::ViceTokens& t = support::viceTokensNow();
    QVERIFY2(count(tile, [&](const QColor& c) { return c == t.blue; }) > count(tile, [&](const QColor& c) { return c == t.green; }), "the tile rests blue, not green");
    QCOMPARE(retry->size(), QSize(34, 23));
    QLabel* text = card->findChild<QLabel*>();
    QVERIFY(text);
    QVERIFY2(cta->y() - (text->y() + text->height()) >= 10, qPrintable(QStringLiteral("the tile sits %1px under the text").arg(cta->y() - text->y() - text->height())));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.vicePanels.gui.moc"
