// The fullscreen toggle's click / double-click / right-click / hold, its menu of both kinds, and the
// action texts and tooltip that follow the live kind (browser ui/fullscreen/button.js).
#include "FullscreenMode.hpp"
#include "WindowActions.hpp"
#include "PaintedTheme.hpp"
#include "iconSet.hpp"
#include "menuReveal.hpp"
#include "menuRowPolish.hpp"
#include "uiTimings.hpp"
#include "toolbarMetrics.hpp"

#include <QAction>
#include <QKeySequence>
#include <QMainWindow>
#include <QMenu>
#include <QMouseEvent>
#include <QPointer>
#include <QTimer>
#include <QToolButton>

namespace stencil::gui {

  namespace {
    QString comboOf(const QAction* a) {
      return a && !a->shortcut().isEmpty() ? a->shortcut().toString(QKeySequence::NativeText) : QString();
    }

    // Clicks are counted on release, so a press can still become a hold; the press itself is
    // swallowed, or the button would trigger its action at once.
    class FullscreenButtonFilter : public QObject {
     public:
      FullscreenButtonFilter(QToolButton* btn, FullscreenMode& view) : QObject(btn), btn(btn), view(view) {
        click.setSingleShot(true);
        click.setInterval(support::uiTimings().doubleClickMs);
        hold.setSingleShot(true);
        hold.setInterval(support::uiTimings().longPressMs);
        QObject::connect(&click, &QTimer::timeout, this, [this] { this->view.fullscreenButtonClick(false); });
        QObject::connect(&hold, &QTimer::timeout, this, [this] {
          swallow = true;
          click.stop();
          this->view.popupFullscreenMenu(this->btn, /*held=*/true);
        });
      }

     protected:
      bool eventFilter(QObject* obj, QEvent* e) override {
        if (obj != btn) return false;
        const auto mouse = [e] { return static_cast<QMouseEvent*>(e); };
        switch (e->type()) {
          case QEvent::MouseButtonPress:
          case QEvent::MouseButtonDblClick:
            if (mouse()->button() != Qt::LeftButton) return false;
            if (!btn->isEnabled()) return true;
            press = mouse()->position().toPoint();
            swallow = false;
            hold.start();
            return true;
          case QEvent::MouseMove:
            if (hold.isActive() && (mouse()->position().toPoint() - press).manhattanLength() > support::uiTimings().pressSlopPx)
              hold.stop();
            return false;
          case QEvent::MouseButtonRelease:
            if (mouse()->button() != Qt::LeftButton) return false;
            hold.stop();
            if (swallow || !btn->rect().contains(mouse()->position().toPoint())) { swallow = false; return true; }
            if (click.isActive()) { click.stop(); view.fullscreenButtonClick(true); } else click.start();
            return true;
          case QEvent::ContextMenu:
            click.stop();
            hold.stop();
            view.popupFullscreenMenu(btn, /*held=*/false);
            return true;
          case QEvent::Enter:
            view.syncFullscreenTip();   // a rebound combo shows at once
            return false;
          default:
            return false;
        }
      }

     private:
      QToolButton* btn;
      FullscreenMode& view;
      QTimer click, hold;
      QPoint press;
      bool swallow = false;
    };
    // A list the hold opened answers that press's release: the row under it is chosen, anywhere else
    // closes (Qt would leave it open for a release that never pressed inside it).
    constexpr char HELD_PROPERTY[] = "fsHeldOpen";
    class HeldReleaseFilter : public QObject {
     public:
      explicit HeldReleaseFilter(QMenu* menu) : QObject(menu), menu(menu) {}

     protected:
      bool eventFilter(QObject* obj, QEvent* e) override {
        if (obj != menu || e->type() != QEvent::MouseButtonRelease || !menu->property(HELD_PROPERTY).toBool()) return false;
        menu->setProperty(HELD_PROPERTY, false);
        QAction* a = menu->actionAt(static_cast<QMouseEvent*>(e)->position().toPoint());
        menu->hide();
        if (a && a->isEnabled() && !a->isSeparator()) a->trigger();
        return true;
      }

     private:
      QMenu* menu;
    };
  }  // namespace

  void FullscreenMode::wireFullscreenButton() {
    syncFullscreenTip();
    for (QToolButton* b : hooks.window->findChildren<QToolButton*>())
      if (b->defaultAction() == hooks.acts->fullscreen) b->installEventFilter(new FullscreenButtonFilter(b, *this));
  }

  // While on, either gesture only leaves.
  void FullscreenMode::fullscreenButtonClick(bool inWindow) {
    if (state.active) toggleFullscreen();
    else toggleFullscreenKind(inWindow);
  }

  void FullscreenMode::popupFullscreenMenu(QToolButton* btn, bool held) {
    if (!fsMenu) {
      fsMenu = new QMenu(hooks.window);
      support::wireMenuRowPolish(fsMenu, hooks.window, /*compact=*/true);
      support::revealMenuFrom(*fsMenu, btn);
      fsMenu->installEventFilter(new HeldReleaseFilter(fsMenu));
    }
    fsMenu->setProperty(HELD_PROPERTY, held);
    fsMenu->clear();
    addFullscreenKindRows(*fsMenu, TOOL_ICON);
    fsMenu->popup(btn->mapToGlobal(QPoint(0, btn->height())));
  }

  // Each kind's row, resting and live: the glyph and the word (browser fullscreen/button.js ROWS).
  struct FullscreenRow { const char* glyph; const char* label; };
  static constexpr FullscreenRow FULLSCREEN_ROWS[2][2] = {
      {{"monitor", "Full Screen"}, {"minimize", "Exit Full Screen"}},
      {{"maximize", "Fullscreen in Window"}, {"minimize", "Exit Fullscreen in Window"}}};

  void FullscreenMode::addFullscreenKindRows(QMenu& menu, int iconPx) {
    QMainWindow& w = *hooks.window;
    WindowActions& acts = *hooks.acts;
    for (const bool inWindow : {false, true}) {
      const bool live = state.active && state.inWindow == inWindow;
      const FullscreenRow& row = FULLSCREEN_ROWS[inWindow ? 1 : 0][live ? 1 : 0];
      const QString label = QString::fromLatin1(row.label);
      const QString combo = comboOf(inWindow ? acts.fullscreenWindow : acts.fullscreen);
      QAction* a = menu.addAction(themedIcon(QString::fromLatin1(row.glyph), hooks.painted->iconColor, iconPx),
                                  combo.isEmpty() ? label : label + QLatin1Char('\t') + combo);
      // A turn later: the menu that holds the row is closing, and the switch re-lays the window.
      QObject::connect(a, &QAction::triggered, &w, [this, inWindow] {
        QTimer::singleShot(0, hooks.window, [this, inWindow] { toggleFullscreenKind(inWindow); });
      });
    }
  }

  // Every Enter of the button asks; nothing is rewritten while the kind and the chords stand.
  void FullscreenMode::syncFullscreenTip() {
    WindowActions& acts = *hooks.acts;
    if (!acts.fullscreen || !acts.fullscreenWindow) return;
    const bool screen = state.active && !state.inWindow, window = state.active && state.inWindow;
    const QString synced = QStringLiteral("%1|%2|%3|%4").arg(screen).arg(window)
                               .arg(comboOf(acts.fullscreen), comboOf(acts.fullscreenWindow));
    if (acts.fullscreenWindow->property("tipSynced").toString() == synced) return;
    acts.fullscreenWindow->setProperty("tipSynced", synced);
    acts.fullscreen->setText(screen ? QStringLiteral("Exit Full Screen") : QStringLiteral("Full Screen"));
    acts.fullscreenWindow->setText(window ? QStringLiteral("Exit Fullscreen in Window") : QStringLiteral("Fullscreen in Window"));
    const QString glyph = window ? QStringLiteral("minimize") : QStringLiteral("monitor");
    hooks.painted->iconNames.insert(acts.fullscreenWindow, glyph);
    acts.fullscreenWindow->setIcon(themedIcon(glyph, hooks.painted->iconColor, TOOL_ICON));
    const QString win = comboOf(acts.fullscreenWindow);
    const QString dbl = state.active ? QString()
        : QStringLiteral("\nDouble-click — in the window%1").arg(win.isEmpty() ? QString() : QStringLiteral(", ") + win);
    hooks.setActionTip(acts.fullscreen, (state.active ? QStringLiteral("Exit fullscreen") : QStringLiteral("Full screen"))
                                          + dbl + QStringLiteral("\nRight-click or hold — both kinds"));
    hooks.setActionTip(acts.fullscreenWindow, window ? QStringLiteral("Exit fullscreen in window")
                                                   : QStringLiteral("Fullscreen in the window"));
  }

}  // namespace stencil::gui
