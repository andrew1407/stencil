// The top menu editor's clips under usecases/docs/desktop/img, each saved so the toolbar takes it: a new section
// renamed, sections and icons reordered, titles coloured through the picker, icons and sections left out and brought
// back, sections emptied away and Reset All. Driven through the window as the toolbarLook suites drive it.
// Browser twin: usecases/capture-runner/browser/toolbarLook/clips.mjs.
#include "picker.hpp"

#include "CanvasWidget.hpp"
#include "toolbarLook/ToolbarLookBoard.hpp"
#include "toolbarLook/ToolbarLookDialog.hpp"

#include <QColorDialog>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QTest>
#include <QWindow>

using namespace stencil::gui;

namespace {
  constexpr int GLIDE = 8;   // frames for the pointer to travel between two controls

  // `fn` runs from inside the loop of the first modal `isIt` accepts; the poll is the caller's to drop after.
  QPointer<QTimer> whenModal(const std::function<bool(QWidget*)>& isIt, const std::function<void(QWidget*)>& fn) {
    auto* poll = new QTimer(qApp);
    poll->setInterval(20);
    QObject::connect(poll, &QTimer::timeout, poll, [poll, isIt, fn] {
      QWidget* m = QApplication::activeModalWidget();
      if (!m || !m->isVisible() || !isIt(m)) return;
      poll->stop();
      poll->deleteLater();
      fn(m);
    });
    poll->start();
    return poll;
  }
  void drop(QPointer<QTimer> poll) { if (poll) poll->deleteLater(); }
  QPoint mid(const QWidget* w) { return w->mapToGlobal(w->rect().center()); }

  struct Editor {
    Strip& strip;
    QDialog* dlg;
    ToolbarLookBoard* board;
    QPoint at;   // where the drawn pointer stands (global)
    QWidget* find(const char* name, const char* key, const QString& id) const {
      for (QWidget* x : board->findChildren<QWidget*>(name)) if (x->isVisibleTo(board) && x->property(key) == id) return x;
      return nullptr;
    }
    QWidget* item(const QString& id) const { return find("tlItem", "tlItemId", id); }
    QWidget* section(const QString& id) const { return find("tlSection", "tlSectionId", id); }
    template <class T> T* part(const QString& sectionId, const char* name) const {
      QWidget* sec = section(sectionId);
      return sec ? sec->findChild<T*>(QLatin1String(name)) : nullptr;
    }
    void glide(const QPoint& to) {
      const QPoint from = at;
      for (int i = 1; i <= GLIDE; ++i) {
        const double t = double(i) / GLIDE, ease = t * t * (3 - 2 * t);
        strip.point(at = from + (to - from) * ease);
        strip.frame();
      }
    }
    // A click through the window, as the platform delivers it: a mouse-transparent caption passes it to its section.
    void click(QWidget* on, bool isDouble = false) {
      if (!on) return;
      glide(mid(on));
      strip.press(at);
      QWindow* win = on->window()->windowHandle();
      const QPoint local = on->mapTo(on->window(), on->rect().center());
      if (isDouble) QTest::mouseDClick(win, Qt::LeftButton, {}, local);
      else QTest::mouseClick(win, Qt::LeftButton, {}, local);
      pumpFor(150);
      strip.frame(DWELL / 2);
    }
    // Pressed on `src` at `grip`, past the start distance, carried to where `to()` says (it is aimed again as the gap reflows).
    void drag(QWidget* src, const QPoint& grip, const std::function<QPoint()>& to) {
      if (!src) return;
      glide(src->mapToGlobal(grip));
      strip.press(at);
      QTest::mousePress(src, Qt::LeftButton, {}, grip);
      QTest::mouseMove(src, grip + QPoint(12, 12));
      strip.grabbing(true);
      strip.frame(2);
      const QPoint from = src->mapToGlobal(grip + QPoint(12, 12));
      for (int i = 1; i <= GLIDE * 2; ++i) {
        const double t = double(i) / (GLIDE * 2), ease = t * t * (3 - 2 * t);
        at = from + (to() - from) * ease;
        strip.point(at);
        QTest::mouseMove(board, board->mapFromGlobal(at));
        strip.frame();
      }
      QTest::mouseMove(board, board->mapFromGlobal(at = to()));
      pumpFor(200);
      strip.frame(DWELL / 2);
      strip.grabbing(false);
      QTest::mouseRelease(board, Qt::LeftButton, {}, board->mapFromGlobal(at));
      pumpFor(300);
      strip.frame(DWELL / 2);
    }
    void drag(QWidget* src, const QString& ontoItem) {
      drag(src, src ? src->rect().center() : QPoint(), [this, ontoItem] { return mid(item(ontoItem)); });
    }
    // A section is held by its free corner: a press on an icon would carry the icon.
    void dragSection(const QString& id, const QString& onto) {
      QWidget* sec = section(id);
      drag(sec, sec ? QPoint(sec->width() - 4, sec->height() - 4) : QPoint(), [this, onto] { return mid(section(onto)); });
    }
    // The palette opens the app's picker, each colour dragged in on it (picker.hpp), the caption inked live under it; OK keeps the last.
    void color(const QString& id, const QStringList& tries) {
      QPointer<QTimer> poll = whenModal([](QWidget* m) { return qobject_cast<QColorDialog*>(m); }, [this, tries](QWidget* m) {
        pumpFor(300);
        strip.frame(DWELL / 2);
        topMenuPicker::pick(strip, at, static_cast<QColorDialog*>(m), tries, [this](const QPoint& to) { glide(to); });
      });
      click(part<QWidget>(id, "tlColor"));
      waitUntil([&] { return !QApplication::activeModalWidget() || QApplication::activeModalWidget() == dlg; }, 8000);
      drop(poll);
      pumpFor(300);
      strip.frame(DWELL / 2);
    }
    // Reset All asks first; its Reset is pressed from inside the question's own loop.
    void resetAll() {
      QPointer<QTimer> poll = whenModal([](QWidget* m) { return m->objectName() == QLatin1String("stencilConfirmModal"); }, [this](QWidget* m) {
        pumpFor(300);
        strip.frame(DWELL / 2);
        for (QPushButton* b : m->findChildren<QPushButton*>())
          if (b->text() == QStringLiteral("Reset")) { click(b); return; }
        static_cast<QDialog*>(m)->reject();
      });
      click(dlg->findChild<QPushButton*>(QStringLiteral("toolbarLookReset")));
      drop(poll);
      strip.frame(DWELL / 2);
    }
  };

  // What the clips need of the window: its editor's action, a resting place on the canvas, and a way back to the default menu.
  struct Host { QWidget* win; QAction* open; QPoint rest; std::function<void()> defaultMenu; };
  // The editor opened from its action, `body` worked on it from inside its loop, Save pressed; the toolbar then held.
  void session(const Host& host, Strip& strip, const std::function<void(Editor&)>& body) {
    QPoint rest = host.rest;
    QPointer<QTimer> poll = whenModal([](QWidget* m) { return qobject_cast<ToolbarLookDialog*>(m); }, [&](QWidget* m) {
      auto* dlg = static_cast<ToolbarLookDialog*>(m);
      pumpFor(400);
      Editor ed{strip, dlg, dlg->board(), rest};
      strip.point(rest);
      strip.frame(DWELL / 2);
      body(ed);
      ed.click(dlg->findChild<QPushButton*>(QStringLiteral("toolbarLookSave")));
      rest = ed.at;
    });
    host.open->trigger();
    drop(poll);
    pumpFor(400);
    clearToasts(host.win);
    strip.frame(DWELL / 2);
    Editor{strip, nullptr, nullptr, rest}.glide(host.rest);
    strip.frame(DWELL * 2);
  }

  void filmed(const Host& host, const char* name, const std::function<void(Strip&)>& body) {
    host.defaultMenu();
    Strip strip(host.win, QLatin1String(name));
    body(strip);
    host.defaultMenu();
    std::printf("  %s/ (frames)\n", name);
  }
}  // namespace

void MainWindowGuiTest::topMenuShots(MainWindow& win, const ShotSet& shots) {
  if (!shots.hasAny({"top-menu-new", "top-menu-reorder", "top-menu-color", "top-menu-hide", "top-menu-remove"})) return;
  useProject(win, "cat", "Cat sketch", subject());
  win.findChild<CanvasWidget*>()->setLines(catLines());
  fit(win);
  const Host host{&win, win.acts.toolbarLook, inCanvas(win.scroll, 0.5, 0.6), [&win] {
    Settings s = win.settings;
    s.toolbarLayout.clear();
    win.applySettings(s, false);
    pumpFor(300);
  }};
  if (shots.has("top-menu-new"))
    filmed(host, "top-menu-new", [&](Strip& strip) { session(host, strip, [](Editor& ed) {
      QWidget* chat = ed.item("chat");
      ed.drag(chat, chat ? chat->rect().center() : QPoint(), [&ed] { return mid(ed.board->findChild<QFrame*>("tlNew")); });
      ed.drag(ed.item("console"), QStringLiteral("chat"));
      const QString fresh = ed.board->layoutData().sections.last().id;
      ed.click(ed.part<QWidget>(fresh, "tlRename"));
      if (auto* field = ed.board->findChild<QLineEdit*>("tlRenameField")) {
        field->selectAll();
        for (const QChar c : QStringLiteral("Talk & tools")) { QTest::keyClick(field, c.toLatin1()); ed.strip.frame(); }
        QTest::keyClick(field, Qt::Key_Return);
      }
      pumpFor(300);
      ed.strip.frame(DWELL / 2);
    }); });
  if (shots.has("top-menu-reorder"))
    filmed(host, "top-menu-reorder", [&](Strip& strip) { session(host, strip, [](Editor& ed) {
      ed.dragSection(QStringLiteral("draw"), QStringLiteral("image"));
      ed.drag(ed.item("redo"), QStringLiteral("undo"));
      ed.drag(ed.item("showLines"), QStringLiteral("lineStyle"));
    }); });
  if (shots.has("top-menu-color"))
    filmed(host, "top-menu-color", [&](Strip& strip) { session(host, strip, [](Editor& ed) {
      ed.color(QStringLiteral("image"), {QStringLiteral("#fbbf24"), QStringLiteral("#f97316")});
      ed.color(QStringLiteral("line"), {QStringLiteral("#f472b6")});
      ed.click(ed.part<QWidget>(QStringLiteral("line"), "tlColorReset"));
      ed.color(QStringLiteral("edit"), {QStringLiteral("#4ade80")});
    }); });
  if (shots.has("top-menu-hide"))
    filmed(host, "top-menu-hide", [&](Strip& strip) { session(host, strip, [](Editor& ed) {
      for (const char* id : {"shareImage", "openIn", "copyProject"}) ed.click(ed.item(id));
      for (const char* id : {"meta", "formula"}) ed.click(ed.part<QWidget>(id, "tlSectionTitle"));
      ed.click(ed.part<QWidget>(QStringLiteral("image"), "tlSectionTitle"), true);
      ed.click(ed.item("openIn"));
    }); });
  if (shots.has("top-menu-remove"))
    filmed(host, "top-menu-remove", [&](Strip& strip) {
      session(host, strip, [](Editor& ed) {
        ed.drag(ed.item("zoom"), QStringLiteral("clearLines"));
        ed.drag(ed.item("formula"), QStringLiteral("units"));
      });
      session(host, strip, [](Editor& ed) { ed.resetAll(); });
    });
}
