#include "look.hpp"

#include "icons.hpp"
#include "rules.hpp"
#include "stylesheet.hpp"
#include "../skin/SkinLookStrategy.hpp"
#include "../skin/skinAppliers.hpp"
#include "../skin/skinFont.hpp"
#include "../skinPrefs.hpp"
#include "../tip/SnappyTooltipStyle.hpp"
#include <cstring>

namespace stencil::support {

  namespace {
    class WebcoreLookStrategy final : public SkinLookStrategy {
     public:
      const SkinTraits& traits() const override { return WEBCORE_TRAITS; }
      QColor attachRemoveInk() const override { return QColor(Qt::black); }   // the raised key's ink
      QColor chatHeaderGlyph(const stencil::gui::Palette& pal) const override { return pal.textMain; }   // its .chat-hbtn in the words' ink
      QSize attachRemoveSize() const override { return QSize(18, 16); }
      QMargins chatHeaderPad() const override { return QMargins(8, 3, 4, 3); }   // chat.css .chat-header 3px 4px 3px 8px
      std::optional<stencil::gui::Palette> palette(bool dark) const override { return webcorePalette(dark); }
      // Its sheet restyles each token's users itself; a drag glows in the chosen colour (--wc-focus), not the navy.
      QColor token(const char* css, bool dark) const override {
        if (std::strcmp(css, "--drag-accent")) return QColor();
        return skinAccent().isValid() ? skinAccent() : webcoreToken("--wc-focus", dark);
      }
      QColor ink(Ink which, bool dark) const override { return which == Ink::HOT_ROW_WORDS ? webcoreToken("--wc-on-select", dark) : QColor(); }
      // menus.css .is-danger: Remove in the menu's ink; hovered, the navy bar every row takes.
      DangerRowLook dangerRowLook() const override {
        const bool dark = skinDark();
        return {QStringLiteral("\nQMenu::item:default{color:%1;}\nQMenu::item:default:selected{color:%2;background:%3;}")
                    .arg(webcoreToken("--wc-ink", dark).name(), webcoreToken("--wc-on-select", dark).name(), webcoreToken("--wc-select", dark).name()),
                {}, {}, {}, false};
      }
      QString iconSvg(const QString& name) const override { return pixelIconSvg(name); }
      bool ownsDeadGlyphs() const override { return true; }   // icons.css: the grey relief over a white cast
      QImage iconImage(const QString& name, bool dark, int scale) const override { return pixelIconImage(name, dark, scale); }
      QString stylesheet(bool dark, const QString& accentKey) const override { return buildWebcoreStylesheet(dark, accentKey); }
      std::optional<QString> chatSheet(ChatSheet which, const stencil::gui::Palette& pal) const override {
        return webcoreChatSheet(which, pal);
      }
      // The pixel S-mark, its ring in the accent.
      std::optional<LogoArt> logoArt(const QColor& accent, bool) const override {
        static const QColor DEFAULT_RING(stencil::gui::DEFAULT_ACCENT_HEX);
        const QColor ring = accent.isValid() ? accent : DEFAULT_RING;
        return LogoArt{pixelLogoSvg(ring), ring};
      }
      // The skin repoints the palette's accent at its navy; the particles keep the chosen colour and a second
      // stop mixed towards the face's edge (browser webcore/tokens.css --dust-accent / --dust-accent-2).
      std::pair<QColor, QColor> particleStops(const QColor& accent, const stencil::gui::Palette&, bool dark) const override {
        const QColor edge = dark ? QColor(Qt::white) : QColor(Qt::black);
        const double k = dark ? 0.78 : 0.86;
        return {accent, QColor::fromRgbF(accent.redF() * k + edge.redF() * (1 - k), accent.greenF() * k + edge.greenF() * (1 - k),
                                         accent.blueF() * k + edge.blueF() * (1 - k))};
      }
      // The grip is the ink on the dark face, the shadow on the light one; lit, the chosen accent (--wc-focus).
      GripInk gripInk(const stencil::gui::Palette& pal, bool dark) const override { return {dark ? pal.textMain : pal.borderMain, pal.textKey, true}; }
      // The shell's light grey on its black field, the muted lines a darker grey.
      ConsoleLook consoleLook() const override { return {QColor(), QColor(0xc0, 0xc0, 0xc0), QColor(0x80, 0x80, 0x80), QColor(Qt::black), true}; }
      TabLook tabLook() const override { return TabLook::BEVEL; }
      // webcore/tokens.css points the tooltip set at its yellow note; notices.css gives the box a 1px black rim.
      void restyleTip(TipFrame& l, bool dark) const override {
        const auto wc = [dark](const char* n) { return webcoreToken(n, dark); };
        l.box = l.td = wc("--wc-tip-bg");
        l.th = wc("--wc-face");
        l.edge = l.grid = wc("--wc-dark");
        l.thInk = l.tdInk = wc("--wc-tip-ink");
        l.muted = wc("--wc-muted");
        l.edgePx = 1;
        l.radius = 0;   // webcore/chrome.css: no corner anywhere
        l.pad = QMargins(6, 3, 6, 3);
        l.shadowBlur = 0;
      }
      // menus.css: a picked row is the navy bar, a hovered one the light face.
      QColor rowWash(bool picked, const QPalette& pal) const override { return picked ? pal.color(QPalette::Highlight) : skinBevel().light; }
      // qss/webcore/chat.qss: the raised chatBody's sides, which a layout does not see.
      QMargins chatBodyMargins() const override { return QMargins(2, 0, 2, 2); }
      std::optional<QMargins> modalHeaderMargins() const override { return QMargins(8, 3, 4, 3); }
    };
  }  // namespace

  const SkinLookStrategy& webcoreLook() {
    static const WebcoreLookStrategy look;
    return look;
  }

  void applyWebcoreLook(bool isOn) {
    if (isOn) {
      installSkinLook(&webcoreLook());
      installAppStyle("Windows");
      const WebcoreConfig& c = webcoreConfig();
      holdSkinFont(skinFont(c.fontFamilies, c.fontPx, /*antialiased=*/false));
      return;
    }
    installSkinLook(nullptr);
    installAppStyle("Fusion");
    releaseSkinFont();
  }

}  // namespace stencil::support
