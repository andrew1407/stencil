#include "config.hpp"
#include "../sheets/chatSheets.hpp"
#include "frames.hpp"
#include "icons.hpp"
#include "inks.hpp"
#include "sheet.hpp"
#include "words.hpp"
#include "../icon/iconSet.hpp"
#include "../LruCache.hpp"
#include "../retrowave/tokens.hpp"
#include "../skin/framedLook.hpp"
#include "../skin/skinAppliers.hpp"
#include "../skin/skinSheet.hpp"
#include "../logo/breathingMark.hpp"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QStyle>

namespace stencil::support {

  namespace {
    QStringList psFaces() { return {QStringLiteral("Helvetica Neue"), QStringLiteral("Segoe UI"), QStringLiteral("Arial")}; }
    QLinearGradient down(const QColor& top, const QColor& foot) {
      QLinearGradient g(0, 0, 0, 1);
      g.setCoordinateMode(QGradient::ObjectBoundingMode);
      g.setColorAt(0, top), g.setColorAt(1, top == foot ? top : foot);
      return g;
    }

    // Still (browser playstencil/toggle.js `still`): the mark grows 1.1x and breathes its glow; rounded glass, no tails.
    constexpr SkinTraits playStencilTraits() {
      SkinTraits t;
      t.hasOwnChecks = true;   // qss/playstencil/fields.qss
      t.isLogoStill = true;
      t.logoHoverScale = 1.1;          // ground.css .app-logo-wrap.logo-hover: scale(1.1)
      t.markRiseMs = 250;              // .app-logo: transform 0.25s ease-out
      t.markBreathMs = 2400;           // ps-breathe 2.4s
      t.isLensAllowed = false;
      t.hasChatTail = false;           // windows.css .chat-msg::before, ::after none
      t.isGroundSeeThrough = true;     // ground.css: an empty canvas is the panel's glass over the wave
      t.isInfoInkMuted = false;
      t.chatRetryEdgePx = 23;
      t.hasPlainDangerRow = true;
      t.dangerRowWashPct = 70;         // windows.css .is-danger:hover: the danger wash fading right
      t.chatScrimArgb = 0x80000000;
      t.toastRadiusPx = 8;
      t.pagePadPx = 20;                // the page's own 20px round the panels (layout .container)
      t.controlsPadX = 10;
      t.controlsPadBottom = 19;
      t.menuRightPadPx = CTX_ROW_RIGHT_PAD_PX;
      t.menuKeyGapPx = 18;
      t.menuIconPadPx = 14;
      t.chatPanelRadiusPx = 14;
      t.menuKeyRowLiftPx = 10;
      t.isWrapperClipped = true;
      t.hasShiningSwatch = true;     // windows.css .accent-swatch: the console's colour list
      return t;
    }
    inline constexpr SkinTraits PLAYSTENCIL_TRAITS = playStencilTraits();

    class PlayStencilLookStrategy final : public DefaultLookStrategy {
     public:
      const SkinTraits& traits() const override { return PLAYSTENCIL_TRAITS; }
      std::optional<stencil::gui::Palette> palette(bool dark) const override { return playStencilPalette(dark); }
      QColor token(const char* css, bool dark) const override { return playStencilToken(css, dark); }
      QString stylesheet(bool dark, const QString& accentKey) const override { return buildPlayStencilStylesheet(dark, accentKey); }
      std::optional<QString> chatSheet(ChatSheet which, const stencil::gui::Palette&) const override {
        const PsTokens& t = playStencilTokensNow();
        switch (which) {
          case ChatSheet::CARDS: return playStencilChatCardSheet(false);
          case ChatSheet::CARDS_SWAPPED: return playStencilChatCardSheet(true);
          case ChatSheet::DOCK: return playStencilChatDockSheet();
          case ChatSheet::PLACEMENT_ACTIVE: return playStencilPlacementActiveSheet();
          // composer.css / narrow.css: clear glass in the white rule, the caption a softer white.
          case ChatSheet::ATTACH_CHIP: return attachChipRules(QColor(Qt::transparent), playStencilTokensNow().rule, playStencilTokensNow().ink, QColor());
          case ChatSheet::THUMB_PREVIEW: return thumbPreviewRules(QColor(Qt::transparent), playStencilTokensNow().rule, playStencilTokensNow().muted, 10);
          case ChatSheet::SUGGEST_CHIP: return QString();
          case ChatSheet::JUMP_BUTTON:   // ground.css #chat-jump-top: a round glass key, the ink's rule hovered
            return QStringLiteral("QToolButton{border:1px solid %1;border-radius:14px;background:%2;}QToolButton:hover{border-color:%3;background:%4;}")
                .arg(skinRgba(t.ruleHi), psDown(t.keyTop, t.keyFoot), t.ink.name(), psDown(t.keyHotTop, t.keyHotFoot));
          case ChatSheet::ROW_MENU_BUTTON:
            return QStringLiteral("QToolButton{padding:1px;border:1px solid %1;border-radius:10px;background:%2;}QToolButton:hover{border-color:%3;}")
                .arg(skinRgba(t.ruleHi), psDown(t.keyTop, t.keyFoot), t.ink.name());
          default: return std::nullopt;
        }
      }
      // ground.css .app-logo: drop-shadow(0 2px 4px black 30%) at rest; ps-breathe between 3px of the halo at 50% and 12px.
      bool paintMarkHover(QPainter& p, const QPixmap& pm, const QPointF& c, const QSizeF& mark, qreal rise, qreal breath) const override {
        const QColor halo = playStencilTokensNow().halo;
        QColor faint = halo;
        faint.setAlphaF(halo.alphaF() * 0.5f);
        paintBreathingMark(p, pm, c, mark, rise, breath, {QColor(0, 0, 0, 77), 4, 2, faint, halo, 3, 12, PLAYSTENCIL_TRAITS.logoHoverScale});
        return true;
      }
      std::optional<LogoArt> logoArt(const QColor& accent, bool) const override { return LogoArt{playStencilLogoSvg(accent), QColor()}; }
      // tokens.css --dust-accent / --dust-accent-alt: the white mote and the ground's head.
      std::pair<QColor, QColor> particleStops(const QColor& accent, const stencil::gui::Palette&, bool dark) const override {
        const PsTokens t = playStencilTokens(accent, psIsPale(accent.name()), dark);
        return {t.ink, t.hi};
      }
      // resize.css: a grip rests in --border-main and lights in --accent.
      GripInk gripInk(const stencil::gui::Palette& pal, bool) const override { return {playStencilTokensNow().rule, pal.accent}; }
      QColor iconInk(const stencil::gui::Palette&, bool) const override { return playStencilTokensNow().ink; }
      QString iconSvg(const QString& name) const override { return playStencilIconSvg(name, psInksNow(playStencilTokensNow().ink)); }
      bool addIconStates(QIcon* icon, const QString& name, int size, qreal dpr, int gap) const override {
        return addPlayStencilIconStates(icon, name, size, dpr, gap);
      }
      QIcon toolIcon(const QString& name, bool danger, int px, qreal dpr) const override {
        static stencil::gui::LruCache<QString, QIcon> kept(256);   // the toolbar's names x danger x dpr, a few accents' inks
        const QString key = name + (danger ? "!" : "") + QString::number(px) + '@' + QString::number(dpr) + iconKey();
        const QIcon* hit = kept.find(key);
        const QIcon icon = hit ? *hit : kept.insert(key, playStencilToolIcon(name, danger, px, dpr));
        if (!icon.isNull()) stencil::gui::traceIcon(icon, {name, playStencilTokensNow().ink, px, dpr, 0, danger ? 1 : 0});
        return icon;
      }
      // tiles.css: a toolbar glyph swells and glows past its own box, its glow cut round by the key's 50% radius inside
      // its 1px rim (the browser's soft disc); the button's icon draws only the box.
      bool drawItemPixmap(QPainter* p, const QRect& r, int align, const QPixmap& pm) const override {
        const QPixmap whole = playStencilToolRoom(pm);
        if (whole.isNull()) return false;
        const QRect at = QStyle::alignedRect(Qt::LeftToRight, Qt::Alignment(align), pm.deviceIndependentSize().toSize(), r);
        QPainterPath round;
        round.addEllipse(QRectF(at).center(), PS_TOOL_DISC_PX, PS_TOOL_DISC_PX);
        p->save();
        p->setClipPath(round, Qt::IntersectClip);
        p->drawPixmap(at.topLeft() - QPoint(PS_TOOL_ROOM_PX, PS_TOOL_ROOM_PX), whole);
        p->restore();
        return true;
      }
      qreal shimmerRadius(const QWidget* w) const override { return isPlayStencilRound(w) ? std::min(w->width(), w->height()) / 2.0 : -1; }
      QIcon posedIcon(const QString& inner, int size, qreal dpr, int gap, int tool) const override {
        return playStencilPosedIcon(inner, size, dpr, gap, tool);
      }
      QString iconKey() const override {
        const PsTokens& t = playStencilTokensNow();
        return QStringLiteral("playstencil") + t.ink.name() + t.glyphFoot.name() + t.cut.name();
      }
      ConsoleLook consoleLook() const override {
        const PsTokens& t = playStencilTokensNow();
        return {t.ink, t.ink, t.muted, QColor()};
      }
      std::optional<bool> bubbleColors(const QString& objectName, QColor& fill, QColor& border) const override {
        if (!playStencilBubbleColors(objectName, fill, border)) return false;
        border = fill;
        return true;
      }
      // windows.css .tooltip: the menu's sheet in the white rule, 8px corners.
      void restyleTip(TipFrame& l, bool) const override {
        const PsTokens& t = playStencilTokensNow();
        l.box = t.menu;
        l.edge = t.ruleHi;
        l.edgePx = 1;
        l.radius = 8;
        l.font.setFamilies(psFaces());
      }
      QColor ink(Ink which, bool) const override {
        const PsTokens& t = playStencilTokensNow();
        switch (which) {
          case Ink::IMAGE_INFO: case Ink::EMPTY_WORDS: return t.muted;
          case Ink::PROJECT_NAME: case Ink::TILE_WORDS: case Ink::TILE_WORDS_LIT: case Ink::PICKED_ROW_WORDS: case Ink::HOT_ROW_WORDS:
          case Ink::FIELD_FOCUS: case Ink::OPEN_KEY: case Ink::DROP_GLOW: return t.ink;
          case Ink::REMOVE_KEY: return t.dangerGlyph;
          default: return QColor();
        }
      }
      QColor rowWash(bool picked, const QPalette&) const override { return picked ? playStencilTokensNow().litFoot : playStencilTokensNow().rowHot; }
      std::pair<QColor, int> rowRing() const override { return {playStencilTokensNow().ruleHi, 1}; }
      ThumbInk thumbInk() const override { return {playStencilTokensNow().ruleHi, playStencilTokensNow().ink, QColor(), QColor()}; }
      CaptionLook captionLook() const override { return {true, 12, 0.72, false, 600}; }   // ground.css: 12px 600 capitals, .06em
      std::optional<SwatchLook> swatchLook() const override { return SwatchLook{playStencilTokensNow().well, playStencilTokensNow().rule, 6}; }
      bool paintCheckBox(QPainter& p, const QRectF& box, bool on, bool hot) const override {
        const PsTokens& t = playStencilTokensNow();
        p.setPen(QPen(on || hot ? t.ink : t.ruleHi, 1));
        p.setBrush(t.well);
        p.drawRoundedRect(box.adjusted(0.5, 0.5, -0.5, -0.5), 4, 4);
        if (on) paintMenuTick(p, box, t.ink);
        return true;
      }
      QColor rowOpenBar() const override { return playStencilTokensNow().ink; }
      // windows.css .tip-key: faint white glass in the bright rule, 5px corners.
      QColor paintRowKey(QPainter& p, const QRectF& chip, bool hot) const override {
        const PsTokens& t = playStencilTokensNow();
        p.setPen(QPen(hot ? t.ink : t.ruleHi, 1));
        p.setBrush(down(hot ? t.keyHotTop : t.keyTop, hot ? t.keyHotFoot : t.keyFoot));
        p.drawRoundedRect(chip.adjusted(0.5, 0.5, -0.5, -0.5), 5, 5);
        return t.ink;
      }
      DangerRowLook dangerRowLook() const override { return {{}, {}, {}, playStencilTokensNow().danger, true}; }   // windows.css .is-danger
      QColor attachRemoveInk() const override { return playStencilTokensNow().ink; }
      QColor hotControlGlyph() const override { return playStencilTokensNow().ink; }
      QColor chatHeaderGlyph(const stencil::gui::Palette&) const override { return playStencilTokensNow().ink; }
      QColor hotRowGlyph() const override { return playStencilTokensNow().ink; }
      std::pair<QImage, QSize> keycapImage(const QString& label, bool joiner, qreal px, qreal dpr, const QColor& ink) const override {
        const PsTokens& t = playStencilTokensNow();
        const QColor face = t.pale && !t.dark ? QColor(51, 55, 63, 20) : QColor(255, 255, 255, 31);   // windows.css .tip-key
        return framedKeycapImage(label, joiner, px, dpr, {face, t.ruleHi, t.ink, ink, QColor(), QColor(), 5, psFaces()});
      }
      std::optional<ToastInks> toastInks() const override {
        const PsTokens& t = playStencilTokensNow();
        return ToastInks{rwOver(t.menu, t.deep), t.ink, t.ruleHi, t.ink, t.danger, 8};
      }
      // tiles.css .oi-tab: muted words, the ink hovered, chosen the ink over a white underline; both lit on --ps-shine.
      std::optional<TabInks> tabInks() const override {
        const PsTokens& t = playStencilTokensNow();
        return TabInks{t.muted, t.ink, t.ink, t.ink, QColor(0, 0, 0, 0), t.ink, psFaces(), 0, playStencilShine(), 0};
      }
      // tiles.css .idle-create-btn: the key's glass in its bright rule, 8px corners; hovered the hot glass in the ink's rule.
      std::optional<IdleFace> idleFace(bool hot, int iconPx, qreal dpr, double) const override {
        const PsTokens& t = playStencilTokensNow();
        return IdleFace{down(hot ? t.keyHotTop : t.keyTop, hot ? t.keyHotFoot : t.keyFoot), hot ? t.ink : t.ruleHi, t.ink, 8,
                        playStencilIdleGlyph(hot, iconPx, dpr), psFaces(),
                        hot ? CssShadow{{}, t.glow.red() < 128 ? 10.0 : 12.0, 0, t.glow, 8} : CssShadow{}};   // --ps-glow
      }
    };

    const SkinLookStrategy& playStencilLook() {
      static const PlayStencilLookStrategy look;
      return look;
    }
  }  // namespace

  PlayStencilFrames* playStencilFrames() { return skinFrames<PlayStencilFrames>().data(); }

  void applyPlayStencilLook(bool isOn) { applyFramedLook<PlayStencilFrames>(&playStencilLook(), isOn); }

}  // namespace stencil::support
