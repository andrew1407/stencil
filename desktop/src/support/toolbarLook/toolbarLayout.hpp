#pragma once
#include <QSet>
#include <QString>
#include <QVector>

// The toolbar's arrangement (Visuals ▸ Top menu look): sections in order, each with its items, either of
// them excluded. Canon: common/config/toolbarLayout.json. Browser twin: js/core/settings/toolbarLayout.js.
namespace stencil::support {

  // How the board draws it (common/config/toolbarLayout.json): `look` the control it stands for, `caption` the
  // word before it, `swatch` a colour well's colour.
  struct ToolbarItemDef { QString id, label, icon, text, look, caption, swatch; bool locked = false; };
  struct ToolbarSectionDef { QString id, title; QVector<ToolbarItemDef> items; };
  struct ToolbarCanon {
    QString newSectionTitle;
    int titleMaxLength = 40;
    int sectionsMax = 64;   // a saved layout's sections past it are not read
    QVector<ToolbarSectionDef> sections;
  };
  const ToolbarCanon& toolbarCanon();
  const ToolbarItemDef* toolbarItemDef(const QString& id);   // null for an unknown id
  // The canon's `look`, else an icon's accent fill or words' field.
  inline QString toolbarItemLook(const ToolbarItemDef& d) {
    if (!d.look.isEmpty()) return d.look;
    return d.text.isEmpty() ? QStringLiteral("accent") : QStringLiteral("field");
  }
  inline bool isLockedToolbarItem(const QString& id) { const auto* d = toolbarItemDef(id); return d && d->locked; }

  struct ToolbarLayoutItem {
    QString id;
    bool hidden = false;
    bool operator==(const ToolbarLayoutItem& o) const { return id == o.id && hidden == o.hidden; }
  };
  struct ToolbarLayoutSection {
    QString id, title;
    bool hidden = false;
    QVector<ToolbarLayoutItem> items;
    QString color;   // the title's #rrggbb; empty = the theme's own
    bool operator==(const ToolbarLayoutSection& o) const {
      return id == o.id && title == o.title && hidden == o.hidden && items == o.items && color == o.color;
    }
  };
  struct ToolbarLayout {
    QVector<ToolbarLayoutSection> sections;
    bool operator==(const ToolbarLayout& o) const { return sections == o.sections; }
    bool operator!=(const ToolbarLayout& o) const { return !(*this == o); }
  };

  // The items this app's toolbar has: the canon less the browser's voice chat.
  const QSet<QString>& desktopToolbarItems();

  // Unknown and repeated ids go, a missing item returns to its home section, an empty section goes, and
  // a locked item (and its section) is never excluded. `json` empty or broken reads as the default.
  ToolbarLayout parseToolbarLayout(const QString& json, const QSet<QString>& known = desktopToolbarItems());
  ToolbarLayout normalizeToolbarLayout(const ToolbarLayout& layout, const QSet<QString>& known = desktopToolbarItems());
  ToolbarLayout defaultToolbarLayout(const QSet<QString>& known = desktopToolbarItems());
  bool isDefaultToolbarLayout(const ToolbarLayout& layout, const QSet<QString>& known = desktopToolbarItems());
  // The stored form: compact JSON, or "" for the default so a later canon change reaches it.
  QString toolbarLayoutJson(const ToolbarLayout& layout, const QSet<QString>& known = desktopToolbarItems());

  // `index` counts in the target section before the item leaves its own (-1 = the end); a section left empty goes.
  ToolbarLayout moveToolbarItem(const ToolbarLayout& layout, const QString& itemId, const QString& toSection, int index = -1);
  ToolbarLayout moveToolbarSection(const ToolbarLayout& layout, const QString& sectionId, int index);
  // A new section at the end holding `itemId`, titled the first free "New Section", "New Section 1", ….
  ToolbarLayout newToolbarSection(const ToolbarLayout& layout, const QString& itemId);
  QString nextSectionTitle(const QSet<QString>& taken);
  // `sectionId`'s title painted `color`; empty or unreadable is the theme's own again.
  ToolbarLayout colorToolbarSection(const ToolbarLayout& layout, const QString& sectionId, const QString& color);
  // `#rgb` or `#rrggbb` as lowercase #rrggbb, else empty (browser accents.js normalizeHex).
  QString normalizeSectionColor(const QString& color);

}  // namespace stencil::support
