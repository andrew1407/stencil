#include "PairSignaling.hpp"

namespace stencil::net::pair {

  PairSignaling& signaling() {
    static PairSignaling s;
    return s;
  }

}  // namespace stencil::net::pair
