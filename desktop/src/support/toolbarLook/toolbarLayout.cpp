#include "toolbarLayout.hpp"

#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <algorithm>

namespace stencil::support {

  const ToolbarCanon& toolbarCanon() {
    static const ToolbarCanon canon = [] {
      ToolbarCanon c;
      QFile f(QStringLiteral(":/config/toolbarLayout.json"));
      if (!f.open(QIODevice::ReadOnly)) return c;
      const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
      c.newSectionTitle = o.value("newSectionTitle").toString(QStringLiteral("New Section"));
      c.titleMaxLength = o.value("titleMaxLength").toInt(40);
      c.sectionsMax = o.value("sectionsMax").toInt(c.sectionsMax);
      for (const QJsonValue& sv : o.value("sections").toArray()) {
        const QJsonObject so = sv.toObject();
        ToolbarSectionDef s{so.value("id").toString(), so.value("title").toString(), {}};
        for (const QJsonValue& iv : so.value("items").toArray()) {
          const QJsonObject io = iv.toObject();
          s.items.push_back({io.value("id").toString(), io.value("label").toString(), io.value("icon").toString(),
                             io.value("text").toString(), io.value("look").toString(), io.value("caption").toString(),
                             io.value("swatch").toString(), io.value("locked").toBool()});
        }
        c.sections.push_back(s);
      }
      return c;
    }();
    return canon;
  }

  namespace {
    // The canon indexed once by id: a lookup per item per edit would otherwise rescan it.
    struct CanonIndex {
      QHash<QString, const ToolbarItemDef*> items;
      QHash<QString, const ToolbarSectionDef*> sections;
    };
    const CanonIndex& canonIndex() {
      static const CanonIndex index = [] {
        CanonIndex built;
        for (const ToolbarSectionDef& s : toolbarCanon().sections) {
          built.sections.insert(s.id, &s);
          for (const ToolbarItemDef& it : s.items) built.items.insert(it.id, &it);
        }
        return built;
      }();
      return index;
    }
  }  // namespace

  const ToolbarItemDef* toolbarItemDef(const QString& id) { return canonIndex().items.value(id); }

  namespace {
    constexpr QLatin1StringView BROWSER_ONLY_ITEM("voiceChat");   // the desktop has no voice chat
  }  // namespace

  const QSet<QString>& desktopToolbarItems() {
    static const QSet<QString> known = [] {
      QSet<QString> ids;
      for (const ToolbarSectionDef& s : toolbarCanon().sections)
        for (const ToolbarItemDef& it : s.items)
          if (it.id != BROWSER_ONLY_ITEM) ids.insert(it.id);
      return ids;
    }();
    return known;
  }

  namespace {
    QString cleanTitle(const QString& t, const QString& fallback) {
      static const QRegularExpression spaces(QStringLiteral("\\s+"));
      const QString s = QString(t).replace(spaces, QStringLiteral(" ")).trimmed().left(toolbarCanon().titleMaxLength);
      return s.isEmpty() ? fallback : s;
    }
    const ToolbarSectionDef* canonSection(const QString& id) { return canonIndex().sections.value(id); }
  }  // namespace

  ToolbarLayout normalizeToolbarLayout(const ToolbarLayout& raw, const QSet<QString>& known) {
    QSet<QString> seenItems, seenSections;
    ToolbarLayout out;
    // The browser twin's rule (toolbarLayout.json _doc): the first sectionsMax sections, a repeated id dropped whole.
    for (const ToolbarLayoutSection& s : raw.sections.mid(0, toolbarCanon().sectionsMax)) {
      QString id = s.id.left(64);
      if (id.isEmpty()) id = QStringLiteral("custom");
      if (seenSections.contains(id)) continue;
      seenSections.insert(id);
      const ToolbarSectionDef* canon = canonSection(id);
      ToolbarLayoutSection sec{id, cleanTitle(s.title, canon ? canon->title : toolbarCanon().newSectionTitle), s.hidden, {},
                               normalizeSectionColor(s.color)};
      for (const ToolbarLayoutItem& it : s.items) {
        if (!toolbarItemDef(it.id) || !known.contains(it.id) || seenItems.contains(it.id)) continue;
        seenItems.insert(it.id);
        sec.items.push_back({it.id, it.hidden && !isLockedToolbarItem(it.id)});
      }
      out.sections.push_back(sec);
    }
    for (const ToolbarSectionDef& home : toolbarCanon().sections) {
      for (const ToolbarItemDef& it : home.items) {
        if (!known.contains(it.id) || seenItems.contains(it.id)) continue;
        auto sec = std::find_if(out.sections.begin(), out.sections.end(), [&](const auto& s) { return s.id == home.id; });
        if (sec == out.sections.end()) {
          out.sections.push_back({home.id, home.title, false, {}, {}});
          sec = out.sections.end() - 1;
        }
        sec->items.push_back({it.id, false});
      }
    }
    ToolbarLayout kept;
    for (ToolbarLayoutSection& s : out.sections) {
      if (s.items.isEmpty()) continue;
      for (const ToolbarLayoutItem& it : s.items)
        if (isLockedToolbarItem(it.id)) s.hidden = false;
      kept.sections.push_back(s);
    }
    return kept;
  }

  QString normalizeSectionColor(const QString& color) {
    static const QRegularExpression hex(QStringLiteral("^#?([0-9a-fA-F]{3}|[0-9a-fA-F]{6})$"));
    const QRegularExpressionMatch m = hex.match(color.trimmed());
    if (!m.hasMatch()) return {};
    QString h = m.captured(1).toLower();
    if (h.size() == 3) h = QString(h[0]).repeated(2) + QString(h[1]).repeated(2) + QString(h[2]).repeated(2);
    return QLatin1Char('#') + h;
  }

  ToolbarLayout defaultToolbarLayout(const QSet<QString>& known) { return normalizeToolbarLayout({}, known); }

  bool isDefaultToolbarLayout(const ToolbarLayout& layout, const QSet<QString>& known) {
    return normalizeToolbarLayout(layout, known) == defaultToolbarLayout(known);
  }

  ToolbarLayout parseToolbarLayout(const QString& json, const QSet<QString>& known) {
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isObject() || !doc.object().value("sections").isArray()) return defaultToolbarLayout(known);
    ToolbarLayout raw;
    const QJsonArray saved = doc.object().value("sections").toArray();
    // Counted before the skip, as the browser slices: the first sectionsMax entries, objects or not.
    for (qsizetype i = 0; i < std::min<qsizetype>(saved.size(), toolbarCanon().sectionsMax); ++i) {
      const QJsonValue sv = saved.at(i);
      if (!sv.isObject()) continue;
      const QJsonObject so = sv.toObject();
      ToolbarLayoutSection s{so.value("id").toString(), so.value("title").toString(), so.value("hidden").toBool(), {},
                             so.value("color").toString()};
      for (const QJsonValue& iv : so.value("items").toArray())
        s.items.push_back(iv.isString() ? ToolbarLayoutItem{iv.toString(), false}
                                        : ToolbarLayoutItem{iv.toObject().value("id").toString(), iv.toObject().value("hidden").toBool()});
      raw.sections.push_back(s);
    }
    return normalizeToolbarLayout(raw, known);
  }

  QString toolbarLayoutJson(const ToolbarLayout& layout, const QSet<QString>& known) {
    const ToolbarLayout next = normalizeToolbarLayout(layout, known);
    if (next == defaultToolbarLayout(known)) return QString();
    QJsonArray sections;
    for (const ToolbarLayoutSection& s : next.sections) {
      QJsonArray items;
      for (const ToolbarLayoutItem& it : s.items) items.append(QJsonObject{{"id", it.id}, {"hidden", it.hidden}});
      QJsonObject so{{"id", s.id}, {"title", s.title}, {"hidden", s.hidden}, {"items", items}};
      if (!s.color.isEmpty()) so.insert("color", s.color);   // the default is stored as no key
      sections.append(so);
    }
    return QString::fromUtf8(QJsonDocument(QJsonObject{{"sections", sections}}).toJson(QJsonDocument::Compact));
  }

}  // namespace stencil::support
