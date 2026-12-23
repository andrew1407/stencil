#pragma once
// A session skin as the restyle sees it (browser: the skin's tokens.css, its icons and its toggle): its
// palette, the base tokens it repaints, its icons, its sheet, its mark, its particle stops and its traits.
// One look is installed at a time; the default answers for the theme's own.
#include "../look/Look.hpp"
#include "SkinTraits.hpp"
#include "../cssShadow/box.hpp"
#include "../cssShadow/textRun.hpp"
#include "theme.hpp"

#include <QBrush>
#include <QColor>
#include <QStringList>
#include <QFont>
#include <QMargins>
#include <QPalette>
#include <QIcon>
#include <QPixmap>
#include <QRect>
#include <QImage>
#include <QString>
#include <functional>
#include <optional>
#include <utility>

class QPainter;

namespace stencil::support {

  // The canvas hover tooltip's box (browser css/components/controls.css .tooltip and .tooltip-table): the theme's
  // tokens fill it, a skin's look lays its own .tooltip rule on it (restyleTip).
  struct TipFrame {
    QColor box, edge;          // the box's ground and its rim (--bg-tooltip, --border-tooltip)
    QColor th, td;             // the header and body cells' grounds
    QColor thInk, tdInk;       // their words (--text-tt-header, --text-tooltip)
    QColor grid;               // the 1px cell lines (--border-tooltip)
    QColor muted, shadow;      // the Shift hint's ink; the box-shadow's colour
    qreal edgePx = 2;          // the box's rim, px; 0 = none
    qreal radius = 6;          // px
    QMargins pad;              // the box's padding round the table, px
    int shadowY = 4, shadowBlur = 12;   // box-shadow: 0 Y BLUR; a blur of 0 = no shadow
    int glowRoom = 0;          // px round the box for a skin's own light (retrowave's tube glow); 0 = none
    QFont font;                // the table's 15px face; a cell's bold is this one at Bold
  };

  // Where a type has an empty value (an invalid colour, an empty string, a null image) it answers "the theme's own";
  // where it has none, the answer is std::optional.
  class SkinLookStrategy {
   public:
    // The mark as the skin draws it, `ink` the colour iconFromMarkup paints it in.
    struct LogoArt { QString svg; QColor ink; };
    // The panel grip's ink at rest and lit.
    // `square`: flat bars and no corner dots (webcore's grips).
    struct GripInk { QColor rest; QColor lit; bool square = false; };
    // The chat's surfaces a skin may write its own sheet for (browser each skin's chat.css and windows.css).
    enum class ChatSheet { DOCK, DOCK_LIGHTS, CARDS, CARDS_SWAPPED, SUGGEST_CHIP, ROW_MENU_BUTTON, PLACEMENT_ACTIVE, JUMP_BUTTON,
                           THUMB_PREVIEW, ATTACH_CHIP };
    // The console's screen (browser each skin's windows.css .console-out): its echo, its ink, a muted line and its
    // ground, each invalid where the theme's own stands; `framed`: the shell is built round a bevelled black field.
    struct ConsoleLook { QColor accent, ink, muted, screen; bool framed = false; };
    // How a tab row paints (UnderlineTabBar): the theme's sliding underline, or the skin's own tabs.
    enum class TabLook { UNDERLINE, BEVEL, GLASS, NEON };

    virtual ~SkinLookStrategy() = default;
    virtual const SkinTraits& traits() const = 0;
    // The hand-painted chrome's palette; nullopt where the theme's own stands.
    virtual std::optional<stencil::gui::Palette> palette(bool dark) const = 0;
    // A base theme token as the skin repaints it (browser: `--bg-keywords: var(--aq-window)`); invalid where it leaves it alone.
    virtual QColor token(const char* css, bool dark) const = 0;
    // A glyph's markup — a complete <svg> with its colour baked in, or inner markup in currentColor — or empty to
    // fall through to the line-art.
    virtual QString iconSvg(const QString& name) const = 0;
    // The same glyph as a raster, `scale` device pixels a 1/16 of its side; null for an unknown name.
    virtual QImage iconImage(const QString& name, bool dark, int scale) const = 0;
    // A baked glyph document (posed or at rest) in the skin's own dead art; empty where the generic disabled glyph stands.
    virtual QString deadIconSvg(const QString&) const { return QString(); }
    // A dead key keeps the skin's own dead glyph art rather than its words' ink (destiny's pewter, webcore's relief, aqua's grey).
    virtual bool ownsDeadGlyphs() const { return false; }
    // A hovered menu row's glyph ink, its moving frames too; invalid where the row keeps the rest ink.
    virtual QColor hotRowGlyph() const { return QColor(); }
    // The chat header's glyphs and an unchosen dock key's: panel.css .chat-hbtn --text-muted, a skin's own over it.
    virtual QColor chatHeaderGlyph(const stencil::gui::Palette& pal) const { return pal.textMuted; }
    // A hovered selector's glyph ink (tiles.css :hover .ic); invalid where it keeps its rest ink.
    virtual QColor hotControlGlyph() const { return QColor(); }
    // A remove row. `sheet` draws it whole: rules appended to its menu (QMenu::item:default…), `glyph` and `hotGlyph` its
    // line art at rest and hovered. Else `ink` is its resting words alone, `inkGlyph` its line art in them too.
    struct DangerRowLook { QString sheet; QColor glyph, hotGlyph, ink; bool inkGlyph = false; };
    virtual DangerRowLook dangerRowLook() const { return {}; }
    // The app sheet in this look; empty where the theme's own (gui::buildStylesheet) stands.
    virtual QString stylesheet(bool dark, const QString& accentKey) const = 0;
    // A chat surface's sheet in this look, from the theme's palette; nullopt where the theme's own stands, empty
    // where the skin's overlay rule does.
    virtual std::optional<QString> chatSheet(ChatSheet, const stencil::gui::Palette&) const { return std::nullopt; }
    // The skin's own mark; nullopt where the theme's painted S-mark stands.
    virtual std::optional<LogoArt> logoArt(const QColor& accent, bool dark) const = 0;
    // The particle cloud's two stops (browser --dust-accent / --dust-accent-2).
    virtual std::pair<QColor, QColor> particleStops(const QColor& accent, const stencil::gui::Palette& pal, bool dark) const = 0;
    virtual GripInk gripInk(const stencil::gui::Palette& pal, bool dark) const = 0;
    // The ink the action and toolbar glyphs are drawn in.
    virtual QColor iconInk(const stencil::gui::Palette& pal, bool) const { return pal.textMain; }
    // Every mode and state of a glyph as the skin draws them, into an empty icon: false, adding none, leaves the icon
    // set to bake it. And what they depend on beyond the request, for the icon cache's key.
    virtual bool addIconStates(QIcon*, const QString&, int, qreal, int) const { return false; }
    // A toolbar tool's glyph (name, danger, px, dpr) where the skin draws it apart from other buttons; null for the usual.
    virtual QIcon toolIcon(const QString&, bool, int, qreal) const { return QIcon(); }
    // A hover-motion frame of posed line-art markup in the skin's own glyph art (tool: -1 not a toolbar tool, 0 a
    // tool, 1 a danger tool); null for the usual line art.
    virtual QIcon posedIcon(const QString&, int, qreal, int, int) const { return QIcon(); }
    virtual QString iconKey() const { return QString(); }
    // A control's glyph as the skin draws it, where the control's state is more than Qt's (a chosen tile that is
    // not checked); false leaves it to the style.
    virtual bool drawItemPixmap(QPainter*, const QRect&, int, const QPixmap&) const { return false; }
    // The radius a control's hover sweep is cut round to, where the skin rounds it past its own; < 0 keeps the control's.
    virtual qreal shimmerRadius(const QWidget*) const { return -1; }
    virtual ConsoleLook consoleLook() const { return {}; }
    virtual TabLook tabLook() const { return TabLook::UNDERLINE; }
    // The skin's .oi-tab on the UNDERLINE strip: no hover pill, the chosen tab washed from below over a square line.
    // `litWords` the text-shadow under the hovered and chosen tab's words; `weight` the words' (0: the strip's 500).
    struct TabInks {
      QColor idle, hover, hoverGlyph, chosen, wash, line;
      QStringList families;
      qreal spacingEm = 0;
      QVector<TextShadow> litWords;
      int weight = 0;
    };
    virtual std::optional<TabInks> tabInks() const { return std::nullopt; }
    // The skin's .notify-toast: its face, ink and rim; a kept or info notice's glyph in `glyph`, a failed one's in `failGlyph`.
    struct ToastInks { QColor face, ink, rim, glyph, failGlyph; int radius = 0; };
    virtual std::optional<ToastInks> toastInks() const { return std::nullopt; }
    // The skin's .tooltip rule laid on the theme's box (browser each skin's notices.css / windows.css).
    virtual void restyleTip(TipFrame&, bool) const {}
    // The skin's own light on that box: `over` false under it (a glow), true over the finished table (a tube).
    virtual void paintTipLight(QPainter&, const QRect&, bool) const {}
    // The chat's splitter at rest and lit; nullopt where the theme's border and accent stand.
    virtual std::optional<GripInk> chatSplitterInk(const stencil::gui::Palette&, bool) const { return std::nullopt; }
    // The status bar's hints pill (browser backdrop.css .hints-btn); empty where the theme's own stands.
    virtual QString statusHintSheet() const { return QString(); }
    // A chat bubble's fill and border by its card's object name: whether it has one; nullopt where the theme's own stand.
    virtual std::optional<bool> bubbleColors(const QString&, QColor&, QColor&) const { return std::nullopt; }

    // The words and marks a skin inks itself (browser each skin's tiles.css, ground.css); invalid where the theme's stand.
    // HOT_ROW_WORDS: a pop-up list row's words hovered or chosen, which its glyph follows (searchComboList::item:hover);
    // FIELD_FOCUS: a focused field's frame where the skin's is not the accent (creed's gold); OPEN_KEY / REMOVE_KEY: the glyph
    // on a row's open and remove keys (creed windows.css #links-modal-overlay: gold, and a pale red cross).
    enum class Ink { PICKED_ROW_WORDS, EMPTY_WORDS, PROJECT_NAME, IMAGE_INFO, TILE_WORDS, TILE_WORDS_LIT, GLYPH, DROP_GLOW, HOT_ROW_WORDS,
                     FIELD_FOCUS, OPEN_KEY, REMOVE_KEY };
    virtual QColor ink(Ink, bool) const { return QColor(); }
    // A point row's wash, picked or under the pointer; invalid where the theme's accent wash stands.
    virtual QColor rowWash(bool, const QPalette&) const { return QColor(); }
    // The scrollbar pill's thumb at rest and lit, and a tube's ground and ring; invalid where the theme's stand.
    struct ThumbInk { QColor rest, hot, tubeGround, tubeRing; };
    virtual ThumbInk thumbInk() const { return {}; }
    // A section caption: capitals, its px, its letter spacing, whether the heavy face's sheet wears it, and lower case.
    struct CaptionLook { bool upper = true; double px = 9.5; double spacing = 0.8; bool heavy = false; int weight = 700; bool lower = false; };
    virtual CaptionLook captionLook() const { return {}; }
    // A colour swatch's well, its rim (alpha carried) and corner radius in px; nullopt where the theme's input stands.
    struct SwatchLook { QColor well, rim; int radius = 0; };
    virtual std::optional<SwatchLook> swatchLook() const { return std::nullopt; }
    // The empty canvas's card as a tile (tiles.css .idle-create-btn): its face, rim, corner, words, face and
    // `iconPx` glyph at `dpr`; nullopt where the theme's dashed card stands.
    // shadow: the tile's outer box-shadow (a glow round the rim, or a drop under it); an invalid colour = none.
    // rimPx: the rim's width; light: the tile's own light over its body (a neon tube); wordsGlow: under its words.
    struct IdleFace {
      QBrush fill; QColor rim, ink; qreal radius = 0; QImage glyph; QStringList families; CssShadow shadow = {}; qreal rimPx = 1;
      std::function<void(QPainter&, const QRectF&)> light = {};
      std::function<void(QPainter&, const QRectF&, const QString&, const QFont&)> wordsGlow = {};
    };
    // `glyphMs` >= 0 poses the glyph that far into its hover motion (iconMotion.json "image"); < 0 is its rest.
    virtual std::optional<IdleFace> idleFace(bool, int, qreal, double) const { return std::nullopt; }
    // The chat body's inset in its dock: a QSS border a layout cannot see, or a rim its bubbles keep inside.
    virtual QMargins chatBodyMargins() const { return QMargins(1, 0, 1, 1); }   // #chatBody's 1px sides and foot (chatSheets.cpp)
    // A modal's title strip padding; nullopt where the dialog's own pads stand.
    virtual std::optional<QMargins> modalHeaderMargins() const { return std::nullopt; }
    // The drop hint's 14px lamp; null where the theme's muted glyph stands.
    virtual QPixmap hintBulb(qreal) const { return QPixmap(); }
    // A keycap as the skin's art, `px` its type, `ink` the key's ink (a joiner's own); null where the theme paints its cap.
    virtual std::pair<QImage, QSize> keycapImage(const QString&, bool, qreal, qreal, const QColor&) const { return {}; }
    // The hovered mark, `rise` 0..1 and its glow's `breath` 0..1, painted whole by the skin; false leaves the theme's beat.
    virtual bool paintMarkHover(QPainter&, const QPixmap&, const QPointF&, const QSizeF&, qreal, qreal) const { return false; }
    // A menu row's check box as the skin draws it; false draws the theme's.
    virtual bool paintCheckBox(QPainter&, const QRectF&, bool /*on*/, bool /*hot: its row under the pointer*/) const { return false; }
    // A list row ruled by the sheet alone (tiles.css .project-row), the open one marked by this 3px left bar; invalid = the theme's edge.
    virtual QColor rowOpenBar() const { return QColor(); }
    // A row's "…" as the skin's key, `hot` under the pointer; the dots' ink, invalid = the theme's chip.
    virtual QColor paintRowKey(QPainter&, const QRectF&, bool) const { return QColor(); }
    // The ring round a menu row's keys while the row is under the pointer, the caps' corner px; invalid = no ring.
    virtual std::pair<QColor, qreal> hotKeyRing() const { return {QColor(), 0}; }
    // rows.css .row-highlighted: the ring inside a table row under the pointer, its px; invalid = the accent.
    virtual std::pair<QColor, int> rowRing() const { return {QColor(), 2}; }
    // A pictogram on a control the skin dresses as a filled key (its tile's on-colour); invalid = the glyph ink.
    virtual QColor keyGlyph(const QWidget*) const { return QColor(); }
    // The × on a queued attachment's key (composer.css .chat-attach-remove); invalid = the neon, else the muted ink.
    virtual QColor attachRemoveInk() const { return QColor(); }
    // That key's box, its border inside (vice's wide 34×23, webcore's 18×16).
    virtual QSize attachRemoveSize() const { return QSize(23, 23); }
    // The chat header's padding (.chat-header 5px 8px), its bottom past the rule a sheet paints over it.
    virtual QMargins chatHeaderPad() const { return QMargins(8, 5, 8, 6); }
    // A keyword chip's neon for `accent`.
    virtual QColor chipNeon(const QColor& accent, bool) const { return accent; }
  };

  // The theme's own answers: no skin palette, tokens, icons, sheet or mark; the accent and the key ink.
  class DefaultLookStrategy : public SkinLookStrategy {
   public:
    const SkinTraits& traits() const override { return DEFAULT_TRAITS; }
    std::optional<stencil::gui::Palette> palette(bool) const override { return std::nullopt; }
    QColor token(const char*, bool) const override { return QColor(); }
    QString iconSvg(const QString&) const override { return QString(); }
    QImage iconImage(const QString&, bool, int) const override { return QImage(); }
    QString stylesheet(bool, const QString&) const override { return QString(); }
    std::optional<LogoArt> logoArt(const QColor&, bool) const override { return std::nullopt; }
    std::pair<QColor, QColor> particleStops(const QColor&, const stencil::gui::Palette& pal, bool) const override {
      return {pal.accent, pal.textKey};
    }
    GripInk gripInk(const stencil::gui::Palette& pal, bool) const override { return {pal.borderMain, pal.accent}; }
  };

  namespace detail {
    struct SkinLookState { const SkinLookStrategy* look = nullptr; };
    inline const SkinLookStrategy*& skinLookState() { return lookSlot<SkinLookState>().look; }
  }  // namespace detail

  inline const SkinLookStrategy& defaultLook() { static const DefaultLookStrategy look; return look; }
  inline const SkinLookStrategy& skinLook() { return detail::skinLookState() ? *detail::skinLookState() : defaultLook(); }
  // Null takes the default back.
  inline void installSkinLook(const SkinLookStrategy* look) { detail::skinLookState() = look; }
  inline const SkinTraits& skinTraits() { return skinLook().traits(); }


}  // namespace stencil::support
