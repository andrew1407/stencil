# Direct pairing (net/pair/): the four shared corpora of common/fixtures/pair/ with the pair
# address and its guards, and a host and a guest over loopback links through the real sync controller.

stencil_headless_test(stencil_paircorpus_headless
  SOURCES tests/net/pair/pairFrames.headless.cpp tests/net/pair/pairCodes.headless.cpp
    tests/net/pair/pairRoutes.headless.cpp tests/net/pair/pairHello.headless.cpp src/io/deepLink.cpp
    ${STENCIL_PAIR_SOURCES} ${STENCIL_SERVERCLIENT_SOURCES} ${STENCIL_FETCHGUARD_SOURCES} resources/app.qrc
  DEFS ${STENCIL_FIXTURE_WALKER_DEFS}
  LIBS stencil_core Qt6::Core Qt6::Network)

# The capped inflater fuzzed: inputs fenced by an unreadable page, every result held to the cap.
stencil_headless_test(stencil_pairinflatefuzz_headless
  SOURCES tests/net/pair/pairInflateFuzz.headless.cpp src/net/pair/rtc/CappedInflate.cpp
  LIBS Qt6::Core)

# The host's guards over a hand-driven link: beforeHello, tooManyStreams on a stalled link, a welcome
# that cannot leave, a guest gone while asked, the token cap, and the welcome name cleaned.
stencil_headless_test(stencil_pairhostguards_headless
  SOURCES tests/net/pair/pairHostGuards.headless.cpp
    ${STENCIL_PAIR_SOURCES} ${STENCIL_SERVERCLIENT_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Core Qt6::Network)

# A link under load: lanes take turns, unwanted bodies are dropped, the in-flight bound, a stalled writer.
stencil_headless_test(stencil_pairwire_headless
  SOURCES tests/net/pair/pairWire.headless.cpp
    ${STENCIL_PAIR_SOURCES} ${STENCIL_SERVERCLIENT_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Core Qt6::Network)

# A guest's removal heard by the host, and an unshared guest project giving its place back.
stencil_headless_test(stencil_pairguestremovals_headless
  SOURCES tests/net/pair/pairGuestRemovals.headless.cpp
    ${STENCIL_PAIR_SOURCES} ${STENCIL_SERVERCLIENT_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Core Qt6::Network)

# A guest's new blank colour: the host is asked to redraw the picture, and stores what it draws.
stencil_headless_test(stencil_pairblank_headless
  SOURCES tests/net/pair/pairBlankRecolour.headless.cpp
    ${STENCIL_PAIR_SOURCES} ${STENCIL_SERVERCLIENT_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Core Qt6::Network)

# Slow links and given-up requests: a timeout only after silence, a late answer dropped with the link up.
stencil_headless_test(stencil_paircancel_headless
  SOURCES tests/net/pair/pairCancel.headless.cpp
    ${STENCIL_PAIR_SOURCES} ${STENCIL_SERVERCLIENT_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Core Qt6::Network)

# Host ↔ guest end to end: the guest joins with the secret, edits cross both ways by the event feed,
# a concurrent edit merges through a 409, a wrong secret is refused, the shared chat and its pictures,
# and leaving deletes everything.
stencil_headless_test(stencil_pairsession_headless
  SOURCES tests/net/pair/pairSession.headless.cpp tests/net/pair/pairSessionEditor.headless.cpp
    tests/net/pair/pairSessionSync.headless.cpp tests/net/pair/pairSessionAccess.headless.cpp
    tests/net/pair/pairSessionChat.headless.cpp tests/net/pair/pairSessionChatImages.headless.cpp
  LIBS stencil_gui_objs)

# Following the host's editor between real controllers over loopback links: the focus on each welcome
# and move, a guest asking once and clearing only a host project, an unshare, and the setting off.
stencil_headless_test(stencil_pairfollow_headless
  SOURCES tests/app/pair/pairFollow.headless.cpp
  LIBS stencil_gui_objs)

# A guest's links (contracts/pair §7): an own project sticky, the stand-ins a pairing's end deletes,
# what the editor does then, and the controller handing them over on a guest's end only.
stencil_headless_test(stencil_pairlinks_headless
  SOURCES tests/app/pair/pairLinks.headless.cpp
  LIBS stencil_gui_objs)

# The pairing's toasts between real controllers: a guest's join and access, the host's change both sides,
# a removal, a guest leaving, the host leaving, and this side's own Disconnect quiet.
stencil_headless_test(stencil_pairnotices_headless
  SOURCES tests/app/pair/pairNotices.headless.cpp
  LIBS stencil_gui_objs)

# The TURN relay's session login: pair.json's TTL on a fake clock, all three parts or none, forget,
# the expiry timer, the quit wipe, and nothing in QSettings.
stencil_headless_test(stencil_turnlogin_headless
  SOURCES tests/app/pair/turnLogin.headless.cpp src/app/pair/TurnLogin.cpp src/support/session/SessionLease.cpp
    src/net/pair/PairConfig.cpp
    resources/app.qrc
  LIBS Qt6::Core)

# The Pairing window over three controllers whose codes ride a loopback signaling seam: host, invites,
# joins, answers, let in, each guest's own code on both sides, the cap, and Disconnect.
stencil_headless_test(stencil_pairdialog_headless
  SOURCES tests/dialogs/pair/PairDialog.headless.cpp
  LIBS stencil_gui_objs
  ENV STENCIL_NO_ANIM=1)

# An invite's life on its card: a bad paste keeps it, a failed connection spends it, the TTL expires
# it, and each withdrawn card renews in place for the same guest.
stencil_headless_test(stencil_pairinvites_headless
  SOURCES tests/dialogs/pair/PairInvites.headless.cpp
  LIBS stencil_gui_objs
  ENV STENCIL_NO_ANIM=1)

# The window relay over real local sockets: its roll call, invites, declines, withdrawals, caps and close.
stencil_headless_test(stencil_pairwindowrelay_headless
  SOURCES tests/net/pair/pairWindowRelay.headless.cpp ${STENCIL_PAIR_SOURCES} ${STENCIL_SERVERCLIENT_SOURCES} resources/app.qrc
  LIBS stencil_core Qt6::Core Qt6::Network)

# Pairing with this machine's other windows: two controllers paired through PairWindows and the Host page's section.
stencil_headless_test(stencil_pairwindows_headless
  SOURCES tests/dialogs/pair/PairWindows.headless.cpp
  LIBS stencil_gui_objs
  ENV STENCIL_NO_ANIM=1)

# The Join page once its join ends: a refused join says why in words and folds its spent answer, and
# Disconnect while the hello waits cancels the waiting join with no failure line.
stencil_headless_test(stencil_pairjoin_headless
  SOURCES tests/dialogs/pair/PairJoin.headless.cpp
  LIBS stencil_gui_objs
  ENV STENCIL_NO_ANIM=1)

# The Pairing window with motion on: a section on a hidden page slides no window, and a popover's
# Disconnect forms inside its own window.
stencil_headless_test(stencil_pairmotion_headless
  SOURCES tests/dialogs/pair/PairMotion.headless.cpp
  LIBS stencil_gui_objs)

# The Host page under the app stylesheet, motion on: a hairline over each section, plain checks under
# focus, no window moved by the roll call's answer, and a fold moving nothing above it.
stencil_headless_test(stencil_pairlayout_headless
  SOURCES tests/dialogs/pair/PairLayout.headless.cpp
  LIBS stencil_gui_objs)

# Projects to share over a real controller: a tick before hosting is a pick; while hosting it shares or
# takes back that project at once, as Select all / Clear all do for every row.
stencil_headless_test(stencil_pairshares_headless
  SOURCES tests/dialogs/pair/PairShares.headless.cpp
  LIBS stencil_gui_objs)

# Real WebRTC between two peers in this process on 127.0.0.1: the codes, both verification codes,
# a pairing over the data channel, and every RtcLink gone after leaving; a .local candidate resolves.
if(STENCIL_PAIR_WEBRTC)
  stencil_headless_test(stencil_pairrtc_headless
    SOURCES tests/net/pair/pairRtc.headless.cpp ${STENCIL_PAIR_SOURCES} ${STENCIL_PAIR_RTC_SOURCES}
      ${STENCIL_SERVERCLIENT_SOURCES} resources/app.qrc
    LIBS stencil_core Qt6::Core Qt6::Network ${STENCIL_PAIR_RTC_LIBS})

  # The one channel a link is: any other a bare WebRTC peer opens is closed by this end, offering or answering.
  stencil_headless_test(stencil_pairrtcchannels_headless
    SOURCES tests/net/pair/pairRtcChannels.headless.cpp ${STENCIL_PAIR_SOURCES} ${STENCIL_PAIR_RTC_SOURCES}
      ${STENCIL_SERVERCLIENT_SOURCES} resources/app.qrc
    LIBS stencil_core Qt6::Core Qt6::Network ${STENCIL_PAIR_RTC_LIBS})

  # WebRTC going wrong: an answer reaching nothing gives up, the channel closing mid-request ends the guest,
  # and a second answer to a spent invite leaves the first guest paired.
  stencil_headless_test(stencil_pairrtcfail_headless
    SOURCES tests/net/pair/pairRtcFailures.headless.cpp ${STENCIL_PAIR_SOURCES} ${STENCIL_PAIR_RTC_SOURCES}
      ${STENCIL_SERVERCLIENT_SOURCES} resources/app.qrc
    LIBS stencil_core Qt6::Core Qt6::Network ${STENCIL_PAIR_RTC_LIBS})

  # A TURN relay: libjuice's own server in this process (juice.h, built without NO_SERVER) with one
  # login; the relay's candidate in both codes, never the login, and a wrong login falls back direct.
  stencil_headless_test(stencil_pairturn_headless
    SOURCES tests/net/pair/pairTurn.headless.cpp ${STENCIL_PAIR_SOURCES} ${STENCIL_PAIR_RTC_SOURCES}
      ${STENCIL_SERVERCLIENT_SOURCES} resources/app.qrc
    LIBS stencil_core Qt6::Core Qt6::Network ${STENCIL_PAIR_RTC_LIBS} juice-static)

  # The desktop side of the cross-app pairing e2e (e2e/tests/pairing/): a window driven over stdin.
  # Built beside the suites, never registered as one, never shipped.
  add_executable(stencil_pair_driver tests/driver/pairDriver.cpp ${STENCIL_PAIR_RTC_SOURCES})
  target_include_directories(stencil_pair_driver PRIVATE ${STENCIL_GUI_DIRS})
  target_link_libraries(stencil_pair_driver PRIVATE stencil_gui_objs ${STENCIL_PAIR_RTC_LIBS})
endif()
