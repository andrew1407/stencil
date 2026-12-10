#include "config.hpp"
#include "../sheets/chatSheets.hpp"
#include "frames.hpp"
#include "icons.hpp"
#include "../icon/iconSet.hpp"
#include "sheet.hpp"
#include "inks.hpp"
#include "../skin/framedLook.hpp"
#include "../skin/skinAppliers.hpp"
#include "../logo/breathingMark.hpp"

#include <QHash>
#include <QLinearGradient>

namespace stencil::support {

  namespace {
    QStringList creedFaces() {
      return {QStringLiteral("Myriad Pro"), QStringLiteral("Segoe UI"), QStringLiteral("Gill Sans"), QStringLiteral("Helvetica Neue")};
    }
    // tokens.css --cr-cap (--cr-cap-hot under the pointer): the keycap's dark fill, top to foot.
    void capStops(QLinearGradient& g, bool hot) {
      g.setColorAt(0, hot ? QColor(40, 52, 46, 242) : QColor(22, 34, 34, 235));
      g.setColorAt(1, hot ? QColor(10, 16, 14, 242) : QColor(4, 10, 11, 235));
    }

    // Not still (browser creed/toggle.js declares no `still`): the line-art mimes as it does; the mark's crest glows
    // gold under the pointer; captions are light spaced capitals.
    constexpr SkinTraits creedTraits() {
      SkinTraits t;
      t.isLogoStill = true;
      t.logoHoverScale = 1.06;   // ground.css .app-logo-wrap.logo-hover: scale(1.06)
      t.markRiseMs = 250;        // .app-logo: transform 0.25s ease-out
      t.markBreathMs = 2000;     // cr-sync-breathe 2s
      t.isLensAllowed = false;
      t.hasChatTail = false;   // windows.css .chat-msg::before, ::after none: a bubble has no tail
      t.isGroundSeeThrough = true;   // ground.css: an empty canvas is the panel's glass, no page drawn on it
      t.isInfoInkMuted = false;   // ground.css: the title in the ink, the size readout in --cr-muted
      t.chatRetryEdgePx = 23;   // panel.css .chat-hbtn, a keycap under tiles.css
      t.hasPlainDangerRow = true;   // windows.css: Remove in the menu's ink, its hover the danger wash
      t.dangerRowWashPct = 75;
      t.chatScrimArgb = 0x8c0a2226;   // tokens.css --cr-scrim, its dark sea at 55%
      t.toastRadiusPx = 2;
      t.pagePadPx = 20;          // the page's own 20px round the panels (layout .container)
      t.controlsPadX = 10;       // the panel's 1px frame and .controls' 15px, less the bar's 6
      t.controlsPadBottom = 19;  // .controls' 12px foot, the frame and the 12px gap below, less the bar's 6
      t.menuRightPadPx = CTX_ROW_RIGHT_PAD_PX;
      t.hasInkedMenuJoiners = true;   // windows.css: the menu's :is(*) inherit outranks .tip-plus
      t.menuKeyGapPx = 18;       // .ctx-item's 8px gap and .ctx-hotkey's 10px pad
      t.menuIconPadPx = 14;      // .ctx-item: the label 24px past its icon's 14px inset
      t.chatPanelRadiusPx = 2;
      t.menuKeyRowLiftPx = 10;
      t.isWrapperClipped = true;
      return t;
    }
    inline constexpr SkinTraits CREED_TRAITS = creedTraits();

    class CreedLookStrategy final : public DefaultLookStrategy {
     public:
      const SkinTraits& traits() const override { return CREED_TRAITS; }
      std::optional<stencil::gui::Palette> palette(bool dark) const override { return creedPalette(dark); }
      QColor token(const char* css, bool dark) const override { return creedToken(css, dark); }
      QString stylesheet(bool dark, const QString& accentKey) const override { return buildCreedStylesheet(dark, accentKey); }
      // ground.css .app-logo: drop-shadow(0 2px 4px black 50%) at rest; cr-sync-breathe between 3px of pale gold and 11px.
      bool paintMarkHover(QPainter& p, const QPixmap& pm, const QPointF& c, const QSizeF& mark, qreal rise, qreal breath) const override {
        paintBreathingMark(p, pm, c, mark, rise, breath,
                           {QColor(0, 0, 0, 128), 4, 2, QColor(233, 215, 122, 115), QColor(246, 230, 150, 242), 3, 11, CREED_TRAITS.logoHoverScale});
        return true;
      }
      std::optional<QString> chatSheet(ChatSheet which, const stencil::gui::Palette&) const override {
        switch (which) {
          case ChatSheet::CARDS: return creedChatCardSheet(false);
          case ChatSheet::CARDS_SWAPPED: return creedChatCardSheet(true);
          case ChatSheet::DOCK: return creedChatDockSheet();
          case ChatSheet::PLACEMENT_ACTIVE: return creedPlacementActiveSheet();
          case ChatSheet::ATTACH_CHIP: return attachChipRules(QColor(Qt::transparent), creedTokensNow().rule, creedTokensNow().ink, QColor());
          case ChatSheet::SUGGEST_CHIP: return QString();   // the overlay's keycap
          case ChatSheet::JUMP_BUTTON:   // ground.css #chat-jump-top: the round lens, its rim white-gold hovered
            return QStringLiteral("QToolButton{border:1px solid %1;border-radius:14px;"
                                  "background:qradialgradient(cx:0.5,cy:0.5,radius:0.71,fx:0.5,fy:0.5,stop:0 #101a1a,stop:0.55 #101a1a,stop:1 #020607);}"
                                  "QToolButton:hover{border-color:#fff6d2;}").arg(creedTokensNow().rim.name());
          case ChatSheet::ROW_MENU_BUTTON: {   // ground.css .chat-row-menu-btn: a round lens in the gold rim
            const QColor rim = creedTokensNow().rim;
            return QStringLiteral("QToolButton{padding:1px;border:1px solid rgba(%1,%2,%3,%4);border-radius:10px;"
                                  "background:qradialgradient(cx:0.5,cy:0.5,radius:0.71,fx:0.5,fy:0.5,stop:0 #0d1819,stop:0.55 #0d1819,stop:1 #030809);}"
                                  "QToolButton:hover{border-color:#fff6d2;}")
                .arg(rim.red()).arg(rim.green()).arg(rim.blue()).arg(rim.alphaF());
          }
          default: return std::nullopt;
        }
      }
      // logo.js: the crest's glow in the accent, the gold crest and frame the mark's own.
      QColor markGlow(const QColor&) const override { return creedTokensNow().gold; }   // ground.css .logo-hover: --cr-gold
      std::optional<LogoArt> logoArt(const QColor& accent, bool) const override { return LogoArt{creedLogoSvg(accent), QColor()}; }
      // tokens.css --dust-accent / --dust-accent-alt: the pale mote and the gold.
      std::pair<QColor, QColor> particleStops(const QColor& accent, const stencil::gui::Palette&, bool dark) const override {
        const CreedTokens t = creedTokens(accent, dark, isCreedTurned(accent));
        return {t.mote, t.gold};
      }
      // resize.css: a grip rests in --border-main and lights in --accent.
      GripInk gripInk(const stencil::gui::Palette& pal, bool) const override { return {creedTokensNow().rule, pal.accent}; }
      QColor iconInk(const stencil::gui::Palette&, bool) const override { return Qt::white; }
      bool addIconStates(QIcon* icon, const QString& name, int size, qreal dpr, int gap) const override {
        return addCreedIconStates(icon, name, size, dpr, gap);
      }
      QIcon toolIcon(const QString& name, bool danger, int px, qreal dpr) const override {
        static QHash<QString, QIcon> rings;   // bounded: the toolbar's names x danger x dpr x the accent's inks
        const QString key = name + (danger ? "!" : "") + QString::number(px) + '@' + QString::number(dpr) + iconKey();
        if (!rings.contains(key)) rings.insert(key, creedRingIcon(name, danger, px, dpr));
        const QIcon ring = rings.value(key);
        // Re-traced on every hand-out: the trace index is an LRU, and a ring outlives its entry.
        if (!ring.isNull()) stencil::gui::traceIcon(ring, {name, Qt::white, px, dpr, 0, danger ? 1 : 0});
        return ring;
      }
      QIcon posedIcon(const QString& inner, int size, qreal dpr, int gap, int tool) const override {
        if (tool >= 0) return creedRingMarkupIcon(inner, tool == 1, size, dpr);
        QIcon icon;
        addCreedMarkupStates(&icon, inner, size, dpr, gap);
        return icon;
      }
      QString iconKey() const override { return QStringLiteral("creed") + creedTokensNow().dim.name(QColor::HexArgb); }
      ConsoleLook consoleLook() const override {
        const CreedTokens& t = creedTokensNow();
        return {t.gold, t.ink, t.muted, QColor()};
      }
      std::optional<bool> bubbleColors(const QString& objectName, QColor& fill, QColor& border) const override {
        // windows.css .chat-msg::before none: the outline triangle goes, every tail is its fill alone.
        if (!creedBubbleColors(objectName, fill, border)) return false;
        border = fill;
        return true;
      }
      // windows.css .tooltip: the menu's glass in the gold frame, 2px corners, the game's face.
      void restyleTip(TipFrame& l, bool) const override {
        const CreedTokens& t = creedTokensNow();
        l.box = t.menu;
        l.edge = t.frame;
        l.edgePx = 1;
        l.radius = 2;
        l.font.setFamilies(creedFaces());
      }
      QColor ink(Ink which, bool) const override {
        const CreedTokens& t = creedTokensNow();
        switch (which) {
          case Ink::IMAGE_INFO: case Ink::EMPTY_WORDS: return t.muted;
          case Ink::PROJECT_NAME: case Ink::TILE_WORDS: return t.ink;
          case Ink::TILE_WORDS_LIT: case Ink::PICKED_ROW_WORDS: case Ink::HOT_ROW_WORDS: return t.goldInk;
          case Ink::FIELD_FOCUS: return t.frame;
          case Ink::OPEN_KEY: return t.gold;
          case Ink::REMOVE_KEY: return QColor(0xf2, 0xb0, 0xa2);   // the row bin's pale red (ground.css .del-pt-btn)
          case Ink::DROP_GLOW: return t.gold;
          default: return QColor();
        }
      }
      QColor rowWash(bool picked, const QPalette&) const override { return picked ? creedTokensNow().goldDeep : QColor(255, 255, 255, 41); }
      std::pair<QColor, int> rowRing() const override { return {creedTokensNow().rimHot, 1}; }
      ThumbInk thumbInk() const override { return {creedTokensNow().ruleHi, creedTokensNow().ink, QColor(), QColor()}; }
      CaptionLook captionLook() const override { return {true, 9.5, 2.85, false, 400}; }   // ground.css: light capitals, .3em apart
      // tiles.css input[type="color"]: the sunk well in the pale rule, its corners 2px.
      std::optional<SwatchLook> swatchLook() const override { return SwatchLook{creedTokensNow().well, creedTokensNow().ruleHi, 2}; }
      // windows.css .ctx-check: a pale box and tick at rest; its row hovered, the gold frame and a gold tick.
      bool paintCheckBox(QPainter& p, const QRectF& box, bool on, bool hot) const override {
        const CreedTokens& t = creedTokensNow();
        p.setPen(QPen(hot ? t.frame : (on ? QColor(241, 247, 246, 179) : t.ruleHi), 1));
        p.setBrush(t.well);
        p.drawRoundedRect(box.adjusted(0.5, 0.5, -0.5, -0.5), 2, 2);
        if (on) paintMenuTick(p, box, hot ? t.gold : QColor("#f1f7f6"));
        return true;
      }
      QColor rowOpenBar() const override { return creedTokensNow().gold; }
      // tiles.css: the key prompt's dark cap in its gold rim, brighter hovered (qss/creed/tiles.qss QPushButton).
      QColor paintRowKey(QPainter& p, const QRectF& chip, bool hot) const override {
        const CreedTokens& t = creedTokensNow();
        QLinearGradient cap(chip.topLeft(), chip.bottomLeft());
        capStops(cap, hot);
        p.setPen(QPen(hot ? t.rimHot : t.rim, 1.5));
        p.setBrush(cap);
        p.drawRoundedRect(chip.adjusted(0.75, 0.75, -0.75, -0.75), 5, 5);
        return Qt::white;
      }
      DangerRowLook dangerRowLook() const override { return {{}, {}, {}, QColor("#f2b0a2"), true}; }   // windows.css .is-danger
      QColor attachRemoveInk() const override { return QColor(Qt::white); }
      QColor hotControlGlyph() const override { return creedTokensNow().gold; }
      QColor chatHeaderGlyph(const stencil::gui::Palette&) const override { return creedTokensNow().gold; }
      QColor hotRowGlyph() const override { return creedTokensNow().goldInk; }   // windows.css: the row's words and glyph in pale gold
      std::pair<QImage, QSize> keycapImage(const QString& label, bool joiner, qreal px, qreal dpr, const QColor& ink) const override {
        const CreedTokens& t = creedTokensNow();
        return framedKeycapImage(label, joiner, px, dpr, {QColor(4, 14, 16, 191), t.frame, t.gold, ink, QColor(0, 0, 0, 128), QColor(), 4, creedFaces()});
      }
      std::optional<ToastInks> toastInks() const override {   // windows.css .notify-toast: the glass in a gold rule
        const CreedTokens& t = creedTokensNow();
        return ToastInks{t.menu, t.ink, t.frame, t.gold, t.danger, 2};
      }
      // tiles.css .oi-tab: muted words, white hovered (the glyph gold), chosen pale gold over a gold wash and line.
      std::optional<TabInks> tabInks() const override {
        const CreedTokens& t = creedTokensNow();
        return TabInks{t.muted, t.ink, t.gold, t.goldInk, QColor(233, 215, 122, 46), t.gold, creedFaces(), 0, {}, 0};
      }
      // tiles.css .idle-create-btn: the keycap (--cr-cap) in its gold rim, 5px corners, white line-art; under the pointer the
      // rim glows and the glyph and words turn gold with the toolbar's hot glyph halo (user report).
      std::optional<IdleFace> idleFace(bool hot, int iconPx, qreal dpr, double glyphMs) const override {
        const CreedTokens& t = creedTokensNow();
        QLinearGradient fill(0, 0, 0, 1);
        fill.setCoordinateMode(QGradient::ObjectBoundingMode);
        capStops(fill, hot);
        return IdleFace{fill, hot ? t.rimHot : t.rim, hot ? t.gold : QColor(Qt::white), 5, creedIdleGlyph(hot, iconPx, dpr, glyphMs), creedFaces(),
                        hot ? CssShadow{{}, 9, 0, QColor(240, 222, 130, 128), 5} : CssShadow{}};
      }
    };

    const SkinLookStrategy& creedLook() {
      static const CreedLookStrategy look;
      return look;
    }
  }  // namespace

  CreedFrames* creedFrames() { return skinFrames<CreedFrames>().data(); }

  void applyCreedLook(bool isOn) { applyFramedLook<CreedFrames>(&creedLook(), isOn); }

}  // namespace stencil::support
