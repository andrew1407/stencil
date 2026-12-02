#include "lamps.hpp"

#include "../motionPrefs.hpp"
#include "../vsync/FramePulse.hpp"

#include <QApplication>
#include <QWindow>

#include <algorithm>
#include <array>
#include <cmath>

namespace stencil::support {

  namespace {
    constexpr int POOL_CAP = 1024;
    struct Key { double at, on; };
    // css/retrowave/tokens.css @keyframes rwFlicker, rwFlickerFade, rwFlickerStutter.
    const std::array<std::vector<Key>, RW_CURVES>& curves() {
      static const std::array<std::vector<Key>, RW_CURVES> c{{
          {{0, 1}, {0.22, 0.25}, {0.48, 1.35}, {0.74, 0.45}, {1, 1}},
          {{0, 1}, {0.18, 1.25}, {0.5, 0.1}, {0.8, 1.4}, {1, 1}},
          {{0, 1}, {0.16, 0.35}, {0.34, 1.3}, {0.52, 0.2}, {0.72, 1.2}, {0.88, 0.7}, {1, 1}},
      }};
      return c;
    }

    // cubic-bezier(0.42, 0, 0.58, 1) at x: the curve's y, x solved by bisection.
    double easeInOut(double x) {
      const auto bez = [](double t, double p1, double p2) { const double u = 1 - t; return 3 * u * u * t * p1 + 3 * u * t * t * p2 + t * t * t; };
      double lo = 0, hi = 1, t = x;
      for (int i = 0; i < 30; ++i) {
        t = (lo + hi) / 2;
        (bez(t, 0.42, 0.58) < x ? lo : hi) = t;
      }
      return bez(t, 0, 1);
    }

    // On screen and not minimised: a hidden window's tubes never flicker.
    bool shownWindow(const QWidget* w) {
      const QWidget* top = w->window();
      return top->isVisible() && !top->isMinimized() && (!top->windowHandle() || top->windowHandle()->isExposed() ||
                                                          QGuiApplication::platformName() == QLatin1String("offscreen"));
    }
  }  // namespace

  double rwFlickerOn(int which, double t) {
    const std::vector<Key>& keys = curves()[size_t(std::clamp(which, 0, RW_CURVES - 1))];
    t = std::clamp(t, 0.0, 1.0);
    for (size_t i = 1; i < keys.size(); ++i) {
      if (t > keys[i].at) continue;
      const Key a = keys[i - 1], b = keys[i];
      return a.on + (b.on - a.on) * easeInOut((t - a.at) / (b.at - a.at));
    }
    return 1;
  }

  int rwPickLamp(const QVector<bool>& isFrame, double share, double at) {
    if (isFrame.isEmpty()) return -1;
    QVector<int> frames;
    for (int i = 0; i < isFrame.size(); ++i)
      if (isFrame[i]) frames.push_back(i);
    const auto index = [at](int n) { return std::min(n - 1, int(at * n)); };
    if (!frames.isEmpty() && share < RW_FRAME_SHARE) return frames[index(int(frames.size()))];
    return index(int(isFrame.size()));
  }

  RetrowaveLamps::RetrowaveLamps(QObject* parent, Hooks hooks) : QObject(parent), hooks(std::move(hooks)) {
    clock.start();
    beat.setSingleShot(true);
    connect(&beat, &QTimer::timeout, this, [this] {
      if (!awake()) return;   // asleep until wake()
      flickerNow();
      if (std::any_of(pool.cbegin(), pool.cend(), [](const QPointer<QWidget>& w) { return w && shownWindow(w); }))
        beat.start(int(between(RW_WAIT_MS[0], RW_WAIT_MS[1])));   // else asleep until wake()
    });
    ticker = new FrameTicker(this, [this] { step(); });
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this] { awake() ? wake() : beat.stop(); });
    wake();
  }

  RetrowaveLamps::~RetrowaveLamps() { stop(); }

  double RetrowaveLamps::between(int lo, int hi) { return std::uniform_real_distribution<double>(lo, hi)(rng); }

  void RetrowaveLamps::offer(QWidget* tube) {
    if (!tube) return;
    if (const auto it = pool.constFind(tube); it != pool.cend() && *it) return;   // a dead entry at a reused address is replaced
    if (pool.size() >= POOL_CAP)   // the dead leave first; a pool of live tubes past the cap starts again
      for (auto it = pool.begin(); it != pool.end();) it = it.value() ? std::next(it) : pool.erase(it);
    if (pool.size() >= POOL_CAP) pool.clear();
    pool.insert(tube, tube);
  }

  double RetrowaveLamps::onOf(const QWidget* w) const {
    const auto it = lit.constFind(w);
    return it == lit.cend() ? 1.0 : it->on;
  }

  bool RetrowaveLamps::awake() const {
    return hooks.awake ? hooks.awake() : QGuiApplication::applicationState() == Qt::ApplicationActive;
  }

  void RetrowaveLamps::wake() {
    if (!beat.isActive() && awake()) beat.start(int(between(RW_WAIT_MS[0], RW_WAIT_MS[1])));
  }

  void RetrowaveLamps::stop() {
    beat.stop();
    if (ticker) ticker->stop();
    const auto was = lit;
    lit.clear();
    for (const Flicker& f : was)
      if (f.tube && hooks.repaint) hooks.repaint(f.tube);
  }

  // The tube this beat lights, or null: the pool is read only when a flicker may start.
  QWidget* RetrowaveLamps::pick() {
    if (motionReduced() || lit.size() >= RW_MAX_LIT) return nullptr;
    QWidget* modal = QApplication::activeModalWidget();
    QVector<QWidget*> from;
    QVector<bool> frames;
    for (auto it = pool.begin(); it != pool.end();) {
      QWidget* w = it.value();
      if (!w) { it = pool.erase(it); continue; }
      ++it;
      if (lit.contains(w) || !w->isVisible() || !w->isEnabled() || !shownWindow(w)) continue;
      if (modal && w->window() != modal) continue;
      from.push_back(w);
      frames.push_back(hooks.frame && hooks.frame(w));
    }
    std::uniform_real_distribution<double> unit(0, 1);
    for (int i = 0; i < RW_PICK_TRIES && !from.isEmpty(); ++i) {
      QWidget* w = from[rwPickLamp(frames, unit(rng), unit(rng))];
      if (!w->visibleRegion().isEmpty()) return w;
    }
    return nullptr;
  }

  QWidget* RetrowaveLamps::flickerNow() {
    QWidget* w = pick();
    if (!w) return nullptr;
    lit.insert(w, Flicker{w, int(between(0, RW_CURVES)) % RW_CURVES, int(between(RW_FLICKER_MS[0], RW_FLICKER_MS[1])),
                          clock.elapsed(), 1});
    ticker->start();
    return w;
  }

  // One frame of every flicker: its --rw-on now, its tube redrawn; one done relights and leaves.
  void RetrowaveLamps::step() {
    const qint64 now = clock.elapsed();
    for (auto it = lit.begin(); it != lit.end();) {
      Flicker& f = it.value();
      const double t = f.ms > 0 ? double(now - f.from) / f.ms : 1;
      f.on = t >= 1 ? 1 : rwFlickerOn(f.curve, t);
      if (f.tube && hooks.repaint) hooks.repaint(f.tube);
      it = (t >= 1 || !f.tube) ? lit.erase(it) : std::next(it);
    }
    if (lit.isEmpty()) ticker->stop();
  }

}  // namespace stencil::support
