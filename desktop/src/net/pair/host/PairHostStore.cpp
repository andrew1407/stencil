#include "PairHostStore.hpp"
#include "PairFields.hpp"

#include <QCryptographicHash>
#include <QDateTime>
#include <QPointer>
#include <QRegularExpression>
#include <algorithm>

namespace stencil::net::pair {

  namespace {
    const char* const PATCH_FIELDS[] = {"name", "color", "description", "keywords", "blankColor", "expiresAt"};
    const char* const CREATE_FIELDS[] = {"name",     "source",     "resource", "color",  "description", "keywords",
                                         "blankColor", "hasImage", "imageW",   "imageH", "expiresAt"};
    const char* const OMIT_EMPTY[] = {"expiresAt", "source", "resource", "color", "description", "blankColor",
                                      "originalHash"};

    // JavaScript's truthiness, which the browser's records are judged by.
    bool truthy(const QJsonValue& v) {
      switch (v.type()) {
        case QJsonValue::Bool: return v.toBool();
        case QJsonValue::Double: return v.toDouble() != 0;
        case QJsonValue::String: return !v.toString().isEmpty();
        case QJsonValue::Array:
        case QJsonValue::Object: return true;
        default: return false;
      }
    }

    QString randomId() { return QStringLiteral("pp") + randomWord(10); }
  }  // namespace

  bool isFileKind(const QString& k) {
    return k == QLatin1String("original") || k == QLatin1String("result") || isFilestoreOnlyKind(k);
  }

  bool isFilestoreOnlyKind(const QString& k) {
    static const QRegularExpression variant(QRegularExpression::anchoredPattern(QStringLiteral("variant[1-8]")));
    return k == QLatin1String("video") || k == QLatin1String("chat") || variant.match(k).hasMatch();
  }

  QJsonObject wireRecord(const QJsonObject& rec) {
    QJsonObject out = rec;
    for (const char* k : OMIT_EMPTY)
      if (!truthy(out.value(QLatin1String(k)))) out.remove(QLatin1String(k));
    if (out.value("keywords").toArray().isEmpty()) out.remove("keywords");
    if (!truthy(out.value("blank"))) out.remove("blank");
    if (!truthy(out.value("hasResult"))) out.remove("hasResult");
    out.remove("layout");
    return out;
  }

  PairHostStore::PairHostStore(PairBacking backing, QObject* parent)
      : QObject(parent), backing(std::move(backing)), now([] { return QDateTime::currentMSecsSinceEpoch(); }) {}

  int PairHostStore::indexOf(const QString& id) const {
    for (int i = 0; i < entries.size(); ++i)
      if (entries[i].record.value("id").toString() == id) return i;
    return -1;
  }

  QStringList PairHostStore::ids() const {
    QStringList out;
    for (const PairEntry& e : entries) out << e.record.value("id").toString();
    return out;
  }

  void PairHostStore::announce(const QString& kind, const QJsonObject& rec) {
    emit projectEvent(QJsonObject{{"type", "project-event"}, {"event", kind}, {"project", wireRecord(rec)}});
  }

  QJsonObject PairHostStore::share(const PairEntry& entry) {
    if (const int held = indexOf(entry.record.value("id").toString()); held >= 0) return wireRecord(entries[held].record);
    PairEntry e = entry;
    QJsonObject rec{{"version", 0}, {"hasImage", false}, {"imageW", 0}, {"imageH", 0}};
    for (auto it = entry.record.begin(); it != entry.record.end(); ++it) rec.insert(it.key(), it.value());
    rec.insert("blank", truthy(rec.value("blankColor")));
    rec.insert("hasResult", truthy(rec.value("hasResult")) || e.files.contains("result"));
    const QJsonObject wire = wireRecord(rec);
    if (charges.recordTooLarge(wire)) return QJsonObject();
    for (PairFile& f : e.files)
      if (f.ext.isEmpty()) f.ext = QStringLiteral("png");
    e.record = rec;
    entries << e;
    return wire;
  }

  bool PairHostStore::unshare(const QString& id) {
    const int at = indexOf(id);
    if (at < 0) return false;
    entries.removeAt(at);
    charges.dropProject(id);
    announce(QStringLiteral("deleted"), QJsonObject{{"id", id}});
    return true;
  }

  QJsonArray PairHostStore::list() const {
    QList<QJsonObject> recs;
    for (const PairEntry& e : entries) recs << wireRecord(e.record);
    std::stable_sort(recs.begin(), recs.end(), [](const QJsonObject& a, const QJsonObject& b) {
      return a.value("updatedAt").toDouble() > b.value("updatedAt").toDouble();
    });
    QJsonArray out;
    for (const QJsonObject& r : recs) out.append(r);
    return out;
  }

  bool PairHostStore::get(const QString& id, QJsonObject& project, QJsonValue& layout) const {
    const int at = indexOf(id);
    if (at < 0) return false;
    project = wireRecord(entries[at].record);
    layout = entries[at].layout;
    return true;
  }

  qint64 PairHostStore::version(const QString& id) const {
    const int at = indexOf(id);
    return at < 0 ? -1 : static_cast<qint64>(entries[at].record.value("version").toDouble());
  }

  QString PairHostStore::create(const QJsonObject& body, bool guest, QJsonObject& out) {
    const qint64 t = now();
    QJsonObject rec{{"id", backing.newId ? backing.newId() : randomId()}, {"createdAt", double(t)},
                    {"updatedAt", double(t)}, {"version", 0}, {"hasImage", false}, {"imageW", 0}, {"imageH", 0}};
    if (!takeFields(CREATE_FIELDS, body, rec, caps().maxRecordSide)) return QStringLiteral("bad");
    if (!truthy(rec.value("name"))) rec.insert("name", QStringLiteral("Untitled"));
    rec.insert("blank", truthy(rec.value("blankColor")));
    if (charges.recordTooLarge(wireRecord(rec))) return QStringLiteral("bad");
    const QJsonValue layout = body.value("layout").isUndefined() ? QJsonValue(QJsonValue::Null) : body.value("layout");
    if (guest) {
      const QString id = rec.value("id").toString();
      const qint64 size = PairCharges::jsonSize(rec) + PairCharges::jsonSize(layout);
      if (!charges.projectsLeft() || !charges.fits(id, QStringLiteral("json"), size)) return QStringLiteral("full");
      charges.countProject(id);
      charges.charge(id, QStringLiteral("json"), size);
    }
    entries << PairEntry{rec, layout, {}};
    if (backing.created) backing.created(wireRecord(rec), layout);
    announce(QStringLiteral("created"), rec);
    out = wireRecord(rec);
    return QString();
  }

  void PairHostStore::bump(PairEntry& e) {
    const qint64 updated = static_cast<qint64>(e.record.value("updatedAt").toDouble());
    e.record.insert("version", e.record.value("version").toDouble() + 1);
    e.record.insert("updatedAt", double(std::max(now(), updated + 1)));
  }

  QString PairHostStore::update(const QString& id, const QJsonObject& patch, QJsonObject& out, bool guest) {
    const int at = indexOf(id);
    if (at < 0) return QStringLiteral("notFound");
    PairEntry& e = entries[at];
    const QJsonValue v = patch.value("version");
    const bool current = v.isUndefined() || v.isNull() ? e.record.value("version").toDouble() == 0
                                                       : v.isDouble() && v.toDouble() == e.record.value("version").toDouble();
    if (!current) return QStringLiteral("conflict");
    // Measured on a trial copy, committed only once it fits.
    QJsonObject record = e.record;
    if (!takeFields(PATCH_FIELDS, patch, record, caps().maxRecordSide)) return QStringLiteral("bad");
    // A photo takes no colour from a guest: the field would mark it a blank, and the guest's next
    // colour would then have the host redraw the photo as a solid page (§6a).
    if (guest && truthy(e.record.value("hasImage")) && e.record.value("blankColor").toString().isEmpty())
      record.remove("blankColor");
    record.insert("blank", truthy(record.value("blankColor")));
    if (charges.recordTooLarge(wireRecord(record))) return QStringLiteral("bad");
    // A guest's new colour on a stored blank: the host redraws the picture, as the guest may not (§6a).
    const QString was = e.record.value("blankColor").toString(), next = record.value("blankColor").toString();
    const bool recolour = guest && !was.isEmpty() && truthy(e.record.value("hasImage")) && !next.isEmpty() && next != was;
    const QJsonValue layout = patch.contains("layout") && !patch.value("layout").isNull() ? patch.value("layout") : e.layout;
    const qint64 size = guest ? PairCharges::jsonSize(record) + PairCharges::jsonSize(layout) : 0;
    if (guest && !charges.fits(id, QStringLiteral("json"), size)) return QStringLiteral("full");
    charges.charge(id, QStringLiteral("json"), size);
    e.record = record;
    e.layout = layout;
    bump(e);
    if (backing.updated) backing.updated(wireRecord(e.record), e.layout);
    announce(QStringLiteral("updated"), e.record);
    out = wireRecord(e.record);
    if (recolour && backing.blankRecoloured)
      backing.blankRecoloured(out, [self = QPointer<PairHostStore>(this), id](const QByteArray& png, int w, int h) {
        if (QJsonObject written; self) self->putFile(id, QStringLiteral("original"), png, QStringLiteral("png"), w, h, written);
      });
    return QString();
  }

  QString PairHostStore::putFile(const QString& id, const QString& kind, const QByteArray& bytes,
                                 const QString& ext, int w, int h, QJsonObject& written, bool guest) {
    const int at = indexOf(id);
    if (at < 0) return QStringLiteral("notFound");
    if (guest && !charges.fits(id, kind, bytes.size())) return QStringLiteral("full");
    PairEntry& e = entries[at];
    const QString hash = kind == QLatin1String("original")
        ? QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex())
        : QString();
    charges.charge(id, kind, guest ? bytes.size() : 0);
    e.files.insert(kind, PairFile{bytes, ext});
    if (!hash.isEmpty()) {
      e.record.insert("hasImage", true);
      e.record.insert("imageW", w);
      e.record.insert("imageH", h);
      e.record.insert("originalHash", hash);
    }
    if (kind == QLatin1String("result")) e.record.insert("hasResult", true);
    bump(e);
    if (backing.fileWritten) backing.fileWritten(wireRecord(e.record), kind, bytes, ext);
    announce(QStringLiteral("updated"), e.record);
    written = QJsonObject{{"path", QStringLiteral("projects/%1/%2.%3").arg(id, kind, ext)}, {"w", w}, {"h", h}};
    if (!hash.isEmpty()) written.insert("originalHash", hash);
    return QString();
  }

  QString PairHostStore::getFile(const QString& id, const QString& kind, PairFile& file) const {
    const int at = indexOf(id);
    if (at < 0) return QStringLiteral("notFound");
    if (!entries[at].files.contains(kind)) return QStringLiteral("noFile");
    file = entries[at].files.value(kind);
    return QString();
  }

  QString PairHostStore::deleteFile(const QString& id, const QString& kind) {
    const int at = indexOf(id);
    if (at < 0) return QStringLiteral("notFound");
    charges.charge(id, kind, 0);
    entries[at].files.remove(kind);
    return QString();
  }

}  // namespace stencil::net::pair
