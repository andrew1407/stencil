#pragma once
// The look a window wears: every value the theme, the skins and the motion settings push for the painters to read, one
// slot a type. Windows share one Look until one of them moves its own (LookRooms.hpp); lookSlot<T>() is the look of the
// window whose code is running, set for the length of an event by LookScope. Browser twin: core/settings/tabLook.js.
#include <QHash>
#include <QObject>
#include <QPointer>

#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

namespace stencil::support {

  class Look {
    // A slot that holds more than values installs it in settle(), once its look is a window's, and drops it in retire().
    template <typename T, typename = void> struct Installs : std::false_type {};
    template <typename T> struct Installs<T, std::void_t<decltype(std::declval<T&>().settle())>> : std::true_type {};

    struct SlotBase {
      virtual ~SlotBase() = default;
      virtual std::unique_ptr<SlotBase> copy() const = 0;
      virtual void settle() {}
      virtual void retire() {}
    };
    template <typename T> struct Slot final : SlotBase {
      T value{};
      std::unique_ptr<SlotBase> copy() const override {
        auto made = std::make_unique<Slot>();
        made->value = value;
        return made;
      }
      void settle() override { if constexpr (Installs<T>::value) value.settle(); }
      void retire() override { if constexpr (Installs<T>::value) value.retire(); }
    };
    static std::size_t next() { static std::size_t n = 0; return n++; }
    template <typename T> static std::size_t indexOf() { static const std::size_t i = next(); return i; }

   public:
    Look() = default;
    Look(const Look& o) { for (const auto& s : o.values) values.push_back(s ? s->copy() : nullptr); }
    Look& operator=(const Look&) = delete;

    template <typename T> T& slot() {
      const std::size_t i = indexOf<T>();
      if (i >= values.size()) values.resize(i + 1);
      if (!values[i]) values[i] = std::make_unique<Slot<T>>();
      return static_cast<Slot<T>&>(*values[i]).value;
    }
    // By index: an install may make a slot of its own.
    void settle() { for (std::size_t i = 0; i < values.size(); ++i) if (values[i]) values[i]->settle(); }
    void retire() { for (std::size_t i = 0; i < values.size(); ++i) if (values[i]) values[i]->retire(); }

   private:
    std::vector<std::unique_ptr<SlotBase>> values;
  };

  // A window and the look it wears; a null window is the look kept while none is open.
  struct LookRoom {
    QPointer<QObject> window;   // a QWidget (lookDress.hpp windowOf); untyped, so a suite of Qt Core alone builds
    std::shared_ptr<Look> look;
    bool isMoved = false;   // given another look by a sync, its own parts still to be dressed in it
  };
  using LookRoomPtr = std::shared_ptr<LookRoom>;

  namespace detail {
    struct LookState {
      LookRoomPtr resting = std::make_shared<LookRoom>(LookRoom{nullptr, std::make_shared<Look>()});   // code no window owns
      LookRoomPtr scoped;                             // the window whose event is running
      std::shared_ptr<Look> latest = resting->look;   // the last look chosen: what the next window opens in
      QHash<const QObject*, LookRoomPtr> rooms;       // the windows, and the parentless popups they put up
      bool isSynced = false;                          // Settings::syncVisuals
      bool isSplit = false;                           // two windows wear different looks
    };
    inline LookState& lookState() { static LookState s; return s; }
  }  // namespace detail

  inline LookRoomPtr currentRoom() { return detail::lookState().scoped ? detail::lookState().scoped : detail::lookState().resting; }
  inline const std::shared_ptr<Look>& currentLook() {
    const detail::LookState& s = detail::lookState();
    return s.scoped ? s.scoped->look : s.resting->look;
  }
  template <typename T> T& lookSlot() { return currentLook()->slot<T>(); }

  // The room of the window `o` belongs to, up its parents across dialogs over dialogs; null for an object of none.
  inline LookRoomPtr roomOf(const QObject* o) {
    const auto& rooms = detail::lookState().rooms;
    for (; o; o = o->parent())
      if (const auto it = rooms.constFind(o); it != rooms.cend()) return *it;
    return nullptr;
  }
  // `w` wears the look in force here: what a walk over every widget of the app may touch.
  inline bool isWornHere(const QObject* w) {
    if (!detail::lookState().isSplit) return true;
    const LookRoomPtr room = roomOf(w);
    return !room || room->look == currentLook();
  }

  // The look of `owner`'s window in force for a scope; `pinned` for an owner of no window (a skin's own filter).
  class LookScope {
   public:
    explicit LookScope(LookRoomPtr room) { enter(std::move(room)); }
    explicit LookScope(const QObject* owner, const std::weak_ptr<Look>& pinned = {}) {
      if (!detail::lookState().isSplit) return;
      LookRoomPtr room = roomOf(owner);
      if (!room) if (auto look = pinned.lock()) room = std::make_shared<LookRoom>(LookRoom{nullptr, std::move(look)});
      enter(std::move(room));
    }
    ~LookScope() { if (isOn) detail::lookState().scoped = std::move(before); }
    LookScope(const LookScope&) = delete;
    LookScope& operator=(const LookScope&) = delete;

   private:
    void enter(LookRoomPtr room) {
      if (!room) return;
      isOn = true;
      before = std::exchange(detail::lookState().scoped, std::move(room));
    }
    LookRoomPtr before;
    bool isOn = false;
  };

}  // namespace stencil::support
