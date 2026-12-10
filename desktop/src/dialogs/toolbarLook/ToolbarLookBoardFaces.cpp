#include "ToolbarLookBoard.hpp"
#include "iconSet.hpp"
#include "theme.hpp"
#include "../../support/motion/ShimmerOverlay.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"

#include <QFrame>
#include <QHBoxLayout>
#include <QHash>
#include <QLabel>
#include <QPainter>
#include <QToolButton>
#include <functional>

// The board's items, each drawn as the control the menu shows for it: an icon in the menu's 34px box, a
// select with its arrow, a colour well, a number box, a ticked check. Browser twin: ui/toolbarLook/markup.js.
namespace stencil::gui {

  namespace {
    constexpr int ICON_PX = 18;   // the menu's own glyph (TOOL_ICON)
    constexpr int ITEM_H = 34;    // and its button height
    constexpr int ITEM_MIN_W = 42;
    constexpr QSize SWATCH(28, 16);

    // A glyph is baked in its colour (iconSet.hpp): the fill's own ink, as the menu's buttons wear it; any other
    // look wears the text's, and a left-out one the disabled text's.
    QColor inkFor(const QString& look, bool isOff, const QPalette& pal) {
      using Ink = QColor (*)(const QPalette&);
      static const QHash<QString, Ink> FILLED = {
          {QStringLiteral("accent"), [](const QPalette& p) { return onAccentInk(p.color(QPalette::Highlight)); }},
          {QStringLiteral("danger"), [](const QPalette&) { return QColor(Qt::white); }},
      };
      if (isOff) return pal.color(QPalette::Disabled, QPalette::ButtonText);
      const Ink filled = support::skinTraits().hasLegendTiles ? nullptr : FILLED.value(look);
      return filled ? filled(pal) : pal.color(QPalette::ButtonText);
    }

    // A shown icon wears the skin's own toolbar art where it has one (creed's gold rings), as the menu's buttons do.
    QIcon itemIcon(const QString& name, const QString& look, bool isOff, const QColor& ink, int px, qreal dpr) {
      const bool danger = look == QLatin1String("danger");
      const QIcon art = isOff || (!danger && look != QLatin1String("accent")) ? QIcon() : support::skinLook().toolIcon(name, danger, px, dpr);
      return art.isNull() ? themedIcon(name, ink, px) : art;
    }

    // Parts are pictures inside the button: the press and the hover stay the button's.
    template <class W> W* part(W* w, const char* name) {
      w->setObjectName(name);
      w->setAttribute(Qt::WA_TransparentForMouseEvents);
      return w;
    }
    // Each glyph keeps its name and size, so a toggle re-inks it where it stands (wearState).
    QLabel* glyphLabel(QWidget* parent, const QString& name, const QColor& ink, int px = ICON_PX) {
      auto* l = part(new QLabel(parent), "tlGlyph");
      l->setProperty("tlGlyphName", name);
      l->setProperty("tlGlyphPx", px);
      l->setPixmap(themedIcon(name, ink, px).pixmap(QSize(px, px), parent->devicePixelRatioF()));
      return l;
    }
    // The item's own glyph is a themed icon on a button, so the menu's hover motion plays on it (iconMotion.hpp).
    QToolButton* glyphButton(QWidget* parent, const QString& name, const QColor& ink) {
      auto* g = part(new QToolButton(parent), "tlGlyph");
      g->setProperty("tlGlyphName", name);
      g->setProperty("tlGlyphPx", ICON_PX);
      g->setIcon(themedIcon(name, ink, ICON_PX));
      g->setIconSize(QSize(ICON_PX, ICON_PX));
      g->setFixedSize(ICON_PX, ICON_PX);
      g->setFocusPolicy(Qt::NoFocus);
      g->setProperty(NO_SHIMMER_PROPERTY, true);
      return g;
    }
    QLabel* textLabel(QWidget* parent, const QString& text, const char* name = "tlWords") {
      return part(new QLabel(text, parent), name);
    }
    QLabel* swatchLabel(QWidget* parent, const QColor& fill, const QColor& rim) {
      const qreal dpr = parent->devicePixelRatioF();
      QPixmap pm(SWATCH * dpr);
      pm.setDevicePixelRatio(dpr);
      pm.fill(Qt::transparent);
      QPainter p(&pm);
      p.setRenderHint(QPainter::Antialiasing);
      p.setPen(rim);
      p.setBrush(fill);
      p.drawRoundedRect(QRectF(0.5, 0.5, SWATCH.width() - 1, SWATCH.height() - 1), 3, 3);
      auto* l = part(new QLabel(parent), "tlSwatch");
      l->setPixmap(pm);
      return l;
    }

    // QToolButton sizes itself from its own icon and words, and it has none: its parts set the size.
    class ItemButton : public QToolButton {
     public:
      using QToolButton::QToolButton;
      QSize sizeHint() const override {
        const int w = layout() ? layout()->sizeHint().width() : 0;
        return QSize(qMax(ITEM_MIN_W, w), ITEM_H);
      }
      QSize minimumSizeHint() const override { return sizeHint(); }
    };

    struct Face {
      QToolButton* button;
      QHBoxLayout* row;
      const support::ToolbarItemDef& def;
      QColor ink;
    };
    void addCaption(Face& f) {
      if (!f.def.caption.isEmpty()) f.row->addWidget(textLabel(f.button, f.def.caption, "tlCaption"));
    }
    void addGlyphAndWords(Face& f, QWidget* into, QHBoxLayout* row) {
      if (!f.def.icon.isEmpty()) row->addWidget(glyphButton(into, f.def.icon, f.ink));
      if (!f.def.text.isEmpty()) row->addWidget(textLabel(into, f.def.text));
    }

    // Each look's insides, keyed by the canon's `look`; any other look is a glyph and words.
    const QHash<QString, std::function<void(Face&)>>& faces() {
      static const QHash<QString, std::function<void(Face&)>> table = {
          {"select", [](Face& f) {
             addCaption(f);
             auto* box = part(new QFrame(f.button), "tlSelect");
             auto* in = new QHBoxLayout(box);
             in->setContentsMargins(8, 0, 8, 0);
             in->setSpacing(6);
             addGlyphAndWords(f, box, in);
             in->addWidget(glyphLabel(box, "chevron-down", f.ink, 14));
             f.row->addWidget(box, 0, f.def.caption.isEmpty() ? Qt::Alignment() : Qt::AlignVCenter);
           }},
          {"color", [](Face& f) {
             addCaption(f);
             f.row->addWidget(swatchLabel(f.button, QColor(f.def.swatch), f.button->palette().color(QPalette::Mid)));
             if (!f.def.text.isEmpty()) f.row->addWidget(textLabel(f.button, f.def.text));
           }},
          {"number", [](Face& f) {
             addCaption(f);
             f.row->addWidget(textLabel(f.button, f.def.text, "tlNumber"), 0, Qt::AlignVCenter);
           }},
          {"check", [](Face& f) {
             auto* tick = glyphLabel(f.button, "check", onAccentInk(f.button->palette().color(QPalette::Highlight)), 12);
             tick->setObjectName("tlCheck");
             tick->setProperty("tlGlyphName", QVariant());   // the tick wears the accent's ink, shown or not
             tick->setAlignment(Qt::AlignCenter);
             f.row->addWidget(tick);
             f.row->addWidget(textLabel(f.button, f.def.text));
           }},
      };
      return table;
    }
  }  // namespace

  QWidget* ToolbarLookBoard::buildItem(const support::ToolbarLayoutSection& sec, const support::ToolbarLayoutItem& it) {
    const support::ToolbarItemDef* def = support::toolbarItemDef(it.id);
    if (!def) return nullptr;
    const bool isOff = it.hidden || sec.hidden;
    const QString look = support::toolbarItemLook(*def);
    const bool isCaptioned = !def->caption.isEmpty();
    auto* b = new ItemButton(this);
    b->setObjectName("tlItem");
    b->setProperty("tlItemId", it.id);
    b->setProperty("off", isOff);
    b->setProperty("look", look);
    b->setProperty("captioned", isCaptioned);
    b->setAccessibleName(def->label);
    b->setToolTip(def->locked ? tr("%1 · always shown: it opens this window").arg(def->label) : def->label);
    auto* row = new QHBoxLayout(b);
    const bool isBareSelect = look == QLatin1String("select") && !isCaptioned;
    row->setContentsMargins(isBareSelect ? 0 : 10, 0, isBareSelect ? 0 : 10, 0);
    row->setSpacing(6);
    Face face{b, row, *def, inkFor(look, isOff, palette())};
    const auto drawn = faces().find(look);
    if (drawn != faces().end()) (*drawn)(face);
    else addGlyphAndWords(face, b, row);
    if (isBareSelect) row->itemAt(row->count() - 1)->widget()->setMinimumHeight(ITEM_H);
    wearState(b, isOff, sec.hidden);
    b->installEventFilter(this);
    // In a left-out section an icon is not its own: the click is the section's (browser board.js CLICKS).
    connect(b, &QToolButton::clicked, this, [this, id = it.id, secId = sec.id] {
      if (const support::ToolbarLayoutSection* s = sectionData(secId); s && s->hidden) toggleSection(secId);
      else toggleItem(id);
    });
    ease(b, it.hidden && !sec.hidden ? ITEM_OFF_OPACITY : 1.0, false);   // a hidden section fades as a whole
    return b;
  }

  // Shown or left out, where it stands: the ink of its glyphs, its QSS state, its cursor and its sweep.
  void ToolbarLookBoard::wearState(QWidget* b, bool isOff, bool isSectionOff) {
    b->setProperty("off", isOff);
    const QColor ink = inkFor(b->property("look").toString(), isOff, palette());
    for (QWidget* g : b->findChildren<QWidget*>("tlGlyph")) {
      const QString name = g->property("tlGlyphName").toString();
      const int px = g->property("tlGlyphPx").toInt();
      if (name.isEmpty()) continue;
      if (auto* button = qobject_cast<QToolButton*>(g))
        button->setIcon(itemIcon(name, b->property("look").toString(), isOff, ink, px, devicePixelRatioF()));
      else if (auto* label = qobject_cast<QLabel*>(g)) label->setPixmap(themedIcon(name, ink, px).pixmap(QSize(px, px), devicePixelRatioF()));
    }
    // A click is an icon's first word, the drag takes the closed hand; in a left-out section the click is the section's.
    b->setCursor(isSectionOff ? Qt::OpenHandCursor : Qt::PointingHandCursor);
    b->setProperty(NO_SHIMMER_PROPERTY, isOff);   // left out, a hover changes nothing: no sweep
    if (!isOff) installHoverShimmer(b);
    if (QWidget* sweep = b->findChild<QWidget*>("shimmerOverlay", Qt::FindDirectChildrenOnly)) sweep->setVisible(!isOff);
    for (QWidget* w : QList<QWidget*>{b} + b->findChildren<QWidget*>()) {
      w->style()->unpolish(w);
      w->style()->polish(w);
    }
  }

}  // namespace stencil::gui
