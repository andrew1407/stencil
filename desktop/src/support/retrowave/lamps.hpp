#pragma once
// The retrowave lamps (browser js/ui/retrowave/lamps.js): about once a second a tube on screen, picked at random,
// flickers like a tired lamp along one of tokens.css's three curves of --rw-on; at most MAX_LIT at once, frames taking
// FRAME_SHARE of the picks, only a modal window's own while one is open, none under still motion, a hidden window or
// an app in the background.
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVector>
#include <QWidget>

#include <functional>
#include <random>

namespace stencil::support {

  class FrameTicker;

  inline constexpr int RW_FLICKER_MS[2] = {350, 900};   // one flicker's length, ms
  inline constexpr int RW_WAIT_MS[2] = {850, 1150};     // ms between two flickers starting
  inline constexpr int RW_MAX_LIT = 3;
  inline constexpr double RW_FRAME_SHARE = 0.4;
  inline constexpr int RW_CURVES = 3;                   // rwFlicker, rwFlickerFade, rwFlickerStutter
  inline constexpr int RW_PICK_TRIES = 6;

  // --rw-on along curve `which` at `t` (0–1 of the flicker), each keyframe span eased in-out as CSS's ease-in-out.
  double rwFlickerOn(int which, double t);
  // The index a pick lands on in a pool whose entries say whether each is a frame, or -1 for an empty pool:
  // `share` (0–1) under RW_FRAME_SHARE takes the frames while any, `at` (0–1) is where in the chosen set.
  int rwPickLamp(const QVector<bool>& isFrame, double share, double at);

  class RetrowaveLamps : public QObject {
   public:
    // `repaint(w)` redraws a tube and its light; `frame(w)` says whether a tube is a big one; `awake()` whether the app
    // is in front (unset: the application state is Active).
    struct Hooks {
      std::function<void(QWidget*)> repaint;
      std::function<bool(QWidget*)> frame;
      std::function<bool()> awake = {};
    };
    RetrowaveLamps(QObject* parent, Hooks hooks);
    ~RetrowaveLamps() override;

    // A tube painted on screen joins the pool; a destroyed or long-hidden one leaves it on the next beat.
    void offer(QWidget* tube);
    // How lit `w` is now: 1 unless it flickers.
    double onOf(const QWidget* w) const;
    // The beat re-armed (a window shown or restored, the app back in front); stop() relights every tube mid-flicker and clears every timer.
    void wake();
    void stop();
    int litCount() const { return int(lit.size()); }
    int poolSize() const { return int(pool.size()); }
    bool beating() const { return beat.isActive(); }
    // One beat now, for a test: returns the tube it lit, or null.
    QWidget* flickerNow();

   private:
    struct Flicker { QPointer<QWidget> tube; int curve = 0; int ms = 0; qint64 from = 0; double on = 1; };
    QWidget* pick();
    void step();
    double between(int lo, int hi);
    bool awake() const;

    Hooks hooks;
    QHash<QWidget*, QPointer<QWidget>> pool;
    QHash<const QWidget*, Flicker> lit;
    QTimer beat;
    FrameTicker* ticker = nullptr;
    QElapsedTimer clock;
    std::mt19937 rng{std::random_device{}()};
  };

}  // namespace stencil::support
