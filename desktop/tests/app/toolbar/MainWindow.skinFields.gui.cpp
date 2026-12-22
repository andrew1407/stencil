// MainWindow GUI e2e — A skin's fields and pop-up rows as the browser's: creed's project-name field takes its gold frame
// in edit, the custom page fields keep their value off the rule under W × H, and a pop-up row's glyph follows its lit words.
#include "../../MainWindow.gui.hpp"
#include "../../MainWindowSkin.gui.hpp"
#include "../../../src/app/project/ProjectTitleController.hpp"
#include "../../../src/support/menu/SearchCombo.hpp"
#include "../../../src/support/skin/SkinLookStrategy.hpp"
#include "../../../src/support/creed/inks.hpp"
#include "../../../src/support/modal/modalChrome.hpp"
#include "../../../src/support/control/UnderlineTabBar.hpp"
#include "../../../src/dialogs/meta/links/LinksDialog.hpp"
#include "ConsoleWindow.hpp"

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static QColor topEdge(QWidget* w) {
    const QImage im = w->grab().toImage();
    QHash<QRgb, int> seen;
    for (int x = 6; x < im.width() - 6; ++x) ++seen[im.pixel(x, 0)];
    QRgb most = 0;
    for (auto it = seen.cbegin(); it != seen.cend(); ++it) if (!most || it.value() > seen.value(most)) most = it.key();
    return QColor(most);
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  // Its own sheet outranks the skin's field rules, so it carried the accent's blue under creed (user report).
  void creedsProjectNameFieldEditsInGold() {
    MainWindow win(nullptr, false);
    win.resize(1400, 900);
    QVERIFY(shown(win));
    openLoaded(win);
    win.parts.theme.toggleCreed();
    win.projectTitle->enterNameEdit();
    QTest::qWait(100);
    auto* field = win.findChild<QLineEdit*>(QStringLiteral("projectNameField"));
    QVERIFY(field);
    const QColor gold = support::skinLook().ink(support::SkinLookStrategy::Ink::FIELD_FOCUS, true);
    QVERIFY(gold.isValid());
    const QColor edge = topEdge(field);
    QVERIFY2(qAbs(edge.hue() - gold.hue()) < 20 && edge.saturation() > 40, qPrintable(edge.name()));
    win.parts.theme.toggleCreed();
  }

  // pageSections.js width:96px: squeezed to 56 the skin's inset was clamped and the value sat on the rule (user report).
  void customPageFieldsKeepTheirInset() {
    MainWindow win(nullptr, false);
    win.resize(1600, 1000);
    QVERIFY(shown(win));
    openLoaded(win);
    win.parts.theme.toggleCreed();
    win.units.pageSize->setCurrentIndex(win.units.pageSize->findData(QStringLiteral("custom")));
    QCOMPARE(win.units.pageSize->itemText(win.units.pageSize->findData(QStringLiteral("custom"))), QStringLiteral("Custom…"));
    QTest::qWait(100);
    QStringList captions;   // W width × H height, as the browser's (user report)
    for (QLabel* l : win.units.customGroup->findChildren<QLabel*>(QStringLiteral("pageDimLabel"))) if (l->isVisible()) captions << l->text();
    QCOMPARE(captions, QStringList({"W", "×", "H"}));
    for (QDoubleSpinBox* f : {win.units.customW, win.units.customH}) {
      QCOMPARE(f->width(), 96);
      QVERIFY(f->findChild<QLineEdit*>()->textMargins().left() >= support::skinTraits().fieldTextMarginPx);
    }
    win.parts.theme.toggleCreed();
  }

  // windows.css: a lit row's words turn gold, and its glyph with them; the glyph kept the resting ink (user report).
  void aPopupRowsGlyphTakesItsLitWords() {
    MainWindow win(nullptr, false);
    win.resize(1600, 1000);
    QVERIFY(shown(win));
    openLoaded(win);
    win.parts.theme.toggleCreed();
    stencil::gui::SearchComboBox* fit = nullptr;
    for (QComboBox* q : win.findChildren<QComboBox*>())
      if (auto* c = dynamic_cast<stencil::gui::SearchComboBox*>(q); c && c->findData(QStringLiteral("fitLandscape")) >= 0) fit = c;
    QVERIFY(fit);
    fit->setEnabled(true);
    fit->showPopup();
    QListView* list = fit->popupList();
    QTRY_VERIFY(list->isVisible());
    const QModelIndex row = list->model()->index(fit->currentIndex(), 0);
    const QRect r = list->visualRect(row);
    const QImage im = list->viewport()->grab().toImage();
    const QColor lit = support::skinLook().ink(support::SkinLookStrategy::Ink::HOT_ROW_WORDS, true);
    int near = 0;
    for (int y = r.top(); y <= r.bottom(); ++y)
      for (int x = r.left(); x < r.left() + r.height() + 10; ++x) {
        const QColor c = im.pixelColor(x, y);
        near += qAbs(c.red() - lit.red()) + qAbs(c.green() - lit.green()) + qAbs(c.blue() - lit.blue()) < 40;
      }
    fit->hidePopup();
    QVERIFY2(near > 6, "the chosen row's glyph is drawn in its words' gold");
    win.parts.theme.toggleCreed();
  }
  // tiles.css and windows.css: a glyph is its words' colour, so a hovered button's and a chosen tab's turn gold (user report).
  void creedsLitButtonAndChosenTabGlyphsAreGold() {
    MainWindow win(nullptr, false);
    QVERIFY(shown(win));
    win.parts.theme.toggleCreed();
    QDialog box(&win);
    auto* lay = new QVBoxLayout(&box);
    auto* tabs = new stencil::gui::UnderlineTabWidget(&box);
    tabs->addTab(new QWidget, QStringLiteral("Host"));
    tabs->addTab(new QWidget, QStringLiteral("Join"));
    tabs->setTabGlyph(0, QStringLiteral("server"));
    tabs->setTabGlyph(1, QStringLiteral("link"));
    tabs->setCurrentIndex(1);
    auto* btn = new QPushButton(QStringLiteral("Connect"), &box);
    stencil::gui::makeModalCta(btn, QStringLiteral("plus"));
    btn->setFocusPolicy(Qt::NoFocus);   // focus alone draws the glyph Active
    lay->addWidget(tabs);
    lay->addWidget(btn);
    box.show();
    QVERIFY(QTest::qWaitForWindowExposed(&box));
    QTest::qWait(100);
    const auto goldish = [](const QImage& im, QRect r) {
      int n = 0;
      for (int y = r.top(); y <= r.bottom(); ++y)
        for (int x = r.left(); x <= r.right(); ++x) {
          const QColor c = im.pixelColor(x, y);
          n += c.alpha() > 200 && c.red() > 180 && c.green() > 160 && c.red() - c.blue() > 30;   // gold or its pale ink, never white
        }
      return n;
    };
    const QRect chosen = tabs->tabBar()->tabRect(1);
    QVERIFY2(goldish(tabs->tabBar()->grab().toImage(), QRect(chosen.left(), chosen.top(), 33, chosen.height() - 4)) > 6,
             "the chosen tab's glyph is gold");
    btn->setAttribute(Qt::WA_UnderMouse, true);
    btn->update();
    QTest::qWait(50);
    const QImage lit = btn->grab().toImage();
    btn->setAttribute(Qt::WA_UnderMouse, false);
    const int words = btn->fontMetrics().horizontalAdvance(btn->text());
    const int glyphLeft = (lit.width() - words - btn->iconSize().width()) / 2 - 4;   // the label is centred, glyph first
    QVERIFY2(goldish(lit, QRect(glyphLeft, 4, btn->iconSize().width(), lit.height() - 8)) > 6, "the hovered button's glyph is gold");
    box.close();
    win.parts.theme.toggleCreed();
  }

  // windows.css #links-modal-overlay: the open key's glyph gold, the remove key's a pale red cross (user report).
  void creedsLinkKeysWearGoldAndAPaleRedCross() {
    MainWindow win(nullptr, false);
    QVERIFY(shown(win));
    win.parts.theme.toggleCreed();
    {
      stencil::gui::LinksDialog box(QStringLiteral("https://example.com/a.png"), QString(), true, "A3", "cm", &win);
      box.show();
      QVERIFY(QTest::qWaitForWindowExposed(&box));
      const auto ink = [](QPushButton* b) {
        const QImage im = b->icon().pixmap(QSize(14, 14), 2.0).toImage();
        double r = 0, g = 0, bl = 0, n = 0;
        for (int y = 0; y < im.height(); ++y)
          for (int x = 0; x < im.width(); ++x)
            if (const QColor c = im.pixelColor(x, y); c.alpha() > 220) r += c.red(), g += c.green(), bl += c.blue(), ++n;
        return n ? QColor(int(r / n), int(g / n), int(bl / n)) : QColor();
      };
      QColor open, cross;
      for (QPushButton* b : box.findChildren<QPushButton*>()) {
        if (!b->property("miniChip").toBool()) continue;
        (b->property("modalDangerGhost").toBool() ? cross : open) = ink(b);
      }
      QVERIFY2(open.isValid() && open.red() - open.blue() > 60, qPrintable(open.name()));     // gold
      QVERIFY2(cross.isValid() && cross.red() - cross.green() > 40 && cross.blue() > 120, qPrintable(cross.name()));   // pale red
    }
    win.parts.theme.toggleCreed();
  }
  // windows.css #console-overlay: the prompt's mark and the rule above it are gold, not the accent (user report).
  void creedsConsolePromptAndRuleAreGold() {
    MainWindow win(nullptr, false);
    QVERIFY(shown(win));
    win.parts.theme.toggleCreed();
    win.acts.console->trigger();
    stencil::gui::ConsoleWindow* console = win.parts.console.consoleWindow();
    QVERIFY(console);
    QTest::qWait(100);
    auto* mark = console->findChild<QLabel*>(QStringLiteral("consolePromptMark"));
    auto* rule = console->findChild<QFrame*>(QStringLiteral("consoleRule"));
    QVERIFY(mark && rule);
    const QImage line = rule->grab().toImage();
    const QColor ruled = line.pixelColor(line.width() / 2, 0);
    QVERIFY2(ruled.red() - ruled.blue() > 40, qPrintable(ruled.name()));
    const QColor ink = mark->palette().color(mark->foregroundRole());
    QVERIFY2(ink.red() - ink.blue() > 60, qPrintable(ink.name()));
    console->close();
    win.parts.theme.toggleCreed();
  }
  // A window narrow enough to take the room a longer mode needs keeps "Crop" and its glyph where they were (user report).
  void aNarrowWindowKeepsThePageFitWords() {
    MainWindow win(nullptr, false);
    QVERIFY(shown(win));
    win.parts.theme.toggleVice();
    QComboBox* fit = win.tools.pageFit;
    QTest::qWait(300);
    const QImage full = fit->grab().toImage();
    win.resize(700, 900);
    QTest::qWait(300);
    QTRY_VERIFY2(fit->width() < fit->sizeHint().width(), "the window no longer squeezes the combo: narrow it further");
    const QImage narrow = fit->grab().toImage();
    int differ = 0, seen = 0;
    for (int y = 0; y < narrow.height(); ++y)
      for (int x = 0; x < narrow.width() / 2; ++x, ++seen) differ += narrow.pixel(x, y) != full.pixel(x, y);
    QVERIFY2(differ * 10 < seen, qPrintable(QStringLiteral("%1 of %2 px moved").arg(differ).arg(seen)));
    win.parts.theme.toggleVice();
  }
  // tiles.css .idle-create-btn:hover: its glyph and words turn gold and its rim glows (user report).
  void creedsIdleCardLightsGold() {
    MainWindow win(nullptr, false);
    QVERIFY(shown(win));
    win.parts.theme.toggleCreed();
    const auto rest = support::skinLook().idleFace(false, 32, 2.0, -1), hot = support::skinLook().idleFace(true, 32, 2.0, -1);
    QVERIFY(rest && hot);
    QVERIFY2(hot->ink.red() - hot->ink.blue() > 60 && hot->shadow.color.isValid() && !rest->shadow.color.isValid(), qPrintable(hot->ink.name()));
    QVERIFY(hot->glyph != rest->glyph);
    win.parts.theme.toggleCreed();
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.skinFields.gui.moc"
