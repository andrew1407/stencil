#include "RtcThreading.hpp"

#if defined(_WIN32)
#include <windows.h>

#include <mbedtls/threading.h>
#include <mutex>

namespace stencil::net::pair {

  namespace {
    PSRWLOCK srw(mbedtls_threading_mutex_t* m) { return reinterpret_cast<PSRWLOCK>(&m->lock); }
    static_assert(sizeof(SRWLOCK) == sizeof(void*), "an SRWLOCK is one pointer");

    void init(mbedtls_threading_mutex_t* m) {
      if (!m) return;
      InitializeSRWLock(srw(m));
      m->valid = 1;
    }
    void release(mbedtls_threading_mutex_t* m) {
      if (m) m->valid = 0;   // an SRW lock holds no resource
    }
    int lock(mbedtls_threading_mutex_t* m) {
      if (!m || !m->valid) return MBEDTLS_ERR_THREADING_BAD_INPUT_DATA;
      AcquireSRWLockExclusive(srw(m));
      return 0;
    }
    int unlock(mbedtls_threading_mutex_t* m) {
      if (!m || !m->valid) return MBEDTLS_ERR_THREADING_BAD_INPUT_DATA;
      ReleaseSRWLockExclusive(srw(m));
      return 0;
    }
  }  // namespace

  void ensureMbedThreading() {
    static std::once_flag once;
    std::call_once(once, [] { mbedtls_threading_set_alt(init, release, lock, unlock); });
  }

}  // namespace stencil::net::pair

#else

namespace stencil::net::pair {

  void ensureMbedThreading() {}

}  // namespace stencil::net::pair

#endif
