#pragma once
// One side's inbound half of a link: frames in, whole messages out, every cap and stream rule
// checked as bytes arrive (contracts/pair/pair-contract.md §3–§4). Browser twin: the Reassembler
// in browser/js/net/pair/frames.js; corpus common/fixtures/pair/frames.json `receive`.
#include "PairFrames.hpp"

#include <QHash>
#include <QList>
#include <QPair>
#include <functional>

namespace stencil::net::pair {

  enum class Role { HOST, GUEST };

  struct PairMessage {
    FrameType type = FrameType::NONE;
    quint32 stream = 0;
    QJsonObject json;
    QJsonObject head;
    QByteArray body;
    bool bodiless = false;   // a request whose body the host dropped (§4)
  };

  // `error` set: the link closes with that code. `done` false: the frame completed nothing yet.
  struct Received {
    QString error;
    bool done = false;
    PairMessage msg;
  };

  class PairReassembler {
   public:
    // `awaiting(stream)`: a guest has that request open; `admitted()` false while a host's guest is unwelcomed,
    // its request or cancel refused before a byte is kept; `progress(stream)`: each frame of an awaited response.
    PairReassembler(Role role, const Caps& caps, std::function<bool(quint32)> awaiting = {},
                    std::function<bool()> admitted = {}, std::function<void(quint32)> progress = {});

    // The guest cancelled `stream`: what arrived of its response, and every later frame of it up to
    // the one with FIN, is dropped unbuffered. The oldest is forgotten past `maxStreams`.
    void forget(quint32 stream);

    Received push(const QByteArray& bytes);
    // A host's (§4): `wanted(head)` false drops that request's body as it arrives, unbuffered.
    std::function<bool(const QJsonObject& head)> wanted;
    // What the unfinished requests (a host) or responses (a guest) hold moved by `delta` bytes to `held`
    // (the u32, the head and the body kept); a close code refuses it. Unset: past caps.maxGuestBytes, bodyTooLarge.
    std::function<QString(qint64 delta, qint64 held)> hold;
    // A guest's (§4): the most the response body on `stream` may hold, under caps.maxBodyBytes; unset, that cap.
    std::function<qint64(quint32 stream)> bodyCap;
    // Cancelled streams whose FIN has not come: each still holds one of the host's `maxStreams`.
    int droppingCount() const { return int(dropping.size()); }

   private:
    struct Partial {
      QByteArray bytes;       // what is kept: all of it, or the head alone once its body is unwanted
      qint64 size = 0;        // what arrived
      qint64 headLen = -1;
      bool headSeen = false;
      bool kept = true;
      qint64 cap = 0;         // the most its body may hold
    };
    using Key = QPair<int, quint32>;

    QString checkStream(FrameType type, quint32 stream);
    QString append(FrameType type, Partial& m, const QByteArray& payload);
    QString keep(qint64 delta);
    void release(const Partial& m) { keep(-m.bytes.size()); }
    Received finish(FrameType type, quint32 stream, Partial m);

    Role role;
    Caps caps;
    std::function<bool(quint32)> awaiting;
    std::function<bool()> admitted;
    std::function<void(quint32)> progress;
    QList<quint32> dropping;
    qint64 held = 0;   // bytes kept for unfinished requests or responses
    QHash<Key, Partial> open;
    quint32 lastRequest = 0;
    quint32 lastEvent = 0;
  };

}  // namespace stencil::net::pair
