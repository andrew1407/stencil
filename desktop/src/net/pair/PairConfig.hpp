#pragma once
// The pairing's numbers and words, read once from common/config/pair.json (the qrc alias), the
// pair address `https://<linkId>.pair.invalid` (contracts/pair/pair-contract.md §7) and the STUN and
// TURN address shapes (§8). Browser twin: the PAIR imports of browser/js/net/pair/, core/connection/urlRules.js
// isPairAddress/pairAddress and net/pair/rtc/stun.js.
#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace stencil::net::pair {

  struct Caps {
    qint64 maxFrameBytes = 0;
    qint64 maxJsonBytes = 0;
    qint64 maxHeadBytes = 0;
    qint64 maxBodyBytes = 0;
    int maxJsonDepth = 0;   // each `[` or `{` outside a string one level, a top-level object 1 (§4)
    qint64 maxJsonValues = 0;   // each `[`, `{` and `,` outside a string one, by the same scan (§4)
    int maxStreams = 0;
    int maxGuests = 0;
    int maxNameChars = 0;
    // The guests' caps: the projects guests create, and the bytes their writes hold.
    int maxGuestProjects = 0;
    qint64 maxGuestBytes = 0;
    // A focus event's project id and name (contract §6a).
    int maxIdChars = 0;
    int maxProjectNameChars = 0;
    int maxRecordSide = 0;   // px, a record's imageW/imageH and a file's w/h (§6)
    // The shared chat's transcript length and one entry's words (contract §6c).
    int maxChatEntries = 0;
    int maxChatChars = 0;
    // A record's wire JSON, so it rides one event (§6); guests' chat messages waiting at once (§6c).
    qint64 maxRecordBytes = 0;
    int maxChatPending = 0;
    int maxChatPendingPerGuest = 0;
    // A message's pictures, one picture's decoded bytes, and what a host holds for its transcript in all (§6c).
    int maxChatImages = 0;
    qint64 maxChatImageBytes = 0;
    int maxChatImageSide = 0;   // px a side, as the picture's header declares it
    qint64 maxChatImagePixels = 0;
    qint64 maxChatImageStore = 0;
  };

  // ms
  struct Timing {
    int pingIntervalMs = 0;
    int idleTimeoutMs = 0;
    int helloTimeoutMs = 0;
    int requestTimeoutMs = 0;
    int gatherTimeoutMs = 0;
    int inviteTtlMs = 0;   // an invite unanswered this long is withdrawn
  };

  struct Config {
    bool loaded = false;
    int protocolVersion = 0;
    QHash<QString, int> types;
    int finFlag = 0;
    Caps caps;
    Timing timing;
    int chunkLoopback = 0;
    int chunkRtc = 0;
    qint64 bufferedHighBytes = 0;
    qint64 bufferedLowBytes = 0;
    QString channelLabel;
    QString addressSuffix;
    QString linkIdPattern;
    QString tokenPrefix;
    int tokenRandomBytes = 0;
    int tokenMaxPerLink = 0;   // a newer mint retires the oldest past this many
    QStringList chatGuestOps;  // the ops a guest's message to the shared chat may run (§6c)
    QStringList chatImageTypes;   // a shared chat picture's types, and the ids its host names them by
    QString chatImageIdPattern;
    qint64 chatMaxEntryId = 0;
    // What a guest may do (§6b): the levels, and the one an unchosen guest gets.
    QStringList accessLevels;
    QString accessDefault;
    QJsonObject code;
    int verifyDigits = 0;
    QStringList closeCodes;
    int turnSessionTtlMinutes = 0;   // a held TURN login's life (§8)
  };

  // Read once from the qrc; `loaded` false when it could not be.
  const Config& config();
  // §3: every frame's header; the contract fixes it, so a missing pair.json never sizes a read.
  inline constexpr int HEADER_BYTES = 10;
  // `n` characters of [a-z0-9], and `n` bytes, from the system's secure generator.
  QString randomWord(int n);
  QByteArray randomBytes(int n);

  // §4: a cap in characters counts code points, so every surface cuts and refuses at the same place.
  inline qsizetype charCount(const QString& s) {
    qsizetype n = s.size();
    for (qsizetype i = 0; i + 1 < s.size(); ++i) n -= s.at(i).isHighSurrogate() && s.at(i + 1).isLowSurrogate();
    return n;
  }
  inline QString cutChars(const QString& s, qsizetype max) {
    qsizetype at = 0;
    for (qsizetype n = 0; n < max && at < s.size(); ++n)
      at += s.at(at).isHighSurrogate() && at + 1 < s.size() && s.at(at + 1).isLowSurrogate() ? 2 : 1;
    return s.left(at);
  }
  // Leading and trailing ASCII white space gone (space, tab, CR, LF), as a chat message is measured (§6).
  QString trimAscii(const QString& s);

  // §4: well-formed (a lone surrogate is U+FFFD), C0, DEL, C1 and the bidi and format controls removed,
  // then cut to `max` code points: a peer's string is shown, never read.
  QString cleanPeerText(const QString& text, int max);
  inline QString cleanPeerName(const QString& name) { return cleanPeerText(name, config().caps.maxNameChars); }

  // What this desktop calls itself to a peer (contracts/pair §5): the host name's first label, never
  // a project's or a file's; `Stencil` for none or localhost (browser twin: net/pair/deviceName.js).
  inline QString deviceName(const QString& hostName) {
    const QString n = hostName.section(QLatin1Char('.'), 0, 0).trimmed();
    return n.isEmpty() || n.compare(QLatin1String("localhost"), Qt::CaseInsensitive) == 0 ? QStringLiteral("Stencil") : n;
  }

  // `scheme:`, a host (a name or a bracketed IPv6 address) and an optional port 1–65535 (§8,
  // fixtures/pair/addresses.json `stun`, `turn`). No login, query or `turns:`: libjuice relays over UDP alone.
  bool isIceAddress(const QString& scheme, const QString& text);
  inline bool isStunAddress(const QString& text) { return isIceAddress(QStringLiteral("stun"), text); }
  inline bool isTurnAddress(const QString& text) { return isIceAddress(QStringLiteral("turn"), text); }

  // A TURN relay and the user's login to it; the login rides no code, URL or file (§8).
  struct TurnServer {
    QString url;   // "turn:host[:port]"
    QString username;
    QString password;
    bool isSet() const { return !url.isEmpty() && !username.isEmpty() && !password.isEmpty(); }
  };

  bool isLinkId(const QString& id);
  // Empty for an id outside `address.linkIdPattern`.
  QString pairAddress(const QString& linkId);
  bool isPairHost(const QString& host);
  bool isPairAddress(const QString& url);

  // An access word the contract names (§6b); anything else changes nothing.
  inline bool isAccess(const QString& a) { return config().accessLevels.contains(a); }

  // What a new guest may do until its host changes it: Settings' choice, pair.json's default until one is made.
  // Browser twin: core/settings/pairAccess.js.
  inline QString& newGuestAccessSlot() { static QString chosen; return chosen; }
  inline QString newGuestAccess() { return isAccess(newGuestAccessSlot()) ? newGuestAccessSlot() : config().accessDefault; }
  // True when the access in force moved, so an open Pairing window's untouched choices follow it.
  inline bool setNewGuestAccess(const QString& a) {
    const QString was = newGuestAccess();
    newGuestAccessSlot() = isAccess(a) ? a : QString();
    return newGuestAccess() != was;
  }

  // What a guest is told where only the host may replace or remove (browser net/pair/links.js HOST_OWNS).
  inline constexpr const char* HOST_OWNS = "Only the host can replace or remove the host's image";

}  // namespace stencil::net::pair
