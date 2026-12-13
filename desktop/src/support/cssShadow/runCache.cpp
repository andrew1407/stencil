#include "runCache.hpp"
#include "textRun.hpp"

#include "../LruCache.hpp"

#include <QHashFunctions>

namespace stencil::support::runCache {

  size_t qHash(const RunKey& k, size_t seed = 0) {
    return qHashMulti(seed, k.text, k.font, k.rgba, k.blur, k.scaleX, k.scaleY, k.eighthX, k.eighthY);
  }

  namespace {
    gui::LruCache<RunKey, BlurredRun>& runs() {
      static gui::LruCache<RunKey, BlurredRun> kept(256);
      return kept;
    }
  }  // namespace

  const BlurredRun* find(const RunKey& key) { return runs().find(key); }
  const BlurredRun& keep(const RunKey& key, const BlurredRun& run) { return runs().insert(key, run); }

}  // namespace stencil::support::runCache

namespace stencil::support {

  int textShadowCacheSize() { return runCache::runs().size(); }

}  // namespace stencil::support
