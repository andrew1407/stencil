#pragma once
// The grounds a skin's moving sky repaints (creed's sea, playstencil's wave, feelstencil's light): the editor's ground
// and the app window, each joined as it paints its sky and stepped on the one frame clock while shown and motion runs.
// The skin says when a beat is due and what of a ground it repaints. No browser twin: a canvas's own rAF loop is this.
#include "FramePulse.hpp"
#include "../motionPrefs.hpp"

#include <QEvent>
#include <QHash>
#include <QMainWindow>
#include <QRegion>
#include <QVector>

#include <algorithm>
#include <functional>
#include <vector>

namespace stencil::support {

  // The app window: its gap beside the chat is the page's sky too (ground.css body), not the flat page colour.
  inline bool isSkyShell(const QWidget* w) { return w->isWindow() && qobject_cast<const QMainWindow*>(w); }
  // The sky spans the window, as the browser's fixed body: the ground and the shell draw one, seamless at the gap.
  inline QRect skyArea(const QWidget* w) { return QRect(w->mapFrom(w->window(), QPoint(0, 0)), w->window()->size()); }
  // The shell's own sky shows only between its children: `within` less every shown one.
  inline QRegion shellGaps(const QWidget* shell, QRegion within) {
    for (const QWidget* c : shell->findChildren<QWidget*>(Qt::FindDirectChildrenOnly))
      if (c->isVisible() && !c->isWindow()) within -= c->geometry();
    return within;
  }

  // A skin's moving ground on the frame clock. It beats beside every other motion: standing aside for them froze the sea
  // behind each tooltip, toast, modal and wipe (user report).
  class GroundBeat {
   public:
    struct Hooks {
      std::function<bool()> isDue;                // this beat repaints: the skin's own frame rate
      std::function<QRegion(QWidget*)> dirtyOf;   // what it repaints of a ground, in the ground's coordinates
      std::function<void()> stopped = {};         // the last ground gone, or motion reduced
    };
    GroundBeat(QObject* owner, Hooks hooks)
        : hooks(std::move(hooks)), ticker(new FrameTicker(owner, [this] { tick(); })), waker(new Waker(owner, ticker)) {
      beats().push_back(this);
    }
    ~GroundBeat() {
      ticker->stop();
      beats().erase(std::remove(beats().begin(), beats().end(), this), beats().end());
    }
    GroundBeat(const GroundBeat&) = delete;
    GroundBeat& operator=(const GroundBeat&) = delete;

    // A ground that painted its sky joins the beat, the first GROUNDS_KEPT of them.
    void track(QWidget* ground) {
      drop([](const QPointer<QWidget>& g) { return !g; });
      if (!grounds.contains(ground) && grounds.size() < GROUNDS_KEPT) grounds.push_back(ground);
      ticker->start();
    }
    // The look in force moves its ground: its frames hold a beat from the look's apply to its removal, before any ground
    // paints. A theme wipe then shows the new look live through its hole, never a still photograph of it.
    static bool isInForce() { return !beats().empty() && !motionReduced(); }
    // A theme wipe over a window shows the sky only through its hole (window coords): the rest is its photograph.
    static void reveal(const QWidget* window, const QRegion& hole) { reveals()[window] = hole; }
    static void unveil(const QWidget* window) { reveals().remove(window); }
    int count() const { return int(grounds.size()); }
    bool isMoving() const { return ticker->isActive(); }

   private:
    static constexpr int GROUNDS_KEPT = 8;
    static std::vector<GroundBeat*>& beats() {   // every live one, for isInForce
      static std::vector<GroundBeat*> all;
      return all;
    }
    static QHash<const QWidget*, QRegion>& reveals() {
      static QHash<const QWidget*, QRegion> all;
      return all;
    }

    // A window back from the Dock restarts the clock: its store is only flushed, so no paint rejoins its ground.
    class Waker : public QObject {
     public:
      Waker(QObject* owner, FrameTicker* ticker) : QObject(owner), ticker(ticker) {}

     protected:
      bool eventFilter(QObject* o, QEvent* e) override {
        if (e->type() != QEvent::WindowStateChange || static_cast<QWidget*>(o)->isMinimized()) return false;
        o->removeEventFilter(this);
        ticker->start();
        return false;
      }

     private:
      FrameTicker* ticker;
    };

    template <typename Gone> void drop(Gone gone) { grounds.erase(std::remove_if(grounds.begin(), grounds.end(), gone), grounds.end()); }
    void tick() {
      drop([](const QPointer<QWidget>& g) { return !g || !g->isVisible(); });
      if (grounds.isEmpty() || motionReduced()) {
        ticker->stop();
        grounds.clear();
        if (hooks.stopped) hooks.stopped();
        return;
      }
      // Every window minimised: the clock rests, the grounds kept for the window that comes back.
      if (std::all_of(grounds.cbegin(), grounds.cend(), [](const QPointer<QWidget>& g) { return g->window()->isMinimized(); })) {
        ticker->stop();
        for (const QPointer<QWidget>& g : grounds) g->window()->installEventFilter(waker);
        return;
      }
      if (!hooks.isDue()) return;
      for (const QPointer<QWidget>& g : grounds) {
        if (g->window()->isMinimized()) continue;
        QRegion dirty = hooks.dirtyOf(g);
        const auto veiled = reveals().constFind(g->window());
        if (veiled != reveals().cend()) dirty &= veiled->translated(g->mapFrom(g->window(), QPoint(0, 0)));
        if (!dirty.isEmpty()) g->update(dirty);
      }
    }

    Hooks hooks;
    QVector<QPointer<QWidget>> grounds;
    FrameTicker* ticker;   // the owner's child: it goes with the filter
    Waker* waker;          // the owner's child too
  };

}  // namespace stencil::support
