#include "map.hpp"
#include "../sheets/chatSheets.hpp"
#include "frames.hpp"
#include "icons.hpp"
#include "sheet.hpp"
#include "inks.hpp"
#include "mark.hpp"
#include "paint.hpp"
#include "text.hpp"
#include "../skin/framedLook.hpp"
#include "../skin/skinAppliers.hpp"
#include "../skinPrefs.hpp"

#include <QAbstractButton>
#include <QPainter>
#include <QStyle>

namespace stencil::support {

  namespace {
    class ViceLookStrategy final : public DefaultLookStrategy {
     public:
      const SkinTraits& traits() const override { return VICE_TRAITS; }
      std::optional<stencil::gui::Palette> palette(bool dark) const override { return vicePalette(dark); }
      QColor token(const char* css, bool dark) const override { return viceToken(css, dark); }
      QString iconSvg(const QString& name) const override { return viceIconSvg(name); }
      QImage iconImage(const QString& name, bool, int scale) const override { return viceIconImage(name, scale); }
      QString stylesheet(bool dark, const QString& accentKey) const override { return buildViceStylesheet(dark, accentKey); }
      QColor attachRemoveInk() const override { return viceTokensNow().ink; }
      // windows.css .is-danger: pink as every row; hovered, the slanted bar in --danger and the words in --vc-ink.
      DangerRowLook dangerRowLook() const override {
        const ViceTokens& t = viceTokensNow();
        return {QStringLiteral("\nQMenu::item:default{color:%1;}\nQMenu::item:default:selected,QMenu[accentRows=\"true\"]::item:default:selected"
                               "{color:%2;border-image:url(%3) 0 0 0 0 stretch stretch;}")
                    .arg(t.pink.name(), t.ink.name(), viceBarImagePath(t.danger)),
                t.pink, t.ink, {}, false};
      }
      QColor chatHeaderGlyph(const stencil::gui::Palette& pal) const override { return pal.textMain; }   // its .chat-hbtn in the words' ink
      QSize attachRemoveSize() const override { return QSize(34, 23); }
      QMargins chatHeaderPad() const override { return QMargins(8, 5, 8, 7); }   // over its 2px rule
      std::optional<QString> chatSheet(ChatSheet which, const stencil::gui::Palette&) const override {
        switch (which) {
          case ChatSheet::DOCK: return viceChatDockSheet();
          case ChatSheet::CARDS: return viceChatCardSheet(false);
          case ChatSheet::CARDS_SWAPPED: return viceChatCardSheet(true);
          // windows.css: a black pill, rimless, its thumbnail bare.
          case ChatSheet::ATTACH_CHIP: return attachChipRules(viceTokensNow().black, QColor(Qt::transparent), viceTokensNow().ink, QColor(Qt::transparent));
          case ChatSheet::SUGGEST_CHIP:
          case ChatSheet::PLACEMENT_ACTIVE: return QString();   // the overlay's own button, its chosen tile
          default: return std::nullopt;
        }
      }
      // logo.js: the S and the rim in the accent, the rest the mark's own.
      std::optional<LogoArt> logoArt(const QColor& accent, bool) const override { return LogoArt{viceLogoSvg(accent), QColor()}; }
      // tokens.css --dust-accent / --dust-accent-alt: the pink and the sky.
      std::pair<QColor, QColor> particleStops(const QColor& accent, const stencil::gui::Palette&, bool dark) const override {
        const ViceTokens t = viceTokens(accent, dark);
        return {t.pink, t.sky};
      }
      // tokens.css --border-main transparent: a resizer's bar unseen at rest, the accent lit (coord/panel.css :hover::before).
      GripInk gripInk(const stencil::gui::Palette& pal, bool) const override {
        QColor rest = pal.accent;
        rest.setAlpha(0);
        return {rest, pal.accent};
      }
      QColor iconInk(const stencil::gui::Palette&, bool) const override { return viceTokensNow().ink; }
      bool addIconStates(QIcon* icon, const QString& name, int size, qreal dpr, int gap) const override {
        return addViceIconStates(icon, name, size, dpr, gap);
      }
      QString iconKey() const override { return viceTokensNow().pink.name(); }   // the chosen sheen's third stop
      // A chosen tile Qt does not see checked draws its glyph's On pixmap.
      // windows.css: the boot screen's one pale violet for every line, the caret and the prompt; its blue ground.
      ConsoleLook consoleLook() const override {
        const QColor ink(VC_C64_INK);
        return {ink, ink, ink, QColor(VC_C64_SCREEN)};
      }
      std::optional<GripInk> chatSplitterInk(const stencil::gui::Palette& pal, bool dark) const override { return gripInk(pal, dark); }
      std::optional<bool> bubbleColors(const QString& objectName, QColor& fill, QColor& border) const override {
        return viceBubbleColors(objectName, fill, border);
      }
      // windows.css .tooltip: the game's help box, a sheer black band, no rim, corner or drop.
      void restyleTip(TipFrame& l, bool) const override {
        l.box = VC_TIP_BAND;
        l.edgePx = 0;
        l.radius = 0;
        l.shadowBlur = 0;
        l.font.setFamilies({QStringLiteral("Arial Rounded MT Bold"), QStringLiteral("Trebuchet MS"), QStringLiteral("Verdana")});
        l.font.setWeight(QFont::DemiBold);
        l.font.setLetterSpacing(QFont::PercentageSpacing, 102);
      }
      bool drawItemPixmap(QPainter* p, const QRect& r, int align, const QPixmap& pm) const override {
        auto* b = dynamic_cast<QAbstractButton*>(p->device());
        if (!b || !isViceChosenUnchecked(b) || b->icon().isNull()) return false;
        const QPixmap on = b->icon().pixmap(pm.deviceIndependentSize().toSize(), pm.devicePixelRatio(), QIcon::Normal, QIcon::On);
        if (on.isNull()) return false;
        p->drawPixmap(QStyle::alignedRect(Qt::LeftToRight, Qt::Alignment(align), on.deviceIndependentSize().toSize(), r), on);
        return true;
      }
      // tiles.css and ground.css: pink words on the green bar, the HUD's money green on the readout.
      QColor ink(Ink which, bool dark) const override {
        const ViceTokens& t = viceTokensNow();
        switch (which) {
          case Ink::IMAGE_INFO: return dark ? t.money : QColor(0x0b, 0x5a, 0x2c);   // darker on the sea
          case Ink::TILE_WORDS: return t.ink;
          case Ink::FIELD_FOCUS: case Ink::OPEN_KEY: case Ink::REMOVE_KEY: return QColor();
          default: return t.pink;
        }
      }
      QColor rowWash(bool picked, const QPalette&) const override { return picked ? viceTokensNow().green : viceTokensNow().legend; }
      std::pair<QColor, int> rowRing() const override { return {viceTokensNow().pink, 2}; }
      ThumbInk thumbInk() const override { return {viceTokensNow().pink, viceTokensNow().ink, QColor(), QColor()}; }
      CaptionLook captionLook() const override { return {false, 12, 0.24, true}; }   // heavy lower case at 12px
      QMargins chatBodyMargins() const override { return QMargins(10, 0, 3, 22); }
      QPixmap hintBulb(qreal dpr) const override { return viceIconPixmap("lightbulb", 14, dpr, 0, VICE_BULB_SHEEN, true); }
      std::pair<QImage, QSize> keycapImage(const QString& label, bool joiner, qreal px, qreal dpr, const QColor& ink) const override {
        return viceKeycapImage(label, joiner, px, dpr, ink);
      }
      bool paintMarkHover(QPainter& p, const QPixmap& pm, const QPointF& c, const QSizeF& mark, qreal rise, qreal) const override {
        paintViceMark(p, pm, c, mark, rise, viceTokensNow().pink);
        return true;
      }
      bool paintCheckBox(QPainter& p, const QRectF& box, bool on, bool) const override {
        paintViceCheckBox(p, box, on);
        return true;
      }
    };

    const SkinLookStrategy& viceLook() {
      static const ViceLookStrategy look;
      return look;
    }
  }  // namespace

  ViceFrames* viceFrames() { return skinFrames<ViceFrames>().data(); }

  void applyViceLook(bool isOn) { applyFramedLook<ViceFrames>(&viceLook(), isOn); }

}  // namespace stencil::support
