// WebAssembly ABI for the .stc script engine; the bodies are shared verbatim with the CLI
// ABI through abi/scriptShared.inc, plus the wasm-only op pack scriptHandles.js reads.
// Driven by browser/tests/wasm/wasm-parity-script.test.js.

#include "HandleTable.hpp"
#include "scriptProgram.hpp"

#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstring>
#include <cstddef>
#include <mutex>
#include <utility>

extern "C" {

#define STENCIL_ABI(wasmName, cliName) stencil_##wasmName
#include "scriptShared.inc"
#undef STENCIL_ABI

/* One op in one crossing, every string with its byte length (so an embedded NUL survives):
 * 8 int32 kind, block, editIndex, line, col, strCount, tokCount, numCount; the nums as f64;
 * then per str, then per tok, an int32 length and its bytes. Returns the bytes it needs and
 * writes only when `cap` holds them (`out` 8-aligned); -1 on an unknown handle or index. */
int stencil_scriptOpPack(int h, int i, unsigned char* out, int cap) {
  std::lock_guard<std::mutex> hold(scriptLock());
  const stencil::core::script::Op* op = scriptOpAtIndex(h, i);
  if (!op) return -1;
  std::size_t need = 8 * sizeof(std::int32_t) + op->nums.size() * sizeof(double);
  for (const auto* list : {&op->strs, &op->toks})
    for (const std::string& s : *list) need += sizeof(std::int32_t) + s.size();
  if (need > static_cast<std::size_t>(INT_MAX)) return -1;
  if (!out || cap < 0 || need > static_cast<std::size_t>(cap)) return static_cast<int>(need);
  const std::int32_t head[8] = {static_cast<std::int32_t>(op->kind), op->block, op->editIndex,
                                op->line, op->col, static_cast<std::int32_t>(op->strs.size()),
                                static_cast<std::int32_t>(op->toks.size()),
                                static_cast<std::int32_t>(op->nums.size())};
  unsigned char* at = out;
  const auto put = [&at](const void* src, std::size_t n) {
    if (n) std::memcpy(at, src, n);
    at += n;
  };
  put(head, sizeof head);
  put(op->nums.data(), op->nums.size() * sizeof(double));
  for (const auto* list : {&op->strs, &op->toks})
    for (const std::string& s : *list) {
      const auto n = static_cast<std::int32_t>(s.size());
      put(&n, sizeof n);
      put(s.data(), s.size());
    }
  return static_cast<int>(need);
}

}  // extern "C"
