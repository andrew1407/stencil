#pragma once
// Which window wears which look. A window opens in the look last chosen, shared with whoever wears it; the first change
// made in it while another shares it gives it a copy of its own (own); with Settings::syncVisuals on nothing is copied and
// uniteAll puts every window back in one. Browser twin: core/settings/tabLook.js, a tab's own look over the last chosen.
#include "Look.hpp"
#include "lookDress.hpp"

namespace stencil::support {

  struct LookRooms {
    static bool isSplit() { return detail::lookState().isSplit; }
    static bool isSynced() { return detail::lookState().isSynced; }
    static void setSynced(bool on) { detail::lookState().isSynced = on; }
    static bool isShared(const QObject* a, const QObject* b) {
      const LookRoomPtr x = roomOf(a), y = roomOf(b);
      return x && y && x->look == y->look;
    }

    static void enter(QWidget* window) {
      detail::LookState& s = detail::lookState();
      const LookRoomPtr room = std::make_shared<LookRoom>(LookRoom{window, s.latest});
      const bool isFirst = detail::windowRooms().isEmpty();
      s.rooms.insert(window, room);
      if (isFirst) s.resting = room;
      QObject::connect(window, &QObject::destroyed, [window] { leave(window); });
      count();
      if (!s.isSplit) return;
      const LookScope scope(room);
      dressFonts();
      dressStyles();
    }

    // The window whose code runs when no event says: the one the user is in.
    static void rest(const LookRoomPtr& room) { if (room && room->window) detail::lookState().resting = room; }

    // `who`'s window in a look only it wears, a copy of the one it shared; false when it shares none, or all are synced.
    // `isPrivate`: a window that stores nothing (incognito) also keeps off the look the next window opens in.
    static bool own(const QObject* who, bool isPrivate = false) {
      detail::LookState& s = detail::lookState();
      const LookRoomPtr room = roomOf(who);
      if (!room || s.isSynced) return false;
      bool isHeld = isPrivate && room->look == s.latest;
      for (const LookRoomPtr& r : detail::windowRooms()) isHeld = isHeld || (r != room && r->look == room->look);
      if (!isHeld) return false;
      room->look = std::make_shared<Look>(*room->look);
      s.resting = room;
      count();
      const LookScope scope(room);
      room->look->settle();
      return true;
    }

    // `window`'s look is the last one chosen.
    static void choose(const QObject* window) { if (const LookRoomPtr room = roomOf(window)) detail::lookState().latest = room->look; }

    // Every window in `source`'s look; each one that changed is marked, for its own parts to be dressed (takeMoved).
    static void uniteAll(const QObject* source) {
      detail::LookState& s = detail::lookState();
      const LookRoomPtr from = roomOf(source);
      if (!from) return;
      s.latest = from->look;
      if (!s.isSplit) return;
      const QList<LookRoomPtr> all = detail::windowRooms();
      for (const LookRoomPtr& r : all) {   // while each still wears it: a filter undoes what it did to its windows' widgets
        if (r->look == from->look) continue;
        const LookScope scope(r);
        r->look->retire();
      }
      for (const LookRoomPtr& r : all)
        if (r->look != from->look) { r->look = from->look; r->isMoved = true; }
      count();
      const LookScope scope(from);
      from->look->settle();
      dressStyles();
      dressFonts();
      dressSheets();
    }
    static bool takeMoved(const QObject* window) {
      const LookRoomPtr room = roomOf(window);
      return room && std::exchange(room->isMoved, false);
    }

    // A parentless popup belongs to the window that shows it, anew each time: the app's one tooltip serves them all.
    static void adopt(QWidget* popup, const LookRoomPtr& room) {
      auto& rooms = detail::lookState().rooms;
      if (!room || !room->window) return;
      if (!rooms.contains(popup)) QObject::connect(popup, &QObject::destroyed, [popup] { detail::lookState().rooms.remove(popup); });
      rooms.insert(popup, room);
    }

   private:
    static void leave(const QObject* window) {
      detail::LookState& s = detail::lookState();
      const LookRoomPtr gone = s.rooms.take(window);
      if (!gone) return;
      for (auto it = s.rooms.begin(); it != s.rooms.end();) it = *it == gone ? s.rooms.erase(it) : std::next(it);
      const QList<LookRoomPtr> left = detail::windowRooms();
      bool isWorn = gone->look == s.latest;
      for (const LookRoomPtr& r : left) isWorn = isWorn || r->look == gone->look;
      if (!isWorn) {
        const LookScope scope(gone);   // its filters undo what they did to its own widgets, no sibling's
        gone->look->retire();
      }
      if (left.isEmpty()) s.resting = std::make_shared<LookRoom>(LookRoom{nullptr, s.latest});
      else if (s.resting == gone) s.resting = left.first();
      count();
      if (!left.isEmpty()) redress(left.first());
    }
    // A window gone may leave the others in one look, which goes back on the application.
    static void redress(const LookRoomPtr& room) {
      if (!qApp || QCoreApplication::closingDown()) return;
      const detail::DressState& worn = detail::dressState();
      const LookScope scope(room);
      if (worn.stylesApart) dressStyles();
      if (worn.fontsApart) dressFonts();
      if (worn.sheetsApart) dressSheets();
    }
    static void count() {
      const QList<LookRoomPtr> all = detail::windowRooms();
      bool apart = false;
      for (const LookRoomPtr& r : all) apart = apart || r->look != all.first()->look;
      detail::lookState().isSplit = apart;
    }
  };

}  // namespace stencil::support
