#include "PairReassembler.hpp"

#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <utility>

namespace stencil::net::pair {

  namespace {
    bool receives(Role role, FrameType t) {
      switch (t) {
        case FrameType::BYE:
        case FrameType::PING:
        case FrameType::PONG: return true;
        case FrameType::HELLO:
        case FrameType::REQUEST:
        case FrameType::CANCEL: return role == Role::HOST;
        case FrameType::WELCOME:
        case FrameType::RESPONSE:
        case FrameType::EVENT: return role == Role::GUEST;
        default: return false;
      }
    }

    bool isHeaders(const QJsonValue& v) {
      if (!v.isObject()) return false;
      const QJsonObject h = v.toObject();
      for (auto it = h.begin(); it != h.end(); ++it)
        if (!it.value().isString()) return false;
      return true;
    }

    bool validHead(FrameType type, const QJsonObject& h) {
      if (type == FrameType::REQUEST)
        return h.value("method").isString() && h.value("path").isString() &&
               h.value("path").toString().startsWith('/') && h.value("query").isString() &&
               isHeaders(h.value("headers"));
      const QJsonValue s = h.value("status");
      const double d = s.toDouble();
      return s.isDouble() && std::floor(d) == d && d >= 100 && d <= 599 && isHeaders(h.value("headers"));
    }

    Received failed(const char* code) {
      Received r;
      r.error = QLatin1String(code);
      return r;
    }
  }  // namespace

  PairReassembler::PairReassembler(Role role, const Caps& caps, std::function<bool(quint32)> awaiting,
                                   std::function<bool()> admitted, std::function<void(quint32)> progress)
      : role(role), caps(caps), awaiting(std::move(awaiting)), admitted(std::move(admitted)),
        progress(std::move(progress)) {}

  void PairReassembler::forget(quint32 stream) {
    release(open.take({int(FrameType::RESPONSE), stream}));
    dropping.removeAll(stream);
    dropping << stream;
    if (dropping.size() > caps.maxStreams) dropping.removeFirst();
  }

  Received PairReassembler::push(const QByteArray& bytes) {
    Frame f;
    Received r;
    if (!decodeFrame(bytes, caps, f, r.error)) return r;
    if (!receives(role, f.type)) return failed("unexpectedType");
    if ((f.type == FrameType::REQUEST || f.type == FrameType::CANCEL) && admitted && !admitted())
      return failed("beforeHello");
    if (f.type == FrameType::RESPONSE && dropping.contains(f.stream)) {
      if (f.fin && dropping.removeAll(f.stream) && progress) progress(f.stream);
      return r;
    }
    r.error = checkStream(f.type, f.stream);
    if (!r.error.isEmpty()) return r;
    if (f.type == FrameType::RESPONSE && progress) progress(f.stream);
    if (isEmptyType(f.type)) {
      if (!f.payload.isEmpty() || !f.fin) return failed("badFrame");
      if (f.type == FrameType::CANCEL) release(open.take({int(FrameType::REQUEST), f.stream}));
      r.done = true;
      r.msg.type = f.type;
      r.msg.stream = f.stream;
      return r;
    }
    const Key key{int(f.type), f.stream};
    auto it = open.find(key);
    if (it == open.end()) {
      // §4: requests and responses hold at most `maxStreams` open; the other messages share one lane, one at a time.
      const auto laned = [](int t) { return t == int(FrameType::REQUEST) || t == int(FrameType::RESPONSE); };
      const bool mine = laned(int(f.type));
      int same = 0;
      for (auto k = open.keyBegin(); k != open.keyEnd(); ++k) same += laned(k->first) == mine;
      if (mine ? same >= caps.maxStreams : same > 0 && !f.fin) return failed("tooManyStreams");
      Partial fresh;
      fresh.cap = f.type == FrameType::RESPONSE && bodyCap ? std::min(caps.maxBodyBytes, bodyCap(f.stream)) : caps.maxBodyBytes;
      it = open.insert(key, fresh);
    }
    r.error = append(f.type, *it, f.payload);
    if (!r.error.isEmpty() || !f.fin) return r;
    Partial m = std::move(*it);
    open.erase(it);
    if (!isJsonType(f.type)) release(m);
    return finish(f.type, f.stream, std::move(m));
  }

  QString PairReassembler::checkStream(FrameType type, quint32 stream) {
    const QString bad = QStringLiteral("badStream");
    const bool zero = type == FrameType::HELLO || type == FrameType::WELCOME || type == FrameType::BYE ||
                      type == FrameType::PING || type == FrameType::PONG;
    if (zero) return stream != 0 ? bad : QString();
    if (type == FrameType::EVENT) {
      if (stream == 0 || stream % 2 != 0) return bad;
      if (!open.contains({int(type), stream})) {
        if (stream <= lastEvent) return bad;
        lastEvent = stream;
      }
      return QString();
    }
    if (stream % 2 != 1) return bad;
    if (type == FrameType::RESPONSE) return awaiting && awaiting(stream) ? QString() : bad;
    if (type == FrameType::CANCEL) return stream > lastRequest ? bad : QString();
    if (!open.contains({int(type), stream})) {
      if (stream <= lastRequest) return bad;
      lastRequest = stream;
    }
    return QString();
  }

  QString PairReassembler::append(FrameType type, Partial& m, const QByteArray& payload) {
    m.size += payload.size();
    if (isJsonType(type)) {
      if (m.size > caps.maxJsonBytes) return QStringLiteral("jsonTooLarge");
      m.bytes += payload;
      return QString();
    }
    const qint64 was = m.bytes.size();
    if (m.kept) m.bytes += payload;
    if (m.headLen < 0 && m.size >= 4) {
      m.headLen = qFromBigEndian<quint32>(m.bytes.constData());
      if (m.headLen > caps.maxHeadBytes) return QStringLiteral("headTooLarge");
    }
    if (m.headLen >= 0 && m.size - 4 - m.headLen > m.cap) return QStringLiteral("bodyTooLarge");
    // A request's head is whole: a body the host does not want is dropped from here on, unbuffered and uncounted.
    if (type == FrameType::REQUEST && !m.headSeen && m.headLen >= 0 && m.size >= 4 + m.headLen) {
      m.headSeen = true;
      QJsonObject head;
      if (!parseObject(m.bytes.mid(4, m.headLen), head, caps) || !validHead(type, head))
        return QStringLiteral("badHead");
      if (wanted && !wanted(head)) {
        m.kept = false;
        m.bytes.truncate(4 + m.headLen);
      }
    }
    return keep(m.bytes.size() - was);
  }

  QString PairReassembler::keep(qint64 delta) {
    if (!delta) return QString();
    held += delta;
    if (hold) return hold(delta, held);
    return held > caps.maxGuestBytes ? QStringLiteral("bodyTooLarge") : QString();
  }

  Received PairReassembler::finish(FrameType type, quint32 stream, Partial m) {
    Received r;
    r.msg.type = type;
    r.msg.stream = stream;
    if (isJsonType(type)) {
      if (!parseObject(m.bytes, r.msg.json, caps)) return failed("badJson");
      r.done = true;
      return r;
    }
    if (m.headLen < 0 || m.bytes.size() < 4 + m.headLen) return failed("badHead");
    if (!parseObject(m.bytes.mid(4, m.headLen), r.msg.head, caps) || !validHead(type, r.msg.head))
      return failed("badHead");
    r.msg.body = std::move(m.bytes.remove(0, 4 + m.headLen));   // in place: a 64 MiB body is not copied
    r.msg.bodiless = !m.kept;
    r.done = true;
    return r;
  }

}  // namespace stencil::net::pair
