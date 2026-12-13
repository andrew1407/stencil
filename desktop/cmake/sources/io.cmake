# The server client, the fetch guard, local persistence and the media loader.

# Local persistence (io/fileStore.hpp) is four TUs behind a private io header: the layout
# JSON, the project file and chat doc, the settings, and the session/projects/hotkeys.
set(STENCIL_FILESTORE_SOURCES
  src/io/fileStore.cpp
  src/io/fileStoreProject.cpp
  src/io/fileStoreSettings.cpp
  src/io/fileStoreSession.cpp)

# The untrusted-fetch guard (net/fetchGuard.hpp) and the SSRF table it judges addresses by; it refuses
# a pair address by net/pair/PairConfig.hpp.
set(STENCIL_FETCHGUARD_SOURCES
  src/net/fetchGuard.cpp
  src/net/blockedRanges.cpp
  src/net/pair/PairConfig.cpp)

# The REST client and connection manager (net/ServerClient.hpp) are five TUs: the request
# plumbing, the project calls, the file calls, the guarded writes and invites, and the
# ConnectionManager; its requests leave through net/RequestTransport.hpp.
set(STENCIL_SERVERCLIENT_SOURCES
  src/net/blockedRanges.cpp          # a server address is judged by the SSRF table's serverTarget
  src/net/fetchGuard.cpp             # …through the guard's own literal reading
  src/net/RequestTransport.cpp
  src/net/ServerClient.cpp
  src/net/ServerClientProjects.cpp
  src/net/ServerClientFiles.cpp
  src/net/ServerClientWrites.cpp
  src/net/ServerClientManager.cpp
  src/net/pair/PairConfig.cpp)       # a pair address is never saved or dialled

# Direct pairing (net/pair/PairSession.hpp): the wire, the link and its endpoint, the guest's
# tunnel, the radio seams, the host's store, responder and guests, and the signaling codes. The
# WebRTC body is cmake/StencilPairRadios.cmake's, linked into the app alone.
set(STENCIL_PAIR_SOURCES
  src/net/pair/PairConfig.cpp
  src/net/pair/PairFrames.cpp
  src/net/pair/PairReassembler.cpp
  src/net/pair/PairLink.cpp
  src/net/pair/PairEndpoint.cpp
  src/net/pair/PairTunnel.cpp
  src/net/pair/PairTunnelRequests.cpp
  src/net/pair/PairSession.cpp
  src/net/pair/PairSignaling.cpp
  src/net/pair/PairChat.cpp
  src/net/pair/WindowRelay.cpp
  src/net/pair/WindowRelayDial.cpp
  src/net/pair/host/PairHostStore.cpp
  src/net/pair/host/PairResponder.cpp
  src/net/pair/host/PairChatRoute.cpp
  src/net/pair/host/PairFileRoute.cpp
  src/net/pair/host/PairHost.cpp
  src/net/pair/host/PairHostChat.cpp
  src/net/pair/rtc/CappedInflate.cpp
  src/net/pair/rtc/PairCodes.cpp)
# The relay's pipe-owner checks: on Windows a pipe name is no file in the private folder.
if(WIN32)
  list(APPEND STENCIL_PAIR_SOURCES src/net/pair/WindowRelayWin.cpp)
endif()

list(APPEND STENCIL_GUI_SOURCES
  ${STENCIL_SERVERCLIENT_SOURCES}
  ${STENCIL_PAIR_SOURCES}
  src/net/LiveFeed.cpp
  src/net/connectionStore.cpp
  ${STENCIL_FETCHGUARD_SOURCES}
  ${STENCIL_FILESTORE_SOURCES}
  src/io/deferredWrite.cpp
  src/io/MediaLoader.cpp
  src/io/MediaLoaderVideo.cpp
  src/io/clip/gifFrames.cpp
  src/io/clip/gifPlayback.cpp
  src/io/mediaTypes.cpp)
