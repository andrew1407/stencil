/* mbedTLS's mutex where it has no pthreads (MBEDTLS_THREADING_ALT, Windows): one SRW lock, held as the pointer
   an SRWLOCK is, so this header needs no <windows.h>. mbedTLS's threading.h includes it; the functions over it
   are src/net/pair/rtc/RtcThreading.cpp's, installed before the first WebRTC connection. */
#pragma once

typedef struct mbedtls_threading_mutex_t {
  void *lock;
  char valid;
} mbedtls_threading_mutex_t;
