#pragma once
// The grounds a skin's moving sky repaints (creed's sea, playstencil's wave, feelstencil's light): the editor's ground
// and the app window, each joined as it paints its sky and stepped on the one frame clock while shown and motion runs.
// The skin says when a beat is due and what of a ground it repaints. No browser twin: a canvas's own rAF loop is this.
#include "FramePulse.hpp"
#include "../motionPrefs.hpp"

#include <QMainWindow>
#include <QRegion>
#include <QVector>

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

  class GroundBeat {
   public:
    struct Hooks {
      std::function<bool()> isDue;                // this beat repaints: the skin's own frame rate
      std::function<QRegion(QWidget*)> dirtyOf;   // what it repaints of a ground, in the ground's coordinates
      std::function<void()> stopped = {};         // the last ground gone, or motion reduced
    };
    GroundBeat(QObject* owner, Hooks hooks) : hooks(std::move(hooks)), ticker(new FrameTicker(owner, [this] { tick(); })) {}
    ~GroundBeat() { ticker->stop(); }
    GroundBeat(const GroundBeat&) = delete;
    GroundBeat& operator=(const GroundBeat&) = delete;

    // A ground that painted its sky joins the beat, the first GROUNDS_KEPT of them.
    void track(QWidget* ground) {
      drop([](const QPointer<QWidget>& g) { return !g; });
      if (!grounds.contains(ground) && grounds.size() < GROUNDS_KEPT) grounds.push_back(ground);
      ticker->start();
    }
    int count() const { return int(grounds.size()); }
    bool isMoving() const { return ticker->isActive(); }

   private:
    static constexpr int GROUNDS_KEPT = 8;

    template <typename Gone> void drop(Gone gone) { grounds.erase(std::remove_if(grounds.begin(), grounds.end(), gone), grounds.end()); }
    void tick() {
      drop([](const QPointer<QWidget>& g) { return !g || !g->isVisible(); });
      if (grounds.isEmpty() || motionReduced()) {
        ticker->stop();
        grounds.clear();
        if (hooks.stopped) hooks.stopped();
        return;
      }
      if (!hooks.isDue()) return;
      for (const QPointer<QWidget>& g : grounds) {
        if (g->window()->isMinimized()) continue;
        const QRegion dirty = hooks.dirtyOf(g);
        if (!dirty.isEmpty()) g->update(dirty);
      }
    }

    Hooks hooks;
    QVector<QPointer<QWidget>> grounds;
    FrameTicker* ticker;   // the owner's child: it goes with the filter
  };

}  // namespace stencil::support
