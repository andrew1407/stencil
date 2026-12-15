#include "toolbarLayout.hpp"

#include <algorithm>

// The Top menu look board's edits (toolbarLayout.hpp). Browser twin: js/core/settings/toolbarLayout.js.
namespace stencil::support {

  namespace {
    ToolbarLayout dropEmpty(ToolbarLayout l) {
      l.sections.erase(std::remove_if(l.sections.begin(), l.sections.end(), [](const auto& s) { return s.items.isEmpty(); }),
                       l.sections.end());
      return l;
    }
    int sectionAt(const ToolbarLayout& l, const QString& id) {
      const auto it = std::find_if(l.sections.begin(), l.sections.end(), [&](const auto& s) { return s.id == id; });
      return it == l.sections.end() ? -1 : static_cast<int>(it - l.sections.begin());
    }
    int itemAt(const ToolbarLayoutSection& s, const QString& id) {
      const auto it = std::find_if(s.items.begin(), s.items.end(), [&](const auto& item) { return item.id == id; });
      return it == s.items.end() ? -1 : static_cast<int>(it - s.items.begin());
    }
  }  // namespace

  ToolbarLayout moveToolbarItem(const ToolbarLayout& layout, const QString& itemId, const QString& toSection, int index) {
    ToolbarLayout next = layout;
    const int to = sectionAt(next, toSection);
    const auto home = std::find_if(next.sections.begin(), next.sections.end(), [&](const auto& s) { return itemAt(s, itemId) >= 0; });
    if (home == next.sections.end() || to < 0) return layout;
    const int from = static_cast<int>(home - next.sections.begin());
    const int at = itemAt(*home, itemId);
    const ToolbarLayoutItem item = next.sections[from].items.takeAt(at);
    auto& target = next.sections[to].items;
    int i = index < 0 ? static_cast<int>(target.size()) + 1 : index;
    if (from == to && at < i) --i;
    target.insert(std::clamp(i, 0, static_cast<int>(target.size())), item);
    return dropEmpty(next);
  }

  ToolbarLayout moveToolbarSection(const ToolbarLayout& layout, const QString& sectionId, int index) {
    ToolbarLayout next = layout;
    const int at = sectionAt(next, sectionId);
    if (at < 0) return layout;
    const ToolbarLayoutSection sec = next.sections.takeAt(at);
    next.sections.insert(std::clamp(at < index ? index - 1 : index, 0, static_cast<int>(next.sections.size())), sec);
    return next;
  }

  QString nextSectionTitle(const QSet<QString>& taken) {
    const QString base = toolbarCanon().newSectionTitle;
    if (!taken.contains(base)) return base;
    for (int n = 1;; ++n)
      if (!taken.contains(QStringLiteral("%1 %2").arg(base).arg(n))) return QStringLiteral("%1 %2").arg(base).arg(n);
  }

  ToolbarLayout newToolbarSection(const ToolbarLayout& layout, const QString& itemId) {
    QSet<QString> ids, titles;
    for (const auto& s : layout.sections) { ids.insert(s.id); titles.insert(s.title); }
    QString id;
    for (int n = 1; id.isEmpty() || ids.contains(id); ++n) id = QStringLiteral("custom%1").arg(n);
    ToolbarLayout grown = layout;
    grown.sections.push_back({id, nextSectionTitle(titles), false, {}, {}});
    return moveToolbarItem(grown, itemId, id, 0);
  }

  ToolbarLayout colorToolbarSection(const ToolbarLayout& layout, const QString& sectionId, const QString& color) {
    ToolbarLayout next = layout;
    for (auto& s : next.sections)
      if (s.id == sectionId) s.color = normalizeSectionColor(color);
    return next;
  }

}  // namespace stencil::support
