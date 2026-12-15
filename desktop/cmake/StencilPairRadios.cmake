# The pairing's radio body (net/pair/rtc/), compiled into the app alone and the
# suites that open them: every other target reaches a radio only through net/pair/PairSignaling.hpp,
# which main.cpp fills. Included from CMakeLists.txt after the stencil target exists.

# WebRTC: libdatachannel, pinned by commit and hash (v0.24.8, libjuice v1.7.5), static, data channels only (no
# media, no WebSocket), over mbedTLS 3.6 LTS built from its pinned release, as the CLI's is
# (cli/build/pair.zig): no system library, the same DTLS everywhere.
option(STENCIL_PAIR_WEBRTC "Pair over WebRTC (libdatachannel)" ON)
set(STENCIL_PAIR_RTC_SOURCES
  src/net/pair/rtc/RtcThreading.cpp
  src/net/pair/rtc/RtcLink.cpp
  src/net/pair/rtc/RtcHandshake.cpp
  src/net/pair/rtc/RtcInvite.cpp)

if(STENCIL_PAIR_WEBRTC)
  # FetchContent_Declare's EXCLUDE_FROM_ALL below is CMake 3.28's (SYSTEM is 3.25's).
  if(CMAKE_VERSION VERSION_LESS 3.28)
    message(FATAL_ERROR "stencil: WebRTC pairing needs CMake 3.28 or newer (this is ${CMAKE_VERSION}); "
                        "configure with -DSTENCIL_PAIR_WEBRTC=OFF to build without it")
  endif()
  include(FetchContent)
  # The project's own libraries name their type; this keeps the dependencies' options from turning them shared,
  # and is put back once they are made (CMake 3.16 has no block()).
  set(STENCIL_HAD_SHARED_LIBS "${BUILD_SHARED_LIBS}")
  set(BUILD_SHARED_LIBS OFF)

  set(ENABLE_PROGRAMS OFF CACHE BOOL "" FORCE)
  set(ENABLE_TESTING OFF CACHE BOOL "" FORCE)
  set(GEN_FILES OFF CACHE BOOL "" FORCE)
  set(MBEDTLS_FATAL_WARNINGS OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(mbedtls
    URL https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.8/mbedtls-3.6.8.tar.bz2
    URL_HASH SHA256=bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    EXCLUDE_FROM_ALL
    SYSTEM)
  FetchContent_MakeAvailable(mbedtls)
  # Every unit that includes mbedTLS's headers shares these, so its struct layouts agree: libdatachannel's
  # DTLS names the SRTP profiles whether or not media is built (cli/build/pair.zig mbedFlags).
  # libdatachannel's DTLS threads share mbedTLS's PSA key slots and RNG, so it locks: pthreads, or on Windows an
  # SRW lock (cmake/mbedtls/threading_alt.h, installed by net/pair/rtc/RtcThreading.cpp).
  set(STENCIL_MBEDTLS_DEFS MBEDTLS_SSL_DTLS_SRTP MBEDTLS_THREADING_C)
  if(WIN32)
    list(APPEND STENCIL_MBEDTLS_DEFS MBEDTLS_THREADING_ALT)
  else()
    list(APPEND STENCIL_MBEDTLS_DEFS MBEDTLS_THREADING_PTHREAD)
  endif()
  foreach(t mbedcrypto mbedx509 mbedtls)
    target_compile_definitions(${t} PUBLIC ${STENCIL_MBEDTLS_DEFS})
    target_include_directories(${t} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/cmake/mbedtls)
    target_compile_options(${t} PRIVATE $<IF:$<BOOL:${MSVC}>,/w,-w>)
  endforeach()
  # libdatachannel takes this target instead of looking for an installed mbedTLS.
  add_library(MbedTLS::MbedTLS INTERFACE IMPORTED)
  target_link_libraries(MbedTLS::MbedTLS INTERFACE mbedtls mbedx509 mbedcrypto)

  set(USE_MBEDTLS ON CACHE BOOL "" FORCE)
  set(NO_MEDIA ON CACHE BOOL "" FORCE)
  set(NO_WEBSOCKET ON CACHE BOOL "" FORCE)
  set(NO_EXAMPLES ON CACHE BOOL "" FORCE)
  set(NO_TESTS ON CACHE BOOL "" FORCE)
  # Hashed tarballs at the commits cli/build.zig.zon pins: libdatachannel v0.24.8 (with libjuice
  # v1.7.5) and the three submodules it pins, laid into its deps/ before it is added. Nothing here is a clone.
  set(STENCIL_RTC_DEPS
    "libjuice|https://github.com/paullouisageneau/libjuice/archive/4fa015bb029c254443e01f1ead24360df40ceb2e.tar.gz|0178a47ffd103cc8735b8927a10af2d4ce25c2fb426b27af4bfe417b76c07485"
    "usrsctp|https://github.com/paullouisageneau/usrsctp/archive/6a768c4618ca2442cfda21064075f84ff94c1863.tar.gz|ffa7076ee8b93d10a7048af9a45be38bf45f3b05cecfa4334c087120898be1ed"
    "plog|https://github.com/SergiusTheBest/plog/archive/94899e0b926ac1b0f4750bfbd495167b4a6ae9ef.tar.gz|92a08bce559b5f28aa88d3fd9071567414b9f43a83fe2a05a6dd14f1da536072")
  set(STENCIL_RTC_LAY_DEPS)
  foreach(dep ${STENCIL_RTC_DEPS})
    string(REPLACE "|" ";" dep "${dep}")
    list(GET dep 0 name)
    list(GET dep 1 url)
    list(GET dep 2 hash)
    FetchContent_Declare(rtc_${name} URL ${url} URL_HASH SHA256=${hash} DOWNLOAD_EXTRACT_TIMESTAMP TRUE
      SOURCE_SUBDIR stencil-none)   # sources only: libdatachannel adds each from its deps/
    FetchContent_MakeAvailable(rtc_${name})
    if(STENCIL_RTC_LAY_DEPS)
      list(APPEND STENCIL_RTC_LAY_DEPS COMMAND)
    endif()
    list(APPEND STENCIL_RTC_LAY_DEPS ${CMAKE_COMMAND} -E copy_directory ${rtc_${name}_SOURCE_DIR} <SOURCE_DIR>/deps/${name})
  endforeach()
  FetchContent_Declare(libdatachannel
    URL https://github.com/paullouisageneau/libdatachannel/archive/6c50b6d88fd691957f1d7df0d80875e9cd57606b.tar.gz
    URL_HASH SHA256=1907592c2495fca01a094eb9d9361536a7b0ee79f3cf6c28c8979ceef7e44fe3
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    PATCH_COMMAND ${STENCIL_RTC_LAY_DEPS}
    EXCLUDE_FROM_ALL
    SYSTEM)
  FetchContent_MakeAvailable(libdatachannel)
  set(BUILD_SHARED_LIBS "${STENCIL_HAD_SHARED_LIBS}")
  foreach(t datachannel-static juice-static usrsctp)
    if(TARGET ${t})
      target_compile_options(${t} PRIVATE $<IF:$<BOOL:${MSVC}>,/w,-w>)
    endif()
  endforeach()
  # mbedTLS by name too: RtcThreading.cpp includes its headers, which libdatachannel does not pass on.
  set(STENCIL_PAIR_RTC_LIBS LibDataChannel::LibDataChannelStatic MbedTLS::MbedTLS)
  target_sources(stencil PRIVATE ${STENCIL_PAIR_RTC_SOURCES})
  target_link_libraries(stencil PRIVATE ${STENCIL_PAIR_RTC_LIBS})
  target_compile_definitions(stencil PRIVATE STENCIL_PAIR_WEBRTC=1)
  message(STATUS "stencil: WebRTC pairing on (libdatachannel 0.24.8, mbedTLS 3.6.8)")
endif()
