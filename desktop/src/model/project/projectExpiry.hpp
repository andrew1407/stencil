#pragma once
#include "ProjectsStore.hpp"

#include <QJsonValue>
#include <QtGlobal>

// A record's `expiresAt` as stored, for the session file and the server's project list and file
// meta alike: a number reads as core ProjectsStore::expiryStamp, anything else as 0 (kept forever).
namespace stencil::model {

  inline qint64 expiryStampOf(const QJsonValue& v) {
    return v.isDouble() ? core::ProjectsStore::expiryStamp(v.toDouble()) : 0;
  }

}  // namespace stencil::model
