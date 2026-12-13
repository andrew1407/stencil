#pragma once
// The pairing wire: the 10-byte big-endian frame header, a message cut into frames and a stream
// body's head + bytes (contracts/pair/pair-contract.md §3). Browser twin: browser/js/net/pair/
// frames.js; corpus common/fixtures/pair/frames.json. Errors are the contract's close codes.
#include "PairConfig.hpp"

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>

namespace stencil::net::pair {

  enum class FrameType { NONE, HELLO, WELCOME, BYE, REQUEST, RESPONSE, EVENT, CANCEL, PING, PONG };

  // The contract's word for a type ("hello" …), and back; NONE for an unknown word.
  QString typeName(FrameType t);
  FrameType typeNamed(const QString& name);
  bool isJsonType(FrameType t);
  bool isEmptyType(FrameType t);

  struct Frame {
    FrameType type = FrameType::NONE;
    quint32 stream = 0;
    bool fin = true;
    QByteArray payload;
  };

  QByteArray encodeFrame(const Frame& f);
  // False with `error` set to the close code the frame earns.
  bool decodeFrame(const QByteArray& bytes, const Caps& caps, Frame& out, QString& error);

  // One message as frames of at most `maxChunk` bytes, each full but the last, which carries FIN;
  // empty when `maxChunk` leaves no room for a payload byte.
  QList<QByteArray> chunkMessage(FrameType type, quint32 stream, const QByteArray& bytes, int maxChunk);

  QByteArray jsonBytes(const QJsonObject& obj);
  // The u32 head length, the head's UTF-8 JSON text, then the body.
  QByteArray streamBody(const QByteArray& headJson, const QByteArray& body = QByteArray());

  // §4: each `[` or `{` outside a string is one level; true past `caps.maxJsonDepth`, at a close with none
  // open, or past `caps.maxJsonValues` `[`, `{` and `,` outside strings, judged before any parse.
  bool jsonOverCaps(const QByteArray& bytes, const Caps& caps);
  // A UTF-8 JSON object, or false (bad UTF-8, not JSON, not an object, past `caps`' depth or values).
  bool parseObject(const QByteArray& bytes, QJsonObject& out, const Caps& caps = config().caps);

  // Where the host's editor leads (§6a): `projectId` empty while it shows none, `name` then "".
  struct PairFocus {
    QString projectId;
    QString name;
  };
  // A focus event is data (browser tunnel.js focusOf): an id of 1 to `caps.maxIdChars` or null, a
  // name cut to `caps.maxProjectNameChars` without control characters; false drops anything else.
  bool focusOf(const QJsonObject& event, PairFocus& out);

}  // namespace stencil::net::pair
