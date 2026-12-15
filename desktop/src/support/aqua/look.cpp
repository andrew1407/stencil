#include "icons.hpp"
#include "sheet.hpp"
#include "table.hpp"
#include "../skin/SkinLookStrategy.hpp"
#include "../skin/skinAppliers.hpp"
#include "../skin/skinFont.hpp"
#include "../skinPrefs.hpp"

namespace stencil::support {

  namespace {
    class AquaLookStrategy final : public DefaultLookStrategy {
     public:
      const SkinTraits& traits() const override { return AQUA_TRAITS; }
      QColor attachRemoveInk() const override { return QColor(Qt::black); }   // the raised key's ink
      QColor chatHeaderGlyph(const stencil::gui::Palette& pal) const override { return pal.textMain; }   // its .chat-hbtn in the words' ink
      QMargins chatHeaderPad() const override { return QMargins(10, 6, 10, 7); }   // windows.css .chat-header 6px 10px
      std::optional<stencil::gui::Palette> palette(bool dark) const override { return aquaPalette(dark); }
      QColor token(const char* css, bool dark) const override { return aquaToken(css, dark); }
      QColor ink(Ink which, bool dark) const override { return which == Ink::HOT_ROW_WORDS ? aquaToken("--aq-on-select", dark) : QColor(); }
      QString iconSvg(const QString& name) const override { return aquaIconSvg(name); }
      bool ownsDeadGlyphs() const override { return true; }   // tiles.css: grayscale(.85) opacity(.45)
      QImage iconImage(const QString& name, bool dark, int scale) const override { return aquaIconImage(name, dark, scale); }
      QString stylesheet(bool dark, const QString& accentKey) const override { return buildAquaStylesheet(dark, accentKey); }
      std::optional<LogoArt> logoArt(const QColor& accent, bool dark) const override { return LogoArt{aquaLogoArt(accent, dark), QColor()}; }
      std::optional<QString> chatSheet(ChatSheet which, const stencil::gui::Palette& pal) const override {
        return aquaChatSheet(which, pal);
      }
      TabLook tabLook() const override { return TabLook::GLASS; }
      // aqua/notices.css: square, a darkened 1px rim, a short drop, 4px 8px of air.
      void restyleTip(TipFrame& l, bool) const override {
        const QColor& c = l.edge;   // color-mix(in srgb, edge 80%, #000)
        l.edge = QColor::fromRgbF(float(c.redF() * 0.8), float(c.greenF() * 0.8), float(c.blueF() * 0.8), c.alphaF());
        l.edgePx = 1;
        l.radius = 0;
        l.pad = QMargins(8, 4, 8, 4);
        l.shadow = QColor(0, 0, 0, 77);
        l.shadowY = 2;
        l.shadowBlur = 6;
      }
      CaptionLook captionLook() const override { return {false, 11, 0, false}; }
      std::optional<QMargins> modalHeaderMargins() const override { return QMargins(10, 6, 10, 6); }   // a 6px strip, the dot at 10px
    };
    const SkinLookStrategy& aquaLook() {
      static const AquaLookStrategy look;
      return look;
    }
  }  // namespace

  void applyAquaLook(bool isOn) {
    if (isOn) {
      installSkinLook(&aquaLook());
      const AquaConfig& c = aquaConfig();
      holdSkinFont(skinFont(c.fontFamilies, c.fontPx, /*antialiased=*/true));
      return;
    }
    installSkinLook(nullptr);
    setSkinDropGlow({});   // the sheet build set the glow and the glass; off, they go with the look
    setSkinGlass({});
    releaseSkinFont();
  }

}  // namespace stencil::support
