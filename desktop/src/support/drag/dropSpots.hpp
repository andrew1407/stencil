#pragma once
// A drag whose drop targets are listed as it starts: each glows while it lasts, the one under the pointer
// brighter; hovered, it shows what a drop would do and leaving takes that back exactly; released on it, it
// applies once. The colour and the size drags run on it. Browser twin: browser/js/ui/drag/value/session.js.
#include "iconDrag.hpp"
#include <QList>
#include <QPointer>
#include <functional>
#include <optional>

namespace stencil::support {

  struct DropSpot {
    QPointer<QWidget> glow;             // what lights; a mouse-transparent zone is hit by its rect alone
    std::function<void()> show, hide;   // the hover preview and its exact undo
    std::function<void()> apply;        // the drop, run after the preview went
    bool transient = false;             // a zone made for this drag, deleted as it ends
  };

  // A mouse-transparent stand-in over part of `parent` (a table cell, a header section): what glows there.
  QWidget* dropZone(QWidget* parent, const QRect& rect);

  // Whether `global` is over `glow`: its own rect, and the widget there it or inside it (its parent's, for a zone).
  bool overSpot(const QWidget* glow, const QPoint& global);

  // Whether `glow` can take a drop now: shown, on screen, and in the source's window while a modal is up.
  bool spotReachable(const QWidget* glow, const QWidget* from);

  // One drag's lit spots: the first under the pointer is the one hovered, and the spot left takes its preview
  // back before the next shows its own, as both may paint the canvas.
  struct SpotHover {
    QList<DropSpot> lit;
    int over = -1;
    int at(const QPoint& global) const;
    void hover(int now);
    void clear();   // unhovered, every spot unlit, the transient zones deleted
  };

  // The `spots` that can take a drop now (spotReachable from `from`); the transient zones of the rest are deleted.
  QList<DropSpot> reachableSpots(const QList<DropSpot>& spots, const QWidget* from);

  struct SpotLift {
    QList<DropSpot> spots;     // checked in order: the first under the pointer is the one hovered
    QWidget* chip = nullptr;   // rides beside the pointer, deleted with the drag
  };

  // The hooks of such a drag from `owner`; `lift` answers what the press took hold of, nullopt refusing it.
  IconDragHooks spotDragHooks(QWidget* owner, std::function<std::optional<SpotLift>()> lift);

  // A value's chip ("4 px", "Dashed") on the field colour, as the browser's value chip; `name` its object name.
  QWidget* valueChip(QWidget* window, const QString& text, const QString& name);

  // A chip riding the pointer wears an icon ghost's look (browser look/ghost.js lookGhost): the mode's shards bursting
  // and trailing in a particle mode, a pulsing neon rim in Neon, nothing more otherwise; it goes with the chip.
  void wearGhostLook(QWidget* chip);

  // A chip held CHIP_OFFSET_PX right of and below the pointer, so the target under it stays seen.
  void followPointer(QWidget* chip, const QPoint& global);

}  // namespace stencil::support
