#include "config.hpp"
#include "../sheets/chatSheets.hpp"
#include "frames.hpp"
#include "icons.hpp"
#include "sheet.hpp"
#include "inks.hpp"
#include "../skin/framedLook.hpp"
#include "../skinPrefs.hpp"
#include "../skin/skinAppliers.hpp"
#include "../skin/skinSheet.hpp"
#include "../logo/breathingMark.hpp"

#include <QRadialGradient>
#include <cmath>

namespace stencil::support {

  namespace {
    QStringList destinyFaces() { return {QStringLiteral("Roboto Condensed"), QStringLiteral("Arial Narrow"), QStringLiteral("Helvetica Neue")}; }

    // tokens.css --ds-slot-fill (--ds-slot-hot under the pointer): circle at 50% 42%, its far corner at 0.77 of a side.
    QRadialGradient slotFill(const DestinyTokens& t, bool hot) {
      QRadialGradient g(0.5, 0.42, 0.77);
      g.setCoordinateMode(QGradient::ObjectBoundingMode);
      g.setColorAt(0, hot ? oklchMix(t.flareLch, 0.55, t.litLch) : t.lit);
      g.setColorAt(hot ? 0.5 : 0.58, hot ? t.lit : t.slot);
      g.setColorAt(1, hot ? t.slot : t.deep);
      return g;
    }
    // The slot's edge: the pale rule hot, else the lit slot 70% into black.
    QColor slotEdge(const DestinyTokens& t, bool hot) { return hot ? t.ruleHi : oklchMix(t.litLch, 0.7, toOklch(t.black)); }

    // Not still (browser destiny/toggle.js declares no `still`): its emblems mime as the line-art does; the mark
    // breathes its glow under the pointer, everything is squared, captions shout in the condensed face.
    constexpr SkinTraits destinyTraits() {
      SkinTraits t;
      t.hasOwnChecks = true;   // qss/destiny/fields.qss
      t.isLogoStill = true;
      t.logoHoverScale = 1.08;   // ground.css .app-logo-wrap.logo-hover: scale(1.08)
      t.markRiseMs = 250;        // .app-logo: transform 0.25s ease-out
      t.markBreathMs = 1800;     // ds-orb-breathe 1.8s
      t.hasSquareCorners = true;
      t.hasSlotPill = true;   // tiles.css #toggle-controls: ivory on the slot, either face
      t.hasChatTail = false;   // windows.css .chat-msg::before, ::after none: a bubble has no tail
      t.isLensAllowed = false;
      t.isGroundSeeThrough = true;   // ground.css: an empty canvas is the panel, no page drawn on it
      t.isInfoInkMuted = false;   // ground.css #image-info: --ds-label's tan
      t.chatRetryEdgePx = 23;   // panel.css .chat-hbtn, a slot under tiles.css
      t.hasPlainDangerRow = true;   // windows.css: Remove in the menu's ink, its hover the danger wash
      t.dangerRowWashPct = 80;
      t.pillGlyphLift = 1.5;    // ground.css #toggle-controls .ic: the rune's diamond hangs low
      t.chatScrimArgb = 0xb8020302;   // tokens.css --ds-scrim rgba(2, 3, 2, .72)
      t.toastRadiusPx = 0;
      t.pagePadPx = 20;          // the page's own 20px round the panels (layout .container)
      t.controlsPadX = 10;       // the panel's 1px rule and .controls' 15px, less the bar's 6
      t.controlsPadBottom = 19;  // .controls' 12px foot, the rule and the 12px gap below, less the bar's 6
      t.menuRightPadPx = CTX_ROW_RIGHT_PAD_PX;
      t.hasInkedMenuJoiners = true;   // windows.css: the menu's :is(*) inherit outranks .tip-plus
      t.menuKeyGapPx = 18;       // .ctx-item's 8px gap and .ctx-hotkey's 10px pad
      t.menuIconPadPx = 13;      // .ctx-item: the label 24px past its icon's 14px inset
      t.chatPanelRadiusPx = 0;
      t.menuKeyRowLiftPx = 10;
      t.hasForgedDrawOn = true;  // tiles.css ds-forge
      return t;
    }
    inline constexpr SkinTraits DESTINY_TRAITS = destinyTraits();

    class DestinyLookStrategy final : public DefaultLookStrategy {
     public:
      const SkinTraits& traits() const override { return DESTINY_TRAITS; }
      std::optional<stencil::gui::Palette> palette(bool dark) const override { return destinyPalette(dark); }
      QColor token(const char* css, bool dark) const override { return destinyToken(css, dark); }
      QString iconSvg(const QString& name) const override { return destinyIconSvg(name); }
      QImage iconImage(const QString& name, bool, int scale) const override { return destinyIconImage(name, scale); }
      bool ownsDeadGlyphs() const override { return true; }   // tiles.css: an unlit slot's emblem is pewter
      DangerRowLook dangerRowLook() const override {   // windows.css .is-danger: the danger 55% into white; the emblem keeps its silver
        const QColor d = destinyTokensNow().danger;
        return {{}, {}, {}, QColor((d.red() * 55 + 255 * 45) / 100, (d.green() * 55 + 255 * 45) / 100, (d.blue() * 55 + 255 * 45) / 100), false};
      }
      QString deadIconSvg(const QString& doc) const override { return destinyPewterSvg(doc); }
      QString stylesheet(bool dark, const QString& accentKey) const override { return buildDestinyStylesheet(dark, accentKey); }
      // ground.css .app-logo: drop-shadow(0 2px 3px black 80%) at rest; ds-orb-breathe between 4px of the glow at 55% and 12px.
      bool paintMarkHover(QPainter& p, const QPixmap& pm, const QPointF& c, const QSizeF& mark, qreal rise, qreal breath) const override {
        const QColor glow = destinyTokensNow().glow;
        QColor faint = glow;
        faint.setAlphaF(0.55f);
        paintBreathingMark(p, pm, c, mark, rise, breath, {QColor(0, 0, 0, 204), 3, 2, faint, glow, 4, 12, DESTINY_TRAITS.logoHoverScale});
        return true;
      }
      QColor attachRemoveInk() const override { return QColor(243, 239, 232); }
      QColor chatHeaderGlyph(const stencil::gui::Palette& pal) const override { return pal.textMain; }   // its .chat-hbtn in the words' ink
      std::optional<QString> chatSheet(ChatSheet which, const stencil::gui::Palette&) const override {
        switch (which) {
          case ChatSheet::CARDS: return destinyChatCardSheet(false);
          case ChatSheet::CARDS_SWAPPED: return destinyChatCardSheet(true);
          case ChatSheet::DOCK: return destinyChatDockSheet();
          case ChatSheet::PLACEMENT_ACTIVE: return destinyPlacementActiveSheet();
          case ChatSheet::ATTACH_CHIP: return attachChipRules(QColor(Qt::transparent), destinyTokensNow().rule, destinyTokensNow().ink, QColor());
          case ChatSheet::SUGGEST_CHIP: return QString();   // the overlay's slot
          case ChatSheet::JUMP_BUTTON: {   // ground.css #chat-jump-top: a dark slot in the pale rule, the glow's rim hovered
            const DestinyTokens& t = destinyTokensNow();
            return QStringLiteral("QToolButton{border:1px solid %1;border-radius:0;background:%2;}QToolButton:hover{border-color:%3;}")
                .arg(skinRgba(t.ruleHi), skinRgba(t.well), t.glow.name());
          }
          default: return std::nullopt;
        }
      }
      // logo.js: the orb and the inner diamond in the accent, the rest the mark's own.
      std::optional<LogoArt> logoArt(const QColor& accent, bool) const override { return LogoArt{destinyLogoSvg(accent), QColor()}; }
      // tokens.css --dust-accent / --dust-accent-alt: the glow and the lit slot.
      std::pair<QColor, QColor> particleStops(const QColor& accent, const stencil::gui::Palette&, bool dark) const override {
        const DestinyTokens t = destinyTokens(accent, dark);
        return {t.glow, t.lit};
      }
      GripInk gripInk(const stencil::gui::Palette&, bool) const override { return {destinyTokensNow().rule, destinyTokensNow().lit}; }
      QColor iconInk(const stencil::gui::Palette&, bool) const override { return destinyTokensNow().ink; }
      bool addIconStates(QIcon* icon, const QString& name, int size, qreal dpr, int gap) const override {
        return addDestinyIconStates(icon, name, size, dpr, gap);
      }
      QString iconKey() const override { return QStringLiteral("destiny"); }
      // windows.css #console-overlay: the night's panel, ivory type, the caret in the glow.
      ConsoleLook consoleLook() const override {
        const DestinyTokens& t = destinyTokensNow();
        return {t.label, t.ink, t.muted, QColor()};   // windows.css: commands and sections in --ds-label
      }
      std::optional<bool> bubbleColors(const QString& objectName, QColor& fill, QColor& border) const override {
        // windows.css .chat-msg::before none: the outline triangle goes, every tail is its fill alone.
        if (!destinyBubbleColors(objectName, fill, border)) return false;
        border = fill;
        return true;
      }
      // windows.css .tooltip: a darker box in a pale rule, squared, the condensed face.
      void restyleTip(TipFrame& l, bool) const override {
        const DestinyTokens& t = destinyTokensNow();
        l.box = t.note;
        l.edge = t.ruleHi;
        l.edgePx = 1;
        l.radius = 0;
        l.shadowY = 6;
        l.shadowBlur = 18;
        l.font.setFamilies(destinyFaces());
      }
      QColor ink(Ink which, bool) const override {
        const DestinyTokens& t = destinyTokensNow();
        switch (which) {
          case Ink::IMAGE_INFO: return t.label;
          case Ink::PROJECT_NAME: return t.ink;
          case Ink::TILE_WORDS: return t.slotInk;
          case Ink::TILE_WORDS_LIT: case Ink::PICKED_ROW_WORDS: case Ink::HOT_ROW_WORDS: return t.barInk;
          case Ink::EMPTY_WORDS: return t.muted;
          case Ink::DROP_GLOW: return t.glow;
          default: return QColor();
        }
      }
      QColor rowWash(bool, const QPalette&) const override { return destinyTokensNow().barHead; }
      ThumbInk thumbInk() const override { return {destinyTokensNow().ruleHi, destinyTokensNow().frame, QColor(), QColor()}; }
      CaptionLook captionLook() const override { return {true, 12, 1.2, false, 600}; }   // ground.css: 12px condensed capitals, .1em apart, semibold
      // tiles.css input[type="color"]: the well in the pale rule, square.
      std::optional<SwatchLook> swatchLook() const override { return SwatchLook{destinyTokensNow().well, destinyTokensNow().ruleHi, 0}; }
      QColor rowOpenBar() const override { return destinyTokensNow().glow; }
      // tiles.css: the slot key in its dark edge, hot hovered (qss/destiny/tiles.qss %DS_FILL% / %DS_HOT%).
      QColor paintRowKey(QPainter& p, const QRectF& chip, bool hot) const override {
        const DestinyTokens& t = destinyTokensNow();
        p.setPen(QPen(slotEdge(t, hot), 1));
        p.setBrush(slotFill(t, hot));
        p.drawRoundedRect(chip.adjusted(0.5, 0.5, -0.5, -0.5), 1, 1);
        return hot ? QColor(Qt::white) : t.slotInk;
      }
      // windows.css .ctx-check: the well in a pale rule, square; on, the slot's fill in the glow round the silver rune tick.
      bool paintCheckBox(QPainter& p, const QRectF& box, bool on, bool) const override {
        const DestinyTokens& t = destinyTokensNow();
        QRadialGradient slot(0.5, 0.42, 0.75);   // tokens.css --ds-slot-fill
        slot.setCoordinateMode(QGradient::ObjectBoundingMode);
        slot.setColorAt(0, t.lit), slot.setColorAt(0.58, t.slot), slot.setColorAt(1, t.deep);
        p.setPen(QPen(on ? t.glow : t.ruleHi, 1));
        p.setBrush(on ? QBrush(slot) : QBrush(t.well));
        p.drawRect(box.adjusted(0.5, 0.5, -0.5, -0.5));
        if (on) paintMenuTick(p, box, skinDark() ? QColor("#e0e0e0") : QColor(Qt::black));
        return true;
      }
      std::pair<QImage, QSize> keycapImage(const QString& label, bool joiner, qreal px, qreal dpr, const QColor& ink) const override {
        const DestinyTokens& t = destinyTokensNow();
        QRadialGradient key(0.5, 0.35, 0.8);   // tokens.css --ds-key: circle at 50% 35%, #2a2c2a to #0d0e0d
        key.setCoordinateMode(QGradient::ObjectBoundingMode);
        const bool dark = skinDark();   // the light face's key is #ffffff to #e5dfdf
        key.setColorAt(0, QColor(dark ? "#2a2c2a" : "#ffffff")), key.setColorAt(1, QColor(dark ? "#0d0e0d" : "#e5dfdf"));
        return framedKeycapImage(label, joiner, px, dpr, {key, t.label, t.label, ink, QColor(), QColor(0, 0, 0, 204), 3, destinyFaces()});
      }
      std::optional<ToastInks> toastInks() const override {   // windows.css .notify-toast: the note in a pale rule
        const DestinyTokens& t = destinyTokensNow();
        return ToastInks{t.note, t.ink, t.ruleHi, t.glow, t.danger, 0};
      }
      // tiles.css .oi-tab: muted condensed words .04em apart, the ink hovered, chosen the bar ink over the slot's wash and glow line.
      std::optional<TabInks> tabInks() const override {
        const DestinyTokens& t = destinyTokensNow();
        QColor wash = t.slot;
        wash.setAlphaF(0.7);
        return TabInks{t.muted, t.ink, t.ink, t.barInk, wash, t.glow, destinyFaces(), 0.04, {}, 0};
      }
      // tiles.css .idle-create-btn: the slot (--ds-slot-fill, hot under the pointer) in its edge, the rune, the condensed face.
      std::optional<IdleFace> idleFace(bool hot, int iconPx, qreal dpr, double glyphMs) const override {
        const DestinyTokens& t = destinyTokensNow();
        const int scale = std::max(1, static_cast<int>(std::lround(iconPx / 16.0 * dpr)));
        const QString name = QStringLiteral("image");
        const QImage glyph = glyphMs < 0 ? destinyIconImage(name, scale) : destinyPosedImage(name, glyphMs, scale);
        QColor glow = t.glow;   // :hover 0 0 8px color-mix(--ds-glow 30%, transparent)
        glow.setAlphaF(0.3);
        return IdleFace{slotFill(t, hot), slotEdge(t, hot), hot ? QColor(Qt::white) : t.slotInk, 1, glyph, destinyFaces(),
                        hot ? CssShadow{{}, 8, 0, glow, 1} : CssShadow{}};
      }
    };

    const SkinLookStrategy& destinyLook() {
      static const DestinyLookStrategy look;
      return look;
    }
  }  // namespace

  DestinyFrames* destinyFrames() { return skinFrames<DestinyFrames>().data(); }

  void applyDestinyLook(bool isOn) { applyFramedLook<DestinyFrames>(&destinyLook(), isOn); }

}  // namespace stencil::support
