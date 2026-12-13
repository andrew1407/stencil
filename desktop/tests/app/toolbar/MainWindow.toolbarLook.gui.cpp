// MainWindow GUI e2e — Visuals ▸ Top menu look: a saved layout moves the real toolbar widgets (items across
// sections, a new section, exclusions), an untouched one leaves the row as built, and a reset puts it back;
// a corrupt saved layout repairs to every item exactly once.
// Browser twins: tests/core/settings/toolbarLayout.test.js, tests/ui/toolbar/toolbarArrange.test.js.
#include "../../MainWindow.gui.hpp"
#include "../../../src/dialogs/toolbarLook/ToolbarLookDialog.hpp"
#include "../../../src/dialogs/toolbarLook/ToolbarLookBoard.hpp"
#include "../../../src/support/modal/modalChrome.hpp"
#include "WrapRow.hpp"
#include "toolbarLayout.hpp"

#include <QLabel>
#include <QToolBar>

namespace sp = stencil::support;

namespace {
  // Each shown section's caption and the visible item ids in it, in row order.
  QStringList rowShape(MainWindow& w) {
    QStringList out;
    auto* wrap = stencil::gui::wrapRowIn(w.findChild<QToolBar*>("mainToolbar"));
    for (int i = 0; wrap && i < wrap->getFlow()->count(); ++i) {
      QWidget* sec = wrap->getFlow()->itemAt(i)->widget();
      const auto* label = sec ? sec->findChild<QLabel*>("sectionLabel") : nullptr;
      if (label) out << label->property("sectionTitle").toString();
    }
    return out;
  }
  QWidget* sectionOf(QWidget* wdg) {
    for (; wdg; wdg = wdg->parentWidget())
      if (wdg->findChild<QLabel*>("sectionLabel", Qt::FindDirectChildrenOnly)) return wdg;
    return nullptr;
  }
}  // namespace

class MainWindowGuiTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void theModelRepairsAndMovesLikeTheBrowser() {
    const sp::ToolbarLayout d = sp::defaultToolbarLayout();
    QCOMPARE(d.sections.size(), sp::toolbarCanon().sections.size());
    for (const auto& s : d.sections)
      for (const auto& it : s.items) QVERIFY2(it.id != "voiceChat", "the desktop has no voice chat");
    sp::ToolbarLayout l = sp::newToolbarSection(d, "chat");
    l = sp::newToolbarSection(l, "console");
    QCOMPARE(l.sections.at(l.sections.size() - 2).title, QStringLiteral("New Section"));
    QCOMPARE(l.sections.last().title, QStringLiteral("New Section 1"));
    l = sp::moveToolbarItem(l, "formula", "page");
    for (const auto& s : l.sections) QVERIFY2(s.id != "formula", "a section emptied by a move goes");
    QCOMPARE(sp::parseToolbarLayout(sp::toolbarLayoutJson(l)), l);
    QCOMPARE(sp::toolbarLayoutJson(d), QString());
    QVERIFY(sp::isDefaultToolbarLayout(sp::parseToolbarLayout("{broken")));
    sp::ToolbarLayout locked = d;
    for (auto& s : locked.sections)
      for (auto& it : s.items) if (it.id == "visuals") { it.hidden = true; s.hidden = true; }
    QCOMPARE(sp::normalizeToolbarLayout(locked), d);
  }

  // A saved layout is whatever the settings file holds: any shape repairs to every item exactly once.
  void aCorruptSavedLayoutRepairsToEveryItemOnce() {
    const auto whole = [](const sp::ToolbarLayout& l) {
      QStringList ids;
      QSet<QString> sectionIds;
      for (const auto& s : l.sections) {
        if (s.items.isEmpty() || sectionIds.contains(s.id) || s.title.size() > sp::toolbarCanon().titleMaxLength) return false;
        sectionIds.insert(s.id);
        for (const auto& it : s.items) ids << it.id;
      }
      return ids.size() == sp::desktopToolbarItems().size() && QSet<QString>(ids.begin(), ids.end()) == sp::desktopToolbarItems();
    };
    for (const char* json : {"", "[]", "null", "{\"sections\":\"x\"}", "{\"sections\":{}}", "{\"sections\":[1,\"a\",null]}"})
      QVERIFY2(sp::isDefaultToolbarLayout(sp::parseToolbarLayout(QString::fromLatin1(json))), json);
    const QString title(500, QLatin1Char('t'));
    const QString messy = QStringLiteral(
        "{\"sections\":[{\"id\":\"page\",\"title\":\"%1\",\"items\":[\"formula\",\"formula\",\"nope\",7,{\"id\":3}]},"
        "{\"id\":\"page\",\"items\":[\"formula\",\"voiceChat\",\"chat\"]},{\"id\":\"\",\"items\":\"x\"},"
        "{\"id\":7,\"title\":[],\"hidden\":\"yes\",\"items\":[{\"id\":\"visuals\",\"hidden\":true}]}]}").arg(title);
    const sp::ToolbarLayout repaired = sp::parseToolbarLayout(messy);
    QVERIFY2(whole(repaired), "duplicates, unknown ids, wrong types and a long title repair to every item once");
    for (const auto& s : repaired.sections)
      for (const auto& it : s.items)
        if (sp::isLockedToolbarItem(it.id)) QVERIFY2(!it.hidden && !s.hidden, "the locked item stays shown");
    QCOMPARE(sp::parseToolbarLayout(sp::toolbarLayoutJson(repaired)), repaired);
  }

  // The browser's rule (toolbarLayout.json _doc): a repeated section id goes whole, only sectionsMax entries are read.
  void aRepeatedSectionGoesWholeAndTheCapBindsLikeTheBrowser() {
    const sp::ToolbarLayout dup = sp::parseToolbarLayout(QStringLiteral(
        "{\"sections\":[{\"id\":\"mine\",\"items\":[\"undo\"]},{\"id\":\"mine\",\"items\":[\"redo\"]}]}"));
    QCOMPARE(dup.sections.first().id, QStringLiteral("mine"));
    QCOMPARE(dup.sections.first().items.size(), 1);
    QVERIFY(sp::toolbarCanon().sectionsMax >= sp::desktopToolbarItems().size());
    QString flood;
    for (int i = 0; i < sp::toolbarCanon().sectionsMax; ++i) flood += QStringLiteral("{\"id\":\"s%1\",\"items\":[]},").arg(i);
    const sp::ToolbarLayout late = sp::parseToolbarLayout(QStringLiteral("{\"sections\":[%1{\"id\":\"late\",\"items\":[\"undo\"]}]}").arg(flood));
    for (const auto& s : late.sections) QVERIFY2(s.id != QStringLiteral("late"), "the section past the cap is not read");
  }

  void everyItemHasItsWidgets() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    const auto parts = w.parts.toolbarBuilder.toolbarItemWidgets();
    for (const QString& id : sp::desktopToolbarItems()) {
      QVERIFY2(parts.contains(id), qPrintable(id));
      for (QWidget* p : parts.value(id)) QVERIFY2(p, qPrintable(id + " has a null widget"));
    }
  }

  void aSavedLayoutMovesTheRealWidgetsAndAResetPutsThemBack() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.show();
    const QStringList built = rowShape(w);
    QCOMPARE(built.first(), QStringLiteral("Image"));
    QWidget* undo = w.buttonForAction(w.acts.undo);
    QWidget* chat = w.buttonForAction(w.acts.chat);
    QVERIFY(undo && chat);

    sp::ToolbarLayout l = sp::newToolbarSection(sp::defaultToolbarLayout(), "chat");
    l = sp::moveToolbarSection(l, "settings", 0);
    for (auto& s : l.sections) {
      if (s.id == "zoom") s.hidden = true;
      for (auto& it : s.items) if (it.id == "undo") it.hidden = true;
    }
    stencil::gui::Settings s = w.settings;
    s.toolbarLayout = sp::toolbarLayoutJson(l);
    w.applySettings(s, /*persist=*/false);
    QApplication::processEvents();

    const QStringList shaped = rowShape(w);
    QCOMPARE(shaped.first(), QStringLiteral("Settings"));
    QCOMPARE(shaped.last(), QStringLiteral("New Section"));
    QVERIFY2(!shaped.contains("Zoom"), "an excluded section leaves the row");
    QVERIFY2(!undo->isVisibleTo(&w), "an excluded item is not shown");
    QCOMPARE(sectionOf(chat)->findChild<QLabel*>("sectionLabel")->property("sectionTitle").toString(), QStringLiteral("New Section"));
    QVERIFY2(chat->isVisibleTo(&w), "a moved item stays shown");
    w.acts.chat->trigger();   // still wired where it stands
    QApplication::processEvents();

    s.toolbarLayout.clear();
    w.applySettings(s, /*persist=*/false);
    QApplication::processEvents();
    QCOMPARE(rowShape(w), built);
    QVERIFY(undo->isVisibleTo(&w));
    QCOMPARE(sectionOf(chat)->findChild<QLabel*>("sectionLabel")->property("sectionTitle").toString(), QStringLiteral("Connections & chat"));
  }

  void theEditorRendersTheBoardAndSavesWhatChanged() {
    MainWindow w(nullptr, /*restoreLast=*/false);
    w.resize(1400, 900);
    w.show();
    stencil::gui::ToolbarLookDialog dlg(QString(), &w);
    dlg.show();
    QApplication::processEvents();
    auto* board = dlg.board();
    QCOMPARE(board->findChildren<QFrame*>("tlSection").size(), sp::defaultToolbarLayout().sections.size());
    QCOMPARE(dlg.result(), QString());
    board->toggleItem("undo");
    board->toggleItem("visuals");   // locked: refused
    QApplication::processEvents();
    const sp::ToolbarLayout after = sp::parseToolbarLayout(dlg.result());
    bool undoHidden = false, visualsHidden = false;
    for (const auto& sec : after.sections)
      for (const auto& it : sec.items) {
        if (it.id == "undo") undoHidden = it.hidden;
        if (it.id == "visuals") visualsHidden = it.hidden;
      }
    QVERIFY(undoHidden);
    QVERIFY(!visualsHidden);
    QVERIFY2(dlg.width() > stencil::gui::MODAL_WIDTH, "wide rather than tall when the window allows");
    // Where drops land: the ＋ tile grows a new section, an item's left half goes before it.
    QFrame* plus = nullptr;
    for (QFrame* f : board->findChildren<QFrame*>("tlNew")) if (f->isVisible()) plus = f;
    QVERIFY(plus);
    auto spot = board->spotAt(plus->mapTo(board, plus->rect().center()), "item", "chat");
    QVERIFY(spot && spot->isPlus);
    QCOMPARE(board->layoutFor(*spot, "item", "chat").sections.last().title, QStringLiteral("New Section"));
    const auto shown = [&](const char* id) {
      for (QWidget* b : board->findChildren<QWidget*>("tlItem")) if (b->isVisible() && b->property("tlItemId") == id) return b;
      return static_cast<QWidget*>(nullptr);
    };
    QWidget* redo = shown("redo");
    QWidget* rotateRight = shown("rotateRight");
    QWidget* undoItem = shown("undo");
    QVERIFY(redo && rotateRight && undoItem);
    const auto orderOf = [](const sp::ToolbarLayout& l) {
      QStringList ids;
      for (const auto& sec : l.sections) if (sec.id == "edit") for (const auto& it : sec.items) ids << it.id;
      return ids;
    };
    // On an item's left half: before it.
    spot = board->spotAt(redo->mapTo(board, QPoint(2, redo->height() / 2)), "item", "flip");
    QVERIFY(spot && !spot->isPlus);
    QStringList ids = orderOf(board->layoutFor(*spot, "item", "flip"));
    QCOMPARE(ids.indexOf("flip") + 1, ids.indexOf("redo"));
    // In the gap between two neighbours: there, not at the row's end.
    const QPoint between((rotateRight->mapTo(board, QPoint()).x() + rotateRight->width() + undoItem->mapTo(board, QPoint()).x()) / 2,
                         undoItem->mapTo(board, QPoint(0, undoItem->height() / 2)).y());
    spot = board->spotAt(between, "item", "showPoints");
    QVERIFY(spot);
    ids = orderOf(board->layoutFor(*spot, "item", "showPoints"));
    QCOMPARE(ids.indexOf("showPoints"), ids.indexOf("rotateRight") + 1);
    QCOMPARE(ids.indexOf("undo"), ids.indexOf("showPoints") + 1);
    // A captioned chip's field stands inside its outline, centred, as the browser's does: never on it.
    for (const char* id : {"compare", "lineThickness", "pointSize"}) {
      QWidget* chip = shown(id);
      QVERIFY(chip);
      QWidget* field = chip->findChild<QWidget*>(id == QByteArray("compare") ? "tlSelect" : "tlNumber");
      QVERIFY(field);
      const QRect f = field->geometry();
      QVERIFY2(f.top() >= 3 && chip->height() - f.bottom() - 1 >= 3, qPrintable(QStringLiteral("%1's field clears the outline").arg(id)));
      QVERIFY2(qAbs(f.top() - (chip->height() - f.bottom() - 1)) <= 1, qPrintable(QStringLiteral("%1's field is centred").arg(id)));
      QVERIFY2(chip->width() - f.right() - 1 >= 6, qPrintable(QStringLiteral("%1's field clears the right edge").arg(id)));
    }
    if (qEnvironmentVariableIsSet("STENCIL_TL_GRAB")) dlg.grab().save(qEnvironmentVariable("STENCIL_TL_GRAB"));
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.toolbarLook.gui.moc"
