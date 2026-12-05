#pragma once
// A project record's fields as a peer may write them (contracts/pair/pair-contract.md §6): each one's type
// as the server decodes it, a null field left absent. Browser twin: browser/js/net/pair/host/store.js fieldsOf.
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QLatin1String>
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace stencil::net::pair {

  // `maxSide`: caps.maxRecordSide, the px an imageW or imageH may reach.
  inline bool fieldOk(QLatin1String k, const QJsonValue& v, double maxSide) {
    if (k == QLatin1String("keywords")) {
      const QJsonArray words = v.toArray();
      return v.isArray() && std::all_of(words.begin(), words.end(), [](const QJsonValue& w) { return w.isString(); });
    }
    if (k == QLatin1String("hasImage")) return v.isBool();
    // Whole ms since the epoch, 0 to 2^53−1 (Number.isSafeInteger and not negative), as the server takes it.
    if (k == QLatin1String("expiresAt")) {
      const double n = v.toDouble();
      return v.isDouble() && n == std::floor(n) && n >= 0 && n <= 9007199254740991.0;
    }
    if (k == QLatin1String("imageW") || k == QLatin1String("imageH")) {
      const double n = v.toDouble(-1);
      return v.isDouble() && n >= 0 && n <= maxSide && n == std::floor(n);
    }
    return v.isString();
  }
  // The named fields of `body` laid over `rec`, a null one left absent; false when one has the wrong type.
  template <size_t N>
  inline bool takeFields(const char* const (&fields)[N], const QJsonObject& body, QJsonObject& rec, double maxSide) {
    for (const char* name : fields) {
      const QLatin1String k(name);
      const QJsonValue v = body.value(k);
      if (v.isUndefined() || v.isNull()) continue;
      if (!fieldOk(k, v, maxSide)) return false;
      rec.insert(k, v);
    }
    return true;
  }

}  // namespace stencil::net::pair
