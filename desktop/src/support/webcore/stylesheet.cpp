#include "stylesheet.hpp"
#include "../sheets/chatSheets.hpp"

#include "icons.hpp"
#include "rules.hpp"
#include "../skinPrefs.hpp"
#include "defaultVisuals.hpp"
#include "themeTokens.hpp"
#include "theme.hpp"
#include "../sheets/artCache.hpp"

#include <QHash>
#include <QImage>
#include <QPainter>
#include <initializer_list>
#include <iterator>

namespace stencil::support {

  using stencil::gui::Palette;

  namespace {
    const QString& overlayTemplate() {
      static const QString tpl = stencil::gui::readStylesheet(QStringLiteral("webcore"));
      return tpl;
    }

    // --wc-title-ink → %WC_TITLE_INK%
    QString tokenName(const QString& css) {
      QString t = css.mid(2).toUpper();
      t.replace('-', '_');
      return '%' + t + '%';
    }

    QColor tok(bool dark, const char* css) {
      return webcoreConfig().tokens[dark ? 1 : 0].value(QString::fromLatin1(css));
    }

    // A QSS sub-control takes only an image: the stepped arrow, 7x4 down or up or 4x7 right
    // (browser ctx/arrow.js chevron at 12px), at 1x and @2x.
    QString arrowImagePath(const QColor& colour, char dir) {
      return cachedArt("wc-arrow-" + QLatin1Char(dir) + colour.name(QColor::HexArgb).mid(1), [&colour, dir](int scale) {
        const bool right = dir == 'r';
        QImage img((right ? 4 : 7) * scale, (right ? 7 : 4) * scale, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter p(&img);
        for (int i = 0; i < 4; ++i) {
          const int step = dir == 'u' ? 3 - i : i;
          if (right) p.fillRect(i * scale, step * scale, scale, (7 - 2 * step) * scale, colour);
          else p.fillRect(step * scale, i * scale, (7 - 2 * step) * scale, scale, colour);
        }
        p.end();
        return img;
      });
    }
    // A glyph of iconsWebcore.json as a PNG for QSS url(); empty leaves the style's own mark.
    QString pixelGlyphPath(const QString& name, bool dark) {
      if (!hasPixelIcon(name)) return {};
      return cachedArt("wc-glyph-" + name + (dark ? "-d" : "-l"), [&name, dark](int scale) { return pixelIconImage(name, dark, scale); });
    }
    // One band of a CSS inset box-shadow on a 5x5 nine-slice: `tl` = +k +k (top rows, left
    // columns), else -k -k. Listed in the CSS order and painted last-first, as the browser layers them.
    struct Band { QColor colour; int k; bool tl; };
    QString bevelImagePath(const QString& name, std::initializer_list<Band> bands, bool openTop = false) {
      QString key = name;
      for (const Band& b : bands) key += b.colour.name().mid(1);
      return cachedArt("wc-bevel-" + key, [bands, openTop](int) {
        QImage img(5, 5, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter p(&img);
        for (auto it = std::rbegin(bands); it != std::rend(bands); ++it) {
          const int k = it->k;
          if (it->tl) { if (!openTop) p.fillRect(0, 0, 5, k, it->colour); p.fillRect(0, 0, k, 5, it->colour); }
          else { p.fillRect(0, 5 - k, 5, k, it->colour); p.fillRect(5 - k, 0, k, 5, it->colour); }
        }
        p.end();
        return img;
      }, /*withRetina=*/false);
    }
    QString etchImagePath(const QColor& sh, const QColor& hi) {
      return cachedArt("wc-etch-" + sh.name().mid(1) + hi.name().mid(1), [&sh, &hi](int) {
        QImage img(1, 3, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        img.setPixelColor(0, 0, sh);
        img.setPixelColor(0, 1, hi);
        return img;
      }, /*withRetina=*/false);
    }
    // A hovered tab's bevel around its inset ring: a 9x7 nine-slice cut 4 4 2 4.
    QString tabRingPath(const QColor& hi, const QColor& dk, const QColor& ring) {
      return cachedArt("wc-tabring-" + hi.name().mid(1) + dk.name().mid(1) + ring.name().mid(1), [&hi, &dk, &ring](int) {
        QImage img(9, 7, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter p(&img);
        p.fillRect(0, 0, 2, 7, hi);
        p.fillRect(7, 0, 2, 7, dk);
        p.fillRect(0, 0, 8, 1, hi);
        p.fillRect(0, 1, 7, 1, hi);
        p.fillRect(2, 2, 5, 5, ring);
        p.end();
        img.setPixelColor(4, 4, Qt::transparent);
        return img;
      }, /*withRetina=*/false);
    }
  }  // namespace

  QString webcoreOverlay(bool dark, const QString& accentKey) {
    const WebcoreConfig& c = webcoreConfig();
    QHash<QString, QString> values;
    const QHash<QString, QColor>& tokens = c.tokens[dark ? 1 : 0];
    for (auto it = tokens.begin(); it != tokens.end(); ++it) values.insert(tokenName(it.key()), it.value().name());
    QStringList families;
    for (const QString& f : c.fontFamilies) families << ('"' + f + '"');
    values.insert(QStringLiteral("%WC_FONT%"), families.join(", "));
    values.insert(QStringLiteral("%WC_FONT_PX%"), QString::number(c.fontPx));
    // The mark on a white box is the dark tick every light accent already bakes.
    values.insert(QStringLiteral("%WC_TICK%"), dark ? QStringLiteral(":/icons/check.png") : QStringLiteral(":/icons/check-dark.png"));
    values.insert(QStringLiteral("%WC_RADIO%"), dark ? QStringLiteral(":/icons/radio-dot.png") : QStringLiteral(":/icons/radio-dot-dark.png"));
    values.insert(QStringLiteral("%MENU_PAD_R%"), QString::number(stencil::support::WEBCORE_TRAITS.menuRightPadPx));
    values.insert(QStringLiteral("%SEP_W%"), QString::number(stencil::gui::DOCK_SEPARATOR_PX));
    values.insert(QStringLiteral("%CHAT_GAP%"), QString::number(stencil::gui::CHAT_PAGE_GAP_PX));
    values.insert(QStringLiteral("%WC_DISABLED%"), tok(dark, dark ? "--wc-muted" : "--wc-shadow").name());
    values.insert(QStringLiteral("%WC_ARROW%"), arrowImagePath(tok(dark, "--wc-ink"), 'd'));
    {
      QColor sub = tok(dark, "--wc-ink");
      sub.setAlphaF(0.55);
      values.insert(QStringLiteral("%WC_SUBMENU_ARROW%"), arrowImagePath(sub, 'r'));
    }
    values.insert(QStringLiteral("%WC_MENU_CHECK%"), pixelGlyphPath(QStringLiteral("check"), dark));
    values.insert(QStringLiteral("%WC_ARROW_UP%"), arrowImagePath(tok(dark, "--wc-ink"), 'u'));
    values.insert(QStringLiteral("%WC_ARROW_DIM%"), arrowImagePath(tok(dark, "--wc-shadow"), 'd'));
    // The pointer's frame is the accent the user chose; --wc-focus is only its fallback.
    const QColor chosen = stencil::gui::accentPrimary(accentKey);
    if (chosen.isValid()) values.insert(QStringLiteral("%WC_FOCUS%"), chosen.name());
    // css/webcore/tokens.css --wc-raised / --wc-sunken, band for band; QSS has no box-shadow.
    const QColor hi = tok(dark, "--wc-hilight"), lt = tok(dark, "--wc-light"), sh = tok(dark, "--wc-shadow"),
                 dk = tok(dark, "--wc-dark"), focus(values.value(QStringLiteral("%WC_FOCUS%")));
    values.insert(QStringLiteral("%WC_RAISED%"), bevelImagePath("r", {{dk, 1, false}, {hi, 1, true}, {sh, 2, false}, {lt, 2, true}}));
    values.insert(QStringLiteral("%WC_RAISED_OPEN%"), bevelImagePath("ro", {{dk, 1, false}, {hi, 1, true}, {sh, 2, false}, {lt, 2, true}}, true));
    values.insert(QStringLiteral("%WC_ETCH%"), etchImagePath(sh, hi));
    values.insert(QStringLiteral("%WC_SUNKEN%"), bevelImagePath("s", {{sh, 1, true}, {hi, 1, false}, {dk, 2, true}, {lt, 2, false}}));
    values.insert(QStringLiteral("%WC_DANGER_SOFT%"), dark ? QStringLiteral("#24ff6060") : QStringLiteral("#24800000"));   // --danger at 14%
    values.insert(QStringLiteral("%WC_RING%"), bevelImagePath("f", {{focus, 2, true}, {focus, 2, false}}));
    values.insert(QStringLiteral("%WC_TAB_RING%"), tabRingPath(hi, dk, focus));
    return stencil::gui::fillStylesheetTokens(overlayTemplate(), values);
  }

  QString buildWebcoreStylesheet(bool dark, const QString& accentKey) {
    setSkinAccent(stencil::gui::accentPrimary(accentKey));   // the palette hook below reads it
    return stencil::gui::buildStylesheet(dark, accentKey) + webcoreOverlay(dark, accentKey);
  }

  // Every field set here: themePalette() answers through the hook while the skin is on.
  QColor webcoreToken(const char* wcName, bool dark) { return tok(dark, wcName); }

  Palette webcorePalette(bool dark) {
    // …and the bevel rides along, for the painters that draw a raised box without this table
    // (support/tip/tipContentKeys.cpp).
    setSkinBevel({tok(dark, "--wc-face"), tok(dark, "--wc-ink"), tok(dark, "--wc-title-a"),
                  tok(dark, "--wc-title-b"), tok(dark, "--wc-hilight"), tok(dark, "--wc-dark"),
                  tok(dark, "--wc-light"), tok(dark, "--wc-shadow")});
    Palette p;
    p.selGlow = stencil::gui::displayColor(QColor(stencil::gui::defaultVisuals::table().selGlow));
    p.hoverRing = stencil::gui::displayColor(QColor(stencil::gui::DEFAULT_ACCENT_HEX));
    p.bgPage = tok(dark, "--wc-desktop");
    p.bgCanvas = p.bgPage;
    p.bgContainer = tok(dark, "--wc-face");
    p.bgControls = tok(dark, "--wc-face");
    p.bgSelPanel = tok(dark, "--wc-face");
    p.borderMain = tok(dark, "--wc-shadow");
    p.borderCanvas = tok(dark, "--wc-shadow");
    p.borderSel = tok(dark, "--wc-shadow");
    p.textMain = tok(dark, "--wc-ink");
    p.textMuted = tok(dark, "--wc-muted");
    p.textSelLabel = tok(dark, "--wc-ink");
    p.bgSelBtn = tok(dark, "--wc-face");
    p.bgSelBtnHov = tok(dark, "--wc-light");
    p.textSelBtn = tok(dark, "--wc-ink");
    p.textKey = skinAccent().isValid() ? skinAccent() : tok(dark, "--wc-focus");
    p.inputBg = tok(dark, "--wc-window");
    p.inputText = tok(dark, "--wc-ink");
    p.accent = tok(dark, "--wc-select");
    p.onAccent = tok(dark, "--wc-on-select");
    p.bgCoordHover = tok(dark, "--wc-light");
    // The shadow greys a label on silver; on the dark face it is near-black (browser --disabled-text).
    p.disabledText = tok(dark, dark ? "--wc-muted" : "--wc-shadow");
    p.danger = QColor(dark ? "#ff6060" : "#800000");
    p.warning = QColor(dark ? "#d0d040" : "#808000");
    return p;
  }

  std::optional<QString> webcoreChatSheet(SkinLookStrategy::ChatSheet which, const Palette& pal) {
    using ChatSheet = SkinLookStrategy::ChatSheet;
    switch (which) {
      // Square white wells (--wc-well), the user's on --wc-light, no tail; an error is framed and worded in --danger.
      case ChatSheet::CARDS:
      case ChatSheet::CARDS_SWAPPED: {
        const QString well = QStringLiteral("border:1px solid;border-color:%1 %2 %2 %1;border-radius:0;")
                                 .arg(pal.borderMain.name(), skinBevel().hilight.name());
        return QStringLiteral(
                   "#chatCardUser{background:%2;%1}"
                   "#chatCardAssistant, #chatCardMuted, #chatResult{background:%3;%1}"
                   "#chatCardMuted QLabel, #chatResult QLabel{color:%4;background:transparent;}"
                   "#chatCardError{background:%3;border:1px solid %5;border-radius:0;}"
                   "#chatCardError QLabel{color:%5;background:transparent;}")
            .arg(well, pal.bgCoordHover.name(), pal.inputBg.name(), pal.textMuted.name(), pal.danger.name());
      }
      // windows.css: the chip a white well pressed in, its × an 18×16 raised key; the preview a square grey card.
      case ChatSheet::ATTACH_CHIP:
        return QStringLiteral("#chatAttachChip{background:%1;border:1px solid;border-color:%2 %1 %1 %2;border-radius:0;}"
                              "#chatAttachChip QLabel{color:%3;font-size:12px;background:transparent;}"
                              "QLabel#chatAttachThumb{border:1px solid %2;border-radius:0;}"
                              "QToolButton#chatAttachRemove{padding:0;}")
            .arg(pal.inputBg.name(), pal.borderMain.name(), pal.textMain.name());
      case ChatSheet::THUMB_PREVIEW: return thumbPreviewRules(pal.bgControls, pal.borderMain, pal.textMuted, 0);
      case ChatSheet::DOCK:   // the overlay's own (qss/webcore/chat.qss)
      case ChatSheet::SUGGEST_CHIP:
      case ChatSheet::ROW_MENU_BUTTON:
      case ChatSheet::PLACEMENT_ACTIVE: return QString();   // raised, or pressed in by qss/webcore/chat.qss
      default: return std::nullopt;
    }
  }

}  // namespace stencil::support
