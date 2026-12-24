#include "config.hpp"
#include "../sheets/chatSheets.hpp"
#include "frames.hpp"
#include "glyphs.hpp"
#include "inks.hpp"
#include "lift.hpp"
#include "sheet.hpp"
#include "../icon/iconSet.hpp"
#include "../retrowave/tokens.hpp"
#include "../skin/framedLook.hpp"
#include "../skin/skinAppliers.hpp"
#include "../skin/skinSheet.hpp"
#include "../logo/breathingMark.hpp"

#include <QLinearGradient>

namespace stencil::support {

  namespace {
    QStringList flFaces() { return {QStringLiteral("Segoe UI"), QStringLiteral("Selawik"), QStringLiteral("Helvetica Neue"), QStringLiteral("Arial")}; }
    // --fl-tile, the accent's own colour; lit (--fl-tile-lit), its shine in the top-right corner over the box it fills.
    QLinearGradient tile(const FlTokens& t, bool lit) {
      QLinearGradient g(1, 0, 0, 1);
      g.setCoordinateMode(QGradient::ObjectBoundingMode);
      g.setColorAt(0, lit ? flShine(t.tile) : t.tile);
      g.setColorAt(0.32, t.tile);
      g.setColorAt(1, t.tile);
      return g;
    }

    // Still (browser feelstencil/toggle.js): the orb grows 1.1x and its glow breathes; square, flat, no tails.
    constexpr SkinTraits feelStencilTraits() {
      SkinTraits t;
      t.hasOwnChecks = true;   // qss/feelstencil/fields.qss
      t.isLogoStill = true;
      t.logoHoverScale = 1.1;          // ground.css .app-logo-wrap.logo-hover .app-logo: scale(1.1)
      t.markRiseMs = 200;              // .app-logo: transform 0.2s ease-out
      t.markBreathMs = 2200;           // fl-orb 2.2s
      t.isLensAllowed = false;
      t.hasChatTail = false;           // windows.css .chat-msg::before, ::after none
      t.hasSquareCorners = true;       // every tile, sheet and window square
      t.hasShoutingCaptions = false;   // ground.css: section titles thin lower-case pivots
      t.isInfoInkMuted = false;        // ground.css #image-info: --fl-muted, the look's own ink
      t.isGroundSeeThrough = true;     // ground.css: an empty canvas is the viewport's sheet, no page grey
      t.hasHoverLift = false;          // the lift layer grows the tile instead
      t.chatRetryEdgePx = 23;
      t.hasPlainDangerRow = true;
      t.chatScrimArgb = 0x6b282828;    // tokens.css --fl-scrim
      t.toastRadiusPx = 0;
      t.pagePadPx = 20;
      t.controlsPadX = 10;
      t.controlsPadBottom = 19;
      t.menuRightPadPx = CTX_ROW_RIGHT_PAD_PX;
      t.menuKeyGapPx = 18;
      t.menuIconPadPx = 13;
      t.chatPanelRadiusPx = 0;
      t.menuKeyRowLiftPx = 8;
      t.isWrapperClipped = true;
      t.hasTileSwatch = true;        // windows.css .accent-swatch: none on a tile
      return t;
    }
    inline constexpr SkinTraits FEELSTENCIL_TRAITS = feelStencilTraits();

    class FeelStencilLookStrategy final : public DefaultLookStrategy {
     public:
      const SkinTraits& traits() const override { return FEELSTENCIL_TRAITS; }
      std::optional<stencil::gui::Palette> palette(bool dark) const override { return feelStencilPalette(dark); }
      QColor token(const char* css, bool dark) const override { return feelStencilToken(css, dark); }
      QString stylesheet(bool dark, const QString& accentKey) const override { return buildFeelStencilStylesheet(dark, accentKey); }
      std::optional<QString> chatSheet(ChatSheet which, const stencil::gui::Palette&) const override {
        const FlTokens& t = feelStencilTokensNow();
        switch (which) {
          case ChatSheet::CARDS: return feelStencilChatCardSheet(false);
          case ChatSheet::CARDS_SWAPPED: return feelStencilChatCardSheet(true);
          case ChatSheet::DOCK: return feelStencilChatDockSheet();
          case ChatSheet::PLACEMENT_ACTIVE: return feelStencilPlacementActiveSheet();
          case ChatSheet::ATTACH_CHIP: return attachChipRules(QColor(Qt::transparent), feelStencilTokensNow().rule, feelStencilTokensNow().ink, QColor());
          case ChatSheet::THUMB_PREVIEW: return thumbPreviewRules(QColor(Qt::transparent), feelStencilTokensNow().rule, feelStencilTokensNow().muted, 10);
          case ChatSheet::SUGGEST_CHIP: return QString();
          case ChatSheet::JUMP_BUTTON: case ChatSheet::ROW_MENU_BUTTON:   // tiles.css #chat-jump-top: the tile
            return QStringLiteral("QToolButton{padding:1px;border:0;border-radius:0;background:%1;}QToolButton:hover{background:%2;}")
                .arg(flTile(t), flTile(t, true));
          default: return std::nullopt;
        }
      }
      // ground.css .app-logo: drop-shadow(0 2px 3px black 35%) at rest; fl-orb between 2px of the hot tile at 50% and 10px.
      bool paintMarkHover(QPainter& p, const QPixmap& pm, const QPointF& c, const QSizeF& mark, qreal rise, qreal breath) const override {
        const QColor hot = feelStencilTokensNow().tileHot;
        QColor faint = hot;
        faint.setAlphaF(hot.alphaF() * 0.5f);
        paintBreathingMark(p, pm, c, mark, rise, breath, {QColor(0, 0, 0, 89), 3, 2, faint, hot, 2, 10, FEELSTENCIL_TRAITS.logoHoverScale});
        return true;
      }
      std::optional<LogoArt> logoArt(const QColor& accent, bool) const override { return LogoArt{feelStencilLogoSvg(accent), QColor()}; }
      std::pair<QColor, QColor> particleStops(const QColor& accent, const stencil::gui::Palette&, bool dark) const override {
        const FlTokens t = feelStencilTokens(accent, dark);
        return {t.tileBase, t.tileHi};
      }
      // resize.css: a grip rests in --border-main and lights in --accent.
      GripInk gripInk(const stencil::gui::Palette& pal, bool) const override { return {feelStencilTokensNow().rule, pal.accent}; }
      QColor iconInk(const stencil::gui::Palette&, bool) const override { return feelStencilTokensNow().ink; }
      // icons.js: flat currentColor art, so the caller's ink (the menu's, or the tile's) fills it.
      QString iconSvg(const QString& name) const override { return feelStencilIconArt(name, feelStencilTokensNow().tileLo.name()); }
      QIcon toolIcon(const QString& name, bool danger, int px, qreal dpr) const override {
        const FlTokens& t = feelStencilTokensNow();   // a dead tile's glyph in its words' --disabled-text, as currentColor
        return stencil::gui::themedIcon(name, danger ? QColor(Qt::white) : t.onTile, px, dpr, 0, t.disabledText);
      }
      QString iconKey() const override { return QStringLiteral("feelstencil") + feelStencilTokensNow().tileLo.name(); }
      ConsoleLook consoleLook() const override { return {feelStencilTokensNow().tileBase, QColor("#f0f0f0"), QColor(240, 240, 240, 179), QColor("#262626")}; }
      std::optional<bool> bubbleColors(const QString& objectName, QColor& fill, QColor& border) const override {
        return feelStencilBubbleColors(objectName, fill, border);
      }
      void restyleTip(TipFrame& l, bool) const override {   // windows.css .tooltip: the menu's sheet in the rule, square
        const FlTokens& t = feelStencilTokensNow();
        l.box = t.menu;
        l.edge = t.ruleHi;
        l.edgePx = 1;
        l.radius = 0;
        l.font.setFamilies(flFaces());
      }
      QColor ink(Ink which, bool) const override {
        const FlTokens& t = feelStencilTokensNow();
        switch (which) {
          case Ink::IMAGE_INFO: case Ink::EMPTY_WORDS: return t.muted;
          case Ink::PROJECT_NAME: return t.ink;
          case Ink::TILE_WORDS: case Ink::TILE_WORDS_LIT: case Ink::PICKED_ROW_WORDS: case Ink::HOT_ROW_WORDS: return t.onTile;
          case Ink::FIELD_FOCUS: case Ink::OPEN_KEY: case Ink::DROP_GLOW: return t.tileBase;
          case Ink::REMOVE_KEY: return t.danger;
          default: return QColor();
        }
      }
      QColor rowWash(bool picked, const QPalette&) const override { return picked ? feelStencilTokensNow().tileBase : feelStencilTokensNow().rowHot; }
      std::pair<QColor, int> rowRing() const override { return {feelStencilTokensNow().tileHi, 1}; }
      ThumbInk thumbInk() const override { return {feelStencilTokensNow().ruleHi, feelStencilTokensNow().tileBase, QColor(), QColor()}; }
      CaptionLook captionLook() const override { return {false, 15, 0.15, false, 400, true}; }   // ground.css: the pivot, 15px 400, lower case, .01em
      std::optional<SwatchLook> swatchLook() const override { return SwatchLook{feelStencilTokensNow().well, feelStencilTokensNow().ruleHi, 0}; }
      // windows.css .ctx-check: a square well; ticked, the tile with a white tick.
      bool paintCheckBox(QPainter& p, const QRectF& box, bool on, bool hot) const override {
        const FlTokens& t = feelStencilTokensNow();
        p.setPen(QPen(on ? t.tileLo : t.ruleHi, 1));
        p.setBrush(on ? t.tileBase : t.well);
        p.drawRect(box.adjusted(0.5, 0.5, -0.5, -0.5));
        if (on) paintMenuTick(p, box, Qt::white);
        if (on && hot) { p.setPen(QPen(t.onTile, 1.5)); p.setBrush(Qt::NoBrush); p.drawRect(box.adjusted(-0.75, -0.75, 0.75, 0.75)); }
        return true;
      }
      QColor rowOpenBar() const override { return feelStencilTokensNow().tileBase; }
      // windows.css: on the tile-coloured row a key is the row's ink, the tile's colour on it, raised off it.
      QColor paintRowKey(QPainter& p, const QRectF& chip, bool hot) const override {
        const FlTokens& t = feelStencilTokensNow();
        p.setPen(Qt::NoPen);
        if (hot) p.setBrush(t.onTile);
        else p.setBrush(tile(t, false));
        p.drawRoundedRect(chip, 3, 3);
        p.fillRect(QRectF(chip.left() + 1, chip.bottom() - 2, chip.width() - 2, 2), QColor(0, 0, 0, hot ? 46 : 64));
        return hot ? t.tileBase : t.onTile;
      }
      // windows.css: the keys keep their tile on the tile-coloured row, held off it by a dark shadow rim.
      std::pair<QColor, qreal> hotKeyRing() const override { return {QColor(0, 0, 0, 150), 3}; }
      DangerRowLook dangerRowLook() const override { return {{}, {}, {}, feelStencilTokensNow().danger, true}; }
      QColor keyGlyph(const QWidget* w) const override { return w && FeelStencilLift::isTileFace(w) ? feelStencilTokensNow().onTile : QColor(); }
      QColor chatHeaderGlyph(const stencil::gui::Palette& pal) const override { return pal.textMain; }   // its .chat-hbtn in the words' ink
      QColor attachRemoveInk() const override { return feelStencilTokensNow().onTile; }
      QColor hotControlGlyph() const override { return feelStencilTokensNow().onTile; }
      QColor hotRowGlyph() const override { return feelStencilTokensNow().onTile; }
      std::pair<QImage, QSize> keycapImage(const QString& label, bool joiner, qreal px, qreal dpr, const QColor&) const override {
        const FlTokens& t = feelStencilTokensNow();   // windows.css .tip-key: a small tile face, 3px corners, a dark foot
        return framedKeycapImage(label, joiner, px, dpr, {tile(t, false), QColor(0, 0, 0, 0), t.onTile, t.muted, QColor(), QColor(0, 0, 0, 64), 3, flFaces()});
      }
      std::optional<ToastInks> toastInks() const override {
        const FlTokens& t = feelStencilTokensNow();
        return ToastInks{rwOver(t.menu, t.paneTop), t.ink, t.ruleHi, t.tileBase, t.danger, 0};
      }
      // tiles.css .oi-tab: the pivots row, thin (300), faded, the hovered muted, the chosen dark and full, no underline.
      std::optional<TabInks> tabInks() const override {
        const FlTokens& t = feelStencilTokensNow();
        return TabInks{t.dim, t.muted, t.muted, t.ink, QColor(0, 0, 0, 0), QColor(0, 0, 0, 0), flFaces(), 0, {}, 300};
      }
      // tiles.css .idle-create-btn: the tile, lit hovered, its words and pictogram on the tile's ink.
      std::optional<IdleFace> idleFace(bool hot, int iconPx, qreal dpr, double) const override {
        const FlTokens& t = feelStencilTokensNow();
        const QImage glyph = stencil::gui::themedIcon(QStringLiteral("image"), t.onTile, iconPx, dpr).pixmap(QSize(iconPx, iconPx), dpr).toImage();
        // --fl-hover: 0 8px 18px 2px rgba(0,0,0,.42), dark 4px at .7 (lift.cpp paintTile).
        const CssShadow drop{QPointF(0, 8), 18, t.dark ? 4.0 : 2.0, QColor(0, 0, 0, t.dark ? 179 : 107)};
        return IdleFace{tile(t, hot), QColor(0, 0, 0, 0), t.onTile, 0, glyph, flFaces(), hot ? drop : CssShadow{}};
      }
    };

    const SkinLookStrategy& feelStencilLook() {
      static const FeelStencilLookStrategy look;
      return look;
    }
  }  // namespace

  FeelStencilFrames* feelStencilFrames() { return skinFrames<FeelStencilFrames>().data(); }

  void applyFeelStencilLook(bool isOn) { applyFramedLook<FeelStencilFrames>(&feelStencilLook(), isOn); }

}  // namespace stencil::support
