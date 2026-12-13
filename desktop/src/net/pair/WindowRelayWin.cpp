// The window relay's Windows half. A named pipe is no file in the private folder: any local process may
// make the name first, so the listening end takes the name's first instance (user-only DACL) before Qt
// joins it, and the dialling end lets a listener answer only when it runs as this user. Built on Windows
// alone (cmake/sources/io.cmake); elsewhere WindowRelay.hpp's plain forms stand in.
#include "WindowRelay.hpp"

#include <QLocalServer>
#include <QLocalSocket>
#include <QString>
#include <QtGlobal>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#pragma comment(lib, "advapi32.lib")

namespace stencil::net::pair {

  namespace {
    struct HandleCloser {
      void operator()(HANDLE h) const {
        if (h && h != INVALID_HANDLE_VALUE) CloseHandle(h);
      }
    };
    using Handle = std::unique_ptr<void, HandleCloser>;

    Handle owned(HANDLE h) { return Handle(h == INVALID_HANDLE_VALUE ? nullptr : h); }

    // The TOKEN_USER bytes of `process`'s token; empty when they cannot be read.
    std::vector<BYTE> userOf(HANDLE process) {
      HANDLE raw = nullptr;
      if (!OpenProcessToken(process, TOKEN_QUERY, &raw)) return {};
      const Handle token(raw);
      DWORD size = 0;
      GetTokenInformation(token.get(), TokenUser, nullptr, 0, &size);
      if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || size == 0) return {};
      std::vector<BYTE> bytes(size);
      if (!GetTokenInformation(token.get(), TokenUser, bytes.data(), size, &size)) return {};
      return bytes;
    }

    PSID sidOf(std::vector<BYTE>& user) { return reinterpret_cast<TOKEN_USER*>(user.data())->User.Sid; }

    bool runsAsThisUser(QLocalSocket* s) {
      const auto pipe = reinterpret_cast<HANDLE>(s->socketDescriptor());
      ULONG pid = 0;
      if (!pipe || pipe == INVALID_HANDLE_VALUE || !GetNamedPipeServerProcessId(pipe, &pid)) return false;
      const Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
      if (!process) return false;
      std::vector<BYTE> theirs = userOf(process.get());
      std::vector<BYTE> mine = userOf(GetCurrentProcess());
      return !theirs.empty() && !mine.empty() && EqualSid(sidOf(theirs), sidOf(mine)) != FALSE;
    }
  }  // namespace

  bool listenerIsOwn(QLocalSocket* s) {
    const bool isOwn = s && runsAsThisUser(s);
    static bool isLogged = false;
    if (!isOwn && !std::exchange(isLogged, true))
      qWarning("stencil: a pairing relay pipe is held by another user's process or could not be checked; left out");
    return isOwn;
  }

  // The sentinel instance closes once Qt's own instance holds the name; nobody knows the id before its marker.
  bool listenFirst(QLocalServer* server, const QString& name) {
    std::vector<BYTE> user = userOf(GetCurrentProcess());
    if (user.empty()) return false;
    const PSID sid = sidOf(user);
    const DWORD aclSize = static_cast<DWORD>(sizeof(ACL) + sizeof(ACCESS_ALLOWED_ACE) - sizeof(DWORD)) + GetLengthSid(sid);
    std::vector<BYTE> aclBytes(aclSize);
    const auto acl = reinterpret_cast<PACL>(aclBytes.data());
    SECURITY_DESCRIPTOR sd{};
    if (!InitializeAcl(acl, aclSize, ACL_REVISION) || !AddAccessAllowedAce(acl, ACL_REVISION, FILE_ALL_ACCESS, sid) ||
        !InitializeSecurityDescriptor(&sd, SECURITY_DESCRIPTOR_REVISION) || !SetSecurityDescriptorDacl(&sd, TRUE, acl, FALSE))
      return false;
    SECURITY_ATTRIBUTES sa{static_cast<DWORD>(sizeof(SECURITY_ATTRIBUTES)), &sd, FALSE};
    // The open and pipe modes are qlocalserver_win.cpp's, so Qt's instances may join this one.
    const std::wstring path = (QStringLiteral("\\\\.\\pipe\\") + name).toStdWString();
    const Handle first(owned(CreateNamedPipeW(path.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                              PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                                              PIPE_UNLIMITED_INSTANCES, 0, 0, 0, &sa)));
    return first && server->listen(name);
  }

}  // namespace stencil::net::pair
