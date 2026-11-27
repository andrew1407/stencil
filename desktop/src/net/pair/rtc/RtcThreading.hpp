#pragma once
// mbedTLS's locks before any WebRTC connection: libdatachannel drives DTLS from its own threads over
// mbedTLS's shared PSA key slots and RNG (contracts/pair §10). pthreads where there are any; on Windows an
// SRW lock behind MBEDTLS_THREADING_ALT (cmake/mbedtls/threading_alt.h). No browser twin.

namespace stencil::net::pair {

  // Idempotent and thread-safe; a no-op where mbedTLS locks with pthreads.
  void ensureMbedThreading();

}  // namespace stencil::net::pair
