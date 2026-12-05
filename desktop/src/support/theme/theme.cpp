#include "theme.hpp"
#include "themeTokens.hpp"
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStyleHints>
#include <algorithm>
#include <array>
#include <cmath>
#include <QDateTime>
#include <QProcess>
#include <QTimer>
#include <functional>
#include <memory>
#include <utility>
#include "../process/childEnv.hpp"

// A pre-main caller (tipContent.cpp's static initializer) can run before the resource's
// own global initializer, so force registration on first read.
static void ensureAppResources() { Q_INIT_RESOURCE(app); }

namespace stencil::gui {

  void ensureThemeResources() { ensureAppResources(); }

  namespace {
    // Trimmed stdout, empty on failure or past 1 s (the child is killed and reaped): the X11/GNOME fallback.
    void readCommandAsync(const QString& program, const QStringList& args, std::function<void(QString)> done) {
      auto* proc = new QProcess(qApp);
      proc->setProcessEnvironment(support::scrubbedChildEnv());
      auto once = std::make_shared<std::function<void(QString)>>(std::move(done));
      const auto finish = [proc, once](const QString& out) {
        if (*once) std::exchange(*once, {})(out);
        proc->deleteLater();
      };
      QObject::connect(proc, &QProcess::finished, proc, [proc, finish](int, QProcess::ExitStatus st) {
        finish(st == QProcess::NormalExit ? QString::fromUtf8(proc->readAllStandardOutput()).trimmed() : QString());
      });
      QObject::connect(proc, &QProcess::errorOccurred, proc, [finish](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) finish(QString());
      });
      QTimer::singleShot(1000, proc, [proc] { proc->kill(); });   // finished() follows with a crash exit
      proc->start(program, args);
    }

    // color-scheme from the portal, else gsettings: 1 dark, 0 light, -1 neither says.
    void probeDesktopAsync(std::function<void(int)> done) {
      // "(<<uint32 1>>,)": 1 = prefer dark, 2 = prefer light, 0 = none.
      readCommandAsync("gdbus", {"call", "--session", "--dest", "org.freedesktop.portal.Desktop", "--object-path",
                                 "/org/freedesktop/portal/desktop", "--method", "org.freedesktop.portal.Settings.Read",
                                 "org.freedesktop.appearance", "color-scheme"},
                       [done](const QString& portal) {
        if (portal.contains("uint32 1")) return done(1);
        if (portal.contains("uint32 2")) return done(0);
        readCommandAsync("gsettings", {"get", "org.gnome.desktop.interface", "color-scheme"}, [done](const QString& gnome) {
          if (gnome.contains("dark", Qt::CaseInsensitive)) return done(1);
          const bool light = gnome.contains("light", Qt::CaseInsensitive) || gnome.contains("default", Qt::CaseInsensitive);
          done(light ? 0 : -1);
        });
      });
    }

    // ms: asked again once this old, or once Qt reports the scheme changed. Off the GUI thread's
    // clock: the answer lands later and a changed one re-themes through systemSchemeLearned.
    constexpr qint64 PROBE_TTL_MS = 30000;
    struct Probe {
      int answer = -1;
      qint64 at = 0;
      bool fresh = false;
      bool running = false;
    };

    [[maybe_unused]] int cachedProbe() {
      static Probe probe;
      static const bool hooked = [] {
        if (!qGuiApp) return false;
        QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, qGuiApp,
                         [] { probe.fresh = false; });
        return true;
      }();
      (void)hooked;
      const qint64 now = QDateTime::currentMSecsSinceEpoch();
      if (qGuiApp && !probe.running && (!probe.fresh || now - probe.at > PROBE_TTL_MS)) {
        probe.running = true;
        probeDesktopAsync([now](int answer) {
          const bool moved = answer != probe.answer;
          probe = {answer, now, true, false};
          if (moved) systemSchemeLearned().notify();
        });
      }
      return probe.answer;
    }
  }  // namespace

  void SchemeListeners::evict() {
    all.erase(std::remove_if(all.begin(), all.end(), [](const auto& l) { return !l.first; }), all.end());
  }
  void SchemeListeners::listen(QObject* ctx, std::function<void()> fn) {
    evict();
    all.emplace_back(ctx, std::move(fn));
  }
  void SchemeListeners::notify() {
    evict();
    for (const auto& l : std::vector(all)) if (l.first) l.second();
  }
  SchemeListeners& systemSchemeLearned() {
    static SchemeListeners listeners;
    return listeners;
  }

  // Browser matchMedia('(prefers-color-scheme: dark)'). QStyleHints::colorScheme() is
  // Unknown (or wrongly Light) on X11/GNOME, so the portal and gsettings are asked FIRST.
  bool systemPrefersDark() {
#ifdef Q_OS_LINUX
    // Linux-only: elsewhere Qt's hint is reliable and stray gdbus/gsettings binaries mislead.
    if (const int answer = cachedProbe(); answer >= 0) return answer == 1;
#endif

    // Qt::ColorScheme arrived in Qt 6.5; older Qt defaults to light.
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
#else
    return false;
#endif
  }

  // Browser theme toggle's tri-state resolution.
  bool resolveDark(const QString& mode) {
    if (mode == "dark") return true;
    if (mode == "light") return false;
    return systemPrefersDark();  // "system" (default)
  }

  // Parsed once from the shared canon (common/config/accents.json via app.qrc).
  const std::vector<AccentPreset>& accentPresets() {
    static const std::vector<AccentPreset> presets = [] {
      ensureAppResources();
      std::vector<AccentPreset> v;
      QFile f(":/config/accents.json");
      if (f.open(QIODevice::ReadOnly)) {
        for (const auto& av : QJsonDocument::fromJson(f.readAll()).array()) {
          const QJsonObject o = av.toObject();
          v.push_back({o.value("key").toString(), o.value("label").toString(),
                       o.value("hex").toString()});
        }
      }
      return v;
    }();
    return presets;
  }

  namespace {

    // sRGB transfer function (CSS/WCAG, not Rec.709 luma).
    double srgbToLinear(double v) {
      return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    }

    [[maybe_unused]] QColor encodeDisplayP3(const QColor& c) {
#ifdef Q_OS_MACOS
      if (!c.isValid()) return c;
      const auto toCurve = [](double v) {
        v = std::clamp(v, 0.0, 1.0);
        return v <= 0.0031308 ? 12.92 * v : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055;
      };
      const double r = srgbToLinear(c.redF()), g = srgbToLinear(c.greenF()),
                   b = srgbToLinear(c.blueF());
      // sRGB -> XYZ(D65) -> Display P3 linear, folded into one matrix.
      constexpr double m[3][3] = {{0.822462, 0.177538, 0.000000},
                                  {0.033194, 0.966806, 0.000000},
                                  {0.017083, 0.072397, 0.910520}};
      QColor out = QColor::fromRgbF(toCurve(m[0][0] * r + m[0][1] * g + m[0][2] * b),
                                    toCurve(m[1][0] * r + m[1][1] * g + m[1][2] * b),
                                    toCurve(m[2][0] * r + m[2][1] * g + m[2][2] * b));
      out.setAlpha(c.alpha());
      return out;
#else
      return c;
#endif
    }
  }  // namespace

  QColor accentPrimary(const QString& accentKey) {
    for (const AccentPreset& a : accentPresets())
      if (a.key == accentKey) return displayColor(QColor(a.hex));
    if (accentKey.startsWith('#')) {
      QColor c(accentKey);
      if (c.isValid()) return displayColor(c);
    }
    return displayColor(QColor(DEFAULT_ACCENT_HEX));  // unknown key -> violet (the default)
  }

  bool accentNeedsDarkGlyph(const QColor& accent) {
    if (!accent.isValid()) return false;
    // WCAG: the greater contrast wins, as in accents.js.
    const double l = 0.2126 * srgbToLinear(accent.redF()) + 0.7152 * srgbToLinear(accent.greenF())
                     + 0.0722 * srgbToLinear(accent.blueF());
    return (l + 0.05) / 0.05 > 1.05 / (l + 0.05);
  }

  // Near-black, so it matches the app's other glyphs.
  QColor onAccentInk(const QColor& accent) {
    return accentNeedsDarkGlyph(accent) ? QColor("#1a1a1a") : QColor(Qt::white);
  }

  // --accent-2: browser/css/theme.css ratios (86% accent + 14% black / 78% + 22% white).
  QColor accentShade(const QColor& primary, bool dark) {
    return dark ? mixSrgb(primary, QColor(Qt::white), 0.22)
                : mixSrgb(primary, QColor(Qt::black), 0.14);
  }
}

