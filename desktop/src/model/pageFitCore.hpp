#pragma once
// How the image sits on its page, at the seam: the constants.json PAGE_FIT keys in core::PageFit /
// core::PageAnchor order, their labels and anchor shares through the qrc, and the canonical key
// any other name reads as (crop / center). Browser twin: browser/js/core/parse/pageFit.js.
#include "pageMetrics.hpp"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <algorithm>

namespace stencil::model {

  inline const QStringList& pageFitKeys() {
    static const QStringList keys{QStringLiteral("crop"), QStringLiteral("fitPortrait"), QStringLiteral("fitLandscape"),
                                  QStringLiteral("placePortrait"), QStringLiteral("placeLandscape")};
    return keys;
  }
  inline const QStringList& pageAnchorKeys() {
    static const QStringList keys{QStringLiteral("center"), QStringLiteral("bottomLeft"), QStringLiteral("bottomRight"),
                                  QStringLiteral("topLeft"), QStringLiteral("topRight"), QStringLiteral("bottomCenter"),
                                  QStringLiteral("topCenter"), QStringLiteral("leftCenter"), QStringLiteral("rightCenter")};
    return keys;
  }

  // The table's spelling of `key`, any case; the first key (crop / center) for any other name.
  inline QString canonicalKey(const QStringList& keys, const QString& key) {
    const auto hit = std::find_if(keys.cbegin(), keys.cend(),
                                  [&key](const QString& k) { return k.compare(key, Qt::CaseInsensitive) == 0; });
    return hit == keys.cend() ? keys.first() : *hit;
  }
  inline QString canonicalPageFit(const QString& key) { return canonicalKey(pageFitKeys(), key); }
  inline QString canonicalPageAnchor(const QString& key) { return canonicalKey(pageAnchorKeys(), key); }
  inline core::PageFit pageFitOf(const QString& key) { return core::pageFitFromName(canonicalPageFit(key).toStdString()); }
  inline core::PageAnchor pageAnchorOf(const QString& key) {
    return core::pageAnchorFromName(canonicalPageAnchor(key).toStdString());
  }
  inline bool isPlaceFit(const QString& key) {
    const core::PageFit f = pageFitOf(key);
    return f == core::PageFit::PLACE_PORTRAIT || f == core::PageFit::PLACE_LANDSCAPE;
  }

  inline const QJsonObject& pageFitTable() {
    static const QJsonObject table = [] {
      QFile f(QStringLiteral(":/config/constants.json"));
      if (!f.open(QIODevice::ReadOnly)) return QJsonObject();
      return QJsonDocument::fromJson(f.readAll()).object().value(QLatin1String("PAGE_FIT")).toObject();
    }();
    return table;
  }

  // The key itself in a build without the qrc.
  inline QString pageFitLabel(const QString& key) {
    return pageFitTable().value(QLatin1String("modes")).toObject().value(key).toString(key);
  }
  inline QString pageAnchorLabel(const QString& key) {
    return pageFitTable().value(QLatin1String("anchorLabels")).toObject().value(key).toString(key);
  }

  // Share of the leftover page before the image per axis: 0 = flush left/top, 1 = right/bottom.
  inline QPair<double, double> pageAnchorShare(const QString& key) {
    const QJsonArray a = pageFitTable().value(QLatin1String("anchors")).toObject()
                             .value(canonicalPageAnchor(key)).toArray();
    return a.size() == 2 ? qMakePair(a[0].toDouble(), a[1].toDouble()) : qMakePair(0.5, 0.5);
  }

}  // namespace stencil::model
