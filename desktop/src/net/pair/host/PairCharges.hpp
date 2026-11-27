#pragma once
// What guests' writes hold against the guests' caps (contracts/pair/pair-contract.md §6): a charge
// per (project, slot) — `json` for the record and layout, else a file kind — whose rewrite swaps
// it and whose delete gives it back, a running total, and the shared projects guests created.
// Browser twin: the #charges of browser/js/net/pair/host/store.js.
#include "PairConfig.hpp"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QSet>
#include <QString>

namespace stencil::net::pair {

  class PairCharges {
   public:
    explicit PairCharges(const Caps& caps) : caps(caps) {}

    void setCaps(const Caps& c) { caps = c; }
    const Caps& limits() const { return caps; }
    qint64 total() const { return charged; }
    bool projectsLeft() const { return guestMade.size() < caps.maxGuestProjects; }
    // True for a record too large to ride one event (§6).
    bool recordTooLarge(const QJsonObject& wire) const { return jsonSize(wire) > caps.maxRecordBytes; }
    void countProject(const QString& id) { guestMade.insert(id); }

    // Whether `n` bytes in this slot, in place of what it holds now, stay within maxGuestBytes.
    bool fits(const QString& id, const QString& slot, qint64 n) const {
      return charged - charges.value(key(id, slot)) + n <= caps.maxGuestBytes;
    }

    // The slot now holds `n` bytes; 0 gives its charge back.
    void charge(const QString& id, const QString& slot, qint64 n) {
      const QString k = key(id, slot);
      charged += n - charges.value(k);
      if (n) charges.insert(k, n);
      else charges.remove(k);
    }

    // An unshared project gives back everything it held.
    void dropProject(const QString& id) {
      guestMade.remove(id);
      const QString prefix = id + QLatin1Char('\n');
      for (const QString& k : charges.keys())
        if (k.startsWith(prefix)) charge(id, k.mid(prefix.size()), 0);
    }

    // A value's compact UTF-8 JSON, 0 for none.
    static qint64 jsonSize(const QJsonValue& v) {
      if (v.isNull() || v.isUndefined()) return 0;
      if (v.isObject()) return QJsonDocument(v.toObject()).toJson(QJsonDocument::Compact).size();
      if (v.isArray()) return QJsonDocument(v.toArray()).toJson(QJsonDocument::Compact).size();
      return QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact).size() - 2;
    }

   private:
    static QString key(const QString& id, const QString& slot) { return id + QLatin1Char('\n') + slot; }

    QHash<QString, qint64> charges;
    qint64 charged = 0;
    QSet<QString> guestMade;   // ids guests created: each holds a place in maxGuestProjects until unshared
    Caps caps;
  };

}  // namespace stencil::net::pair
