#pragma once
// The switches every animation asks before it plays. Header-only on purpose: the motion
// helpers sit in different link targets, and a gate they all consult must not drag a .cpp.
#include "look/Look.hpp"
#include "tune/motionSpeed.hpp"

#include <QColor>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLatin1String>
#include <QString>
#include <QtGlobal>
#include <QVariantAnimation>
#include <algorithm>
#include <cmath>
#include <optional>

namespace stencil::support {

  // Particles (default) / Water / Fire / Slide (a window's picture poured out of its opener,
  // support/genie) / Neon (Slide's flight painted as laser beams and a neon frame) / Transition (each surface's own size-and-fade flight) / None (what
  // STENCIL_NO_ANIM has always meant).
  enum class MotionMode { PARTICLES, WATER, FIRE, SLIDE, NEON, TRANSITION, NONE };

  // How a stroke draws as its vertex flies in (canvas/draw/strokeLooks.hpp): motes building the segment, a neon
  // laser shot, the plain spark and wake, or nothing. Browser motionPrefs.js DRAWING_STYLES.
  enum class DrawingStyle { PARTICLES, NEON, TRANSITION, NONE };

  // Browser dust/cloud.js PARTICLE_STYLES.
  enum class ParticleStyle { DUST, WATER, FIRE };

  // The switches together, so a skin can lay its own set over the stored ones.
  struct MotionSwitches {
    MotionMode mode = MotionMode::PARTICLES;
    DrawingStyle drawing = DrawingStyle::PARTICLES;
  };

  namespace detail {
    // One set a look (look/Look.hpp); GUI thread only.
    struct MotionState {
      MotionSwitches stored;
      std::optional<MotionSwitches> laid;
      bool multiWindow = false, hoverPreview = true;
      QColor accent{0x7c, 0x3a, 0xed}, shade{0x6b, 0x32, 0xcc};   // pushed by MainWindow::applyTheme; violet until then
      bool isDark = false;                                         // two of a cloud's tints flip with the theme (dustKit.hpp)
    };
    inline MotionSwitches& storedState() { return lookSlot<MotionState>().stored; }
    inline std::optional<MotionSwitches>& overrideState() { return lookSlot<MotionState>().laid; }
    inline bool& multiWindowState() { return lookSlot<MotionState>().multiWindow; }
    inline bool& hoverPreviewState() { return lookSlot<MotionState>().hoverPreview; }
    inline const MotionSwitches& live() { return overrideState() ? *overrideState() : storedState(); }
    inline QColor& particleAccentState() { return lookSlot<MotionState>().accent; }
    inline QColor& particleShadeState() { return lookSlot<MotionState>().shade; }
    inline bool& particleDarkState() { return lookSlot<MotionState>().isDark; }
  }  // namespace detail

  inline MotionMode motionMode() { return detail::live().mode; }
  // The mode whose positions and directions a flight follows: Neon flies Sliding's, painted in light.
  // Browser twin: motionPrefs.js motionFlow().
  inline MotionMode motionFlow() { const MotionMode m = motionMode(); return m == MotionMode::NEON ? MotionMode::SLIDE : m; }
  inline bool isNeonMotion() { return motionMode() == MotionMode::NEON; }
  inline void setMotionMode(MotionMode mode) { detail::storedState().mode = mode; }

  // A session layer over the stored switches (support/skinPrefs.hpp), written to no file.
  // Browser twin: motionPrefs.js setMotionOverride.
  inline void setMotionOverride(const MotionSwitches& s) { detail::overrideState() = s; }
  inline void clearMotionOverride() { detail::overrideState().reset(); }
  inline bool motionOverridden() { return detail::overrideState().has_value(); }

  // Browser MOTION_MODES. An unknown key reads as Particles, so another build's file is never silent.
  inline MotionMode motionModeFromKey(const QString& key) {
    if (key == QLatin1String("water")) return MotionMode::WATER;
    if (key == QLatin1String("fire")) return MotionMode::FIRE;
    if (key == QLatin1String("slide")) return MotionMode::SLIDE;
    if (key == QLatin1String("neon")) return MotionMode::NEON;
    if (key == QLatin1String("transition")) return MotionMode::TRANSITION;
    if (key == QLatin1String("none")) return MotionMode::NONE;
    return MotionMode::PARTICLES;
  }
  inline QString motionModeKey(MotionMode mode) {
    switch (mode) {
      case MotionMode::WATER: return QStringLiteral("water");
      case MotionMode::FIRE: return QStringLiteral("fire");
      case MotionMode::SLIDE: return QStringLiteral("slide");
      case MotionMode::NEON: return QStringLiteral("neon");
      case MotionMode::TRANSITION: return QStringLiteral("transition");
      case MotionMode::NONE: return QStringLiteral("none");
      case MotionMode::PARTICLES: break;
    }
    return QStringLiteral("particles");
  }

  inline void setParticlePalette(const QColor& accent, const QColor& shade, bool dark = false) {
    if (accent.isValid()) detail::particleAccentState() = accent;
    detail::particleShadeState() = shade.isValid() ? shade : detail::particleAccentState();
    detail::particleDarkState() = dark;
  }
  inline QColor particleAccent() { return detail::particleAccentState(); }
  inline QColor particleShade() { return detail::particleShadeState(); }
  inline bool isParticleDark() { return detail::particleDarkState(); }

  // The canvas stroke motion (canvas/draw/strokeGrowth.hpp), switchable on its own; a bool is the old switch.
  inline DrawingStyle drawingStyle() { return detail::live().drawing; }
  inline bool drawingAnimations() { return drawingStyle() != DrawingStyle::NONE; }
  inline void setDrawingStyle(DrawingStyle style) { detail::storedState().drawing = style; }
  inline void setDrawingAnimations(bool on) { setDrawingStyle(on ? DrawingStyle::PARTICLES : DrawingStyle::NONE); }
  // Browser normalizeDrawingStyle: an unknown key reads as the default, never as "off".
  inline DrawingStyle drawingStyleFromKey(const QString& key) {
    if (key == QLatin1String("neon")) return DrawingStyle::NEON;
    if (key == QLatin1String("transition")) return DrawingStyle::TRANSITION;
    if (key == QLatin1String("none")) return DrawingStyle::NONE;
    return DrawingStyle::PARTICLES;
  }
  inline QString drawingStyleKey(DrawingStyle style) {
    switch (style) {
      case DrawingStyle::NEON: return QStringLiteral("neon");
      case DrawingStyle::TRANSITION: return QStringLiteral("transition");
      case DrawingStyle::NONE: return QStringLiteral("none");
      case DrawingStyle::PARTICLES: break;
    }
    return QStringLiteral("particles");
  }


  // Windows open side by side, non-modal and undimmed; off, one window at a time.
  // Browser twin: motionPrefs.js multiWindow().
  inline bool multiWindow() { return detail::multiWindowState(); }
  inline void setMultiWindow(bool on) { detail::multiWindowState() = on; }

  // A rested pointer on an item of an open selector list previews it; off, only a drag out onto the
  // image does (Settings.hoverPreview, browser vs-hover-preview).
  inline bool hoverPreview() { return detail::hoverPreviewState(); }
  inline void setHoverPreview(bool on) { detail::hoverPreviewState() = on; }

  // Whether an open window dims and blurs what is behind it (support/ModalBackdrop): one window at a
  // time does, side by side does not. Browser twin: motionPrefs.js data-modal-backdrop.
  inline bool modalBackdrop() { return !multiWindow(); }

  // Qt has no portable reduce-motion hint; this env var is the opt-out that overrides the mode.
  inline bool motionReduced() {
    return motionMode() == MotionMode::NONE
           || !qEnvironmentVariableIsEmpty("STENCIL_NO_ANIM");
  }

  inline bool isDrawingMotionOk() { return drawingAnimations() && !motionReduced(); }

  // Checked inside the DisintegrateOverlay factories, so every cloud is behind it.
  inline bool isDustAllowed() {
    const MotionMode m = motionFlow();
    return m != MotionMode::SLIDE && m != MotionMode::TRANSITION && m != MotionMode::NONE && !motionReduced();
  }

  // Dust for any mode that flies none — callers ask isDustAllowed() first.
  inline ParticleStyle particleStyleOf(MotionMode mode) {
    switch (mode) {
      case MotionMode::WATER: return ParticleStyle::WATER;
      case MotionMode::FIRE: return ParticleStyle::FIRE;
      default: return ParticleStyle::DUST;
    }
  }
  inline ParticleStyle particleStyle() { return particleStyleOf(motionMode()); }

  // A logo show is ASKED for, so no setting of the user's silences it: it plays whatever the
  // interface is set to, wearing their own style or dust. Only the test switch stills it.
  inline MotionMode storedMotionMode() { return detail::storedState().mode; }
  inline DrawingStyle storedDrawingStyle() { return detail::storedState().drawing; }
  inline bool showMotionReduced() { return !qEnvironmentVariableIsEmpty("STENCIL_NO_ANIM"); }
  // …but 'slide' and 'none' in force, a session override included, get the mark and its light,
  // never a cloud. Browser twin: motionPrefs.js showDustAllowed().
  inline bool showDustAllowed() {
    const MotionMode m = motionFlow();
    return m != MotionMode::SLIDE && m != MotionMode::TRANSITION && m != MotionMode::NONE && !showMotionReduced();
  }
  inline ParticleStyle showParticleStyle() { return particleStyleOf(motionMode()); }

  // A test's switch: the dust flies on the offscreen platform too, its motes stepped as on a real one.
  inline bool& dustOnOffscreen() { static bool on = false; return on; }
  // isDustAllowed() plus the offscreen platform (no compositor; the gui tests run there) unless a test let it.
  inline bool isDustMotionOk() {
    return isDustAllowed() && (dustOnOffscreen() || QGuiApplication::platformName() != QLatin1String("offscreen"));
  }

  // 'slide' or 'neon' in force for the genie (support/genie), on the same platform terms.
  inline bool isSlideMotionOk() {
    return motionFlow() == MotionMode::SLIDE && !motionReduced() &&
           QGuiApplication::platformName() != QLatin1String("offscreen");
  }

  // 'transition' in force for a popup's grow-from-its-origin entrance, on the same platform terms.
  inline bool isTransitionMotionOk() {
    return motionMode() == MotionMode::TRANSITION && !motionReduced() &&
           QGuiApplication::platformName() != QLatin1String("offscreen");
  }

}  // namespace stencil::support
