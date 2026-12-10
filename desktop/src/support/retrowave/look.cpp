#include "frames.hpp"
#include "icons.hpp"
#include "sheet.hpp"
#include "config.hpp"
#include "faces.hpp"
#include "glow.hpp"
#include "ground.hpp"
#include "tokens.hpp"
#include "../skin/framedLook.hpp"
#include "../skin/skinAppliers.hpp"
#include "../skinPrefs.hpp"
#include "../icon/iconSet.hpp"

#include <QPainter>

#include <algorithm>
#include <cmath>

namespace stencil::support {

  namespace {
    class RetrowaveLookStrategy final : public DefaultLookStrategy {
     public:
      const SkinTraits& traits() const override { return RETROWAVE_TRAITS; }
      std::optional<stencil::gui::Palette> palette(bool dark) const override { return retrowavePalette(dark); }
      QColor token(const char* css, bool dark) const override { return retrowaveToken(css, dark); }
      QString iconSvg(const QString& name) const override { return retrowaveIconMarkup(name, skinDark(), retrowaveTokensNow().inkLine); }
      QString stylesheet(bool dark, const QString& accentKey) const override { return buildRetrowaveStylesheet(dark, accentKey); }
      // glow.css .is-danger:hover: the row's ink and neon glyph at rest; hovered, an 18% --danger wash in its rule, #ffd6e0.
      DangerRowLook dangerRowLook() const override {
        const RetrowaveTokens& t = retrowaveTokensNow();
        const QColor d = t.danger;
        return {QStringLiteral("\nQMenu::item:default{color:%1;}\nQMenu::item:default:selected,QMenu[accentRows=\"true\"]::item:default:selected"
                               "{color:#ffd6e0;background:rgba(%2,%3,%4,0.18);border:1px solid %5;}")
                    .arg(t.ink.name()).arg(d.red()).arg(d.green()).arg(d.blue()).arg(d.name()),
                t.a, d, {}, false};
      }
      // A row's menu trigger and the current dock are neon tiles, lit by the light as every button (tiles.css).
      std::optional<QString> chatSheet(ChatSheet which, const stencil::gui::Palette&) const override {
        if (which == ChatSheet::ROW_MENU_BUTTON || which == ChatSheet::PLACEMENT_ACTIVE) return QString();
        return std::nullopt;
      }
      std::optional<LogoArt> logoArt(const QColor& accent, bool) const override { return LogoArt{retrowaveLogoSvg(accent), accent}; }
      // tokens.css --dust-accent / --dust-accent-alt: the deeper and the paler shade.
      std::pair<QColor, QColor> particleStops(const QColor& accent, const stencil::gui::Palette&, bool dark) const override {
        const RetrowaveTokens t = retrowaveTokens(accent, dark);
        return {t.b, t.d};
      }
      QColor chatHeaderGlyph(const stencil::gui::Palette& pal) const override { return pal.textMain; }   // its .chat-hbtn in the words' ink
      // resize.css: a grip rests in --border-main and lights in --accent.
      GripInk gripInk(const stencil::gui::Palette& pal, bool dark) const override { return {retrowaveTokensNow(dark).edge, pal.accent}; }
      // tiles.css: a control's glyph is lit in its neon.
      QColor iconInk(const stencil::gui::Palette&, bool dark) const override { return retrowaveTokensNow(dark).a; }
      TabLook tabLook() const override { return TabLook::NEON; }
      // backdrop.css .hints-btn: a lit pill, its "?" in the neon.
      QString statusHintSheet() const override {
        const RetrowaveTokens& t = retrowaveTokensNow();
        return QStringLiteral("QLabel#statusHint{color:%1;font-size:11px;font-weight:600;border:1px solid %2;border-radius:9px;"
                              "background:transparent;}").arg(t.a.name(), rwAlpha(t.a, 0.6).name(QColor::HexArgb));
      }
      // windows.css .tooltip: the panel in a lit neon tube (paintTipLight).
      void restyleTip(TipFrame& l, bool dark) const override {
        const RetrowaveTokens& t = retrowaveTokensNow(dark);
        const RwFace f = rwFace(WidgetKind::WINDOW, RwState(), t);
        l.box = t.panel;
        l.edgePx = 1.5;
        l.radius = f.radius;
        l.shadowBlur = 0;
        for (const RwShadow& s : f.outer) l.glowRoom = std::max(l.glowRoom, int(std::ceil(s.blur)));
      }
      void paintTipLight(QPainter& p, const QRect& box, bool over) const override {
        const RwFace f = rwFace(WidgetKind::WINDOW, RwState(), retrowaveTokensNow());
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        if (over) rwStrokeTube(p, box, f);
        else paintShadows(p, box, f.radius, f.outer);
        p.restore();
      }
      // Tubes: the edge colour ringed in the neon, all neon under the pointer, over the deep track.
      ThumbInk thumbInk() const override {
        const RetrowaveTokens& t = retrowaveTokensNow();
        return {t.edge, t.a, t.deep, t.a};
      }
      // backdrop.css: the bulb's tube burns yellow.
      QPixmap hintBulb(qreal dpr) const override {
        return stencil::gui::themedIcon("lightbulb", QColor(0xff, 0xd9, 0x3d), 14).pixmap(QSize(14, 14), dpr);
      }
      QColor chipNeon(const QColor& accent, bool dark) const override { return retrowaveTokens(accent, dark).a; }
    };

    const SkinLookStrategy& retrowaveLook() {
      static const RetrowaveLookStrategy look;
      return look;
    }
  }  // namespace

  RetrowaveFrames* retrowaveFrames() { return skinFrames<RetrowaveFrames>().data(); }

  void applyRetrowaveLook(bool isOn) { applyFramedLook<RetrowaveFrames>(&retrowaveLook(), isOn); }

}  // namespace stencil::support
