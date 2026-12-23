#pragma once
// The session skin every restyle asks (browser <html data-skin>): which one is on, the theme it
// forces, and the colours its sheet pushes for the hand-painted chrome. The look itself is the
// strategy skin/SkinLookStrategy.hpp installs. Header-only like motionPrefs.hpp; nothing here reaches disk.
#include "look/Look.hpp"

#include <QBrush>
#include <QColor>
#include <QString>
#include <optional>

namespace stencil::support {

  enum class Skin { DEFAULT, WEBCORE, AQUA, RETROWAVE, VICE, DESTINY, CREED, PLAYSTENCIL, FEELSTENCIL };

  // Each skin's word: the key the store keeps (browser drawingApp_skin), its show's name and its resources/qss/ folder.
  struct SkinName { Skin skin; const char* name; };
  inline constexpr SkinName SKIN_NAMES[] = {{Skin::WEBCORE, "webcore"}, {Skin::AQUA, "aqua"}, {Skin::RETROWAVE, "retrowave"},
                                            {Skin::VICE, "vice"}, {Skin::DESTINY, "destiny"}, {Skin::CREED, "creed"},
                                            {Skin::PLAYSTENCIL, "playstencil"}, {Skin::FEELSTENCIL, "feelstencil"}};
  // "" for DEFAULT, which has no word.
  inline const char* skinName(Skin s) {
    for (const SkinName& n : SKIN_NAMES)
      if (n.skin == s) return n.name;
    return "";
  }
  // nullopt for a word no skin has.
  inline std::optional<Skin> skinNamed(const QString& name) {
    for (const SkinName& n : SKIN_NAMES)
      if (name == QLatin1String(n.name)) return n.skin;
    return std::nullopt;
  }

  // The skin's raised box (browser css/webcore/tokens.css --wc-raised): face and ink, the title strip's two
  // stops (--wc-title runs a to b), the outer band pair, then the pair one pixel in; pushed with the palette.
  struct SkinBevel { QColor face, ink, title, titleB, hilight, dark, light, shadow; };
  // A drop target's ring and halo where the skin draws its own (browser css/aqua/canvas.css: the
  // gel's edge and its focus glow); invalid under a skin that leaves it to the accent.
  struct SkinDropGlow { QColor ring, halo; };
  // The skin's glass capsule and its pressed gel (browser css/aqua/tokens.css --aq-glass, --aq-gel and
  // their rings), with each fill's stops ready for a painter; invalid under a skin without one.
  struct SkinGlass {
    QColor top, bottom, edge, ink, gelHi, gelTop, gelBottom, gelEdge, onGel;
    QGradientStops glassStops, gelStops;
  };

  namespace detail {
    // One set a look (look/Look.hpp).
    struct SkinState {
      Skin skin = Skin::DEFAULT;
      std::optional<bool> forcedDark;
      bool isDark = false;
      SkinBevel bevel;
      QColor accent;
      SkinDropGlow dropGlow;
      SkinGlass glass;
    };
    inline Skin& skinState() { return lookSlot<SkinState>().skin; }
    inline std::optional<bool>& forcedDarkState() { return lookSlot<SkinState>().forcedDark; }
    inline bool& skinDarkState() { return lookSlot<SkinState>().isDark; }
    inline SkinBevel& skinBevelState() { return lookSlot<SkinState>().bevel; }
    inline QColor& skinAccentState() { return lookSlot<SkinState>().accent; }
    inline SkinDropGlow& dropGlowState() { return lookSlot<SkinState>().dropGlow; }
    inline SkinGlass& glassState() { return lookSlot<SkinState>().glass; }
  }  // namespace detail

  inline Skin skin() { return detail::skinState(); }
  // Set once the process's first window has re-worn the skin stored at the last quit.
  inline bool& skinRestored() { static bool done = false; return done; }
  inline bool isWebcore() { return skin() == Skin::WEBCORE; }
  inline bool isAqua() { return skin() == Skin::AQUA; }
  inline bool isRetrowave() { return skin() == Skin::RETROWAVE; }
  inline bool isVice() { return skin() == Skin::VICE; }
  inline bool isDestiny() { return skin() == Skin::DESTINY; }
  inline bool isCreed() { return skin() == Skin::CREED; }
  inline bool isPlayStencil() { return skin() == Skin::PLAYSTENCIL; }
  inline bool isFeelStencil() { return skin() == Skin::FEELSTENCIL; }
  inline void setSkin(Skin s) { detail::skinState() = s; }

  // The theme the skin's art is drawn for; pushed by MainWindow::applyTheme (browser: setPixelIcons(on, dark)).
  inline bool skinDark() { return detail::skinDarkState(); }
  inline void setSkinDark(bool dark) { detail::skinDarkState() = dark; }
  // Which art is worn, the skin and its theme in one number: a cache keyed on it keeps both faces, so a theme flip
  // back finds its icons (a counter here re-rendered every icon on every flip).
  inline int skinFace() { return int(detail::skinState()) * 2 + int(detail::skinDarkState()); }

  // The theme painted instead of the stored mode, until the user chooses one.
  inline std::optional<bool> forcedDark() { return detail::forcedDarkState(); }
  inline void setForcedDark(bool dark) { detail::forcedDarkState() = dark; }
  inline void clearForcedDark() { detail::forcedDarkState().reset(); }

  inline SkinBevel skinBevel() { return detail::skinBevelState(); }
  inline void setSkinBevel(const SkinBevel& b) { detail::skinBevelState() = b; }

  // The preset the user chose, which the skin paints its pointer frame and its key terms with
  // (browser: toggle.js writes it to --wc-focus). Invalid until a sheet has been built.
  inline QColor skinAccent() { return detail::skinAccentState(); }
  inline void setSkinAccent(const QColor& c) { detail::skinAccentState() = c; }

  inline SkinDropGlow skinDropGlow() { return detail::dropGlowState(); }
  inline void setSkinDropGlow(const SkinDropGlow& g) { detail::dropGlowState() = g; }

  inline const SkinGlass& skinGlass() { return detail::glassState(); }
  inline void setSkinGlass(const SkinGlass& g) { detail::glassState() = g; }

}  // namespace stencil::support
