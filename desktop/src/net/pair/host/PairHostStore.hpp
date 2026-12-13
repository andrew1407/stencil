#pragma once
// The host's shared set as the server's ProjectRecords: one version counter per project for the
// life of the pairing, the layout and file bytes, and every accepted write handed to the backing
// that persists it locally. Browser twin: browser/js/net/pair/host/store.js.
#include "PairCharges.hpp"

#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>

namespace stencil::net::pair {

  bool isFileKind(const QString& kind);
  // video, chat and variant1–8: deleted on their own, never with the project.
  bool isFilestoreOnlyKind(const QString& kind);
  // The record as the wire carries it: the server encoder's omitempty fields dropped, no layout.
  QJsonObject wireRecord(const QJsonObject& rec);

  struct PairFile {
    QByteArray bytes;
    QString ext;
  };

  // Each hook is optional; records reach it in their wire form.
  struct PairBacking {
    std::function<void(const QJsonObject& rec, const QJsonValue& layout)> created;
    std::function<void(const QJsonObject& rec, const QJsonValue& layout)> updated;
    std::function<void(const QJsonObject& rec, const QString& kind, const QByteArray& bytes, const QString& ext)>
        fileWritten;
    // A guest set a stored blank's new colour: the host redraws its picture and stores it through `write`.
    using BlankWrite = std::function<void(const QByteArray& png, int w, int h)>;
    std::function<void(const QJsonObject& rec, BlankWrite write)> blankRecoloured;
    std::function<QString()> newId;
  };

  struct PairEntry {
    QJsonObject record;
    QJsonValue layout = QJsonValue::Null;
    QHash<QString, PairFile> files;
  };

  class PairHostStore : public QObject {
    Q_OBJECT
   public:
    explicit PairHostStore(PairBacking backing, QObject* parent = nullptr);

    void setClock(std::function<qint64()> now) { this->now = std::move(now); }
    // The guests' caps this store charges against (pair.json's by default).
    void setCaps(const Caps& caps) { charges.setCaps(caps); }
    const Caps& caps() const { return charges.limits(); }
    // What guests' writes hold now.
    qint64 chargedBytes() const { return charges.total(); }
    QStringList ids() const;
    bool has(const QString& id) const { return indexOf(id) >= 0; }

    // An id already shared keeps its entry: one version counter per project for the pairing's life (§1).
    // A record past caps.maxRecordBytes could ride no event, so it is refused: an empty object, nothing shared (§6).
    QJsonObject share(const PairEntry& entry);
    bool unshare(const QString& id);
    QJsonArray list() const;
    // False for an id outside the set.
    bool get(const QString& id, QJsonObject& project, QJsonValue& layout) const;
    qint64 version(const QString& id) const;

    // A `guest` write is charged to the guests' caps, and is "full" when it would pass one; "bad" is a
    // field of the wrong type or a record over caps.maxRecordBytes. "" with the new record in `out`.
    QString create(const QJsonObject& body, bool guest, QJsonObject& out);
    // "notFound", "conflict" (a `version` that is not the current one), "full", "bad", or "" with `out` set.
    QString update(const QString& id, const QJsonObject& patch, QJsonObject& out, bool guest = false);
    QString putFile(const QString& id, const QString& kind, const QByteArray& bytes, const QString& ext,
                    int w, int h, QJsonObject& written, bool guest = false);
    // "notFound", "noFile", or "" with `file` set.
    QString getFile(const QString& id, const QString& kind, PairFile& file) const;
    QString deleteFile(const QString& id, const QString& kind);

   signals:
    // `{type: "project-event", event, project}` for every accepted write and every unshare.
    void projectEvent(const QJsonObject& msg);

   private:
    int indexOf(const QString& id) const;
    void announce(const QString& kind, const QJsonObject& rec);
    void bump(PairEntry& e);

    QList<PairEntry> entries;
    PairBacking backing;
    std::function<qint64()> now;
    PairCharges charges{config().caps};
  };

}  // namespace stencil::net::pair
