#pragma once

/* The .stc script and LLM op-plan half of the extern "C" surface in cliApi.h, which includes it:
 * handles over the parsed script and the walked plan, their strings handle-owned. */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* .stc scripts: parse once into a handle, then read diagnostics, tokens, blocks and the
 * lowered ops back out. Normative in contracts/stc/stc-contract.md; strings are handle-owned. */
int stencil_cli_scriptParse(const char* text, int len);
void stencil_cli_scriptDestroy(int h);
int stencil_cli_scriptErrorCount(int h);

int stencil_cli_scriptDiagCount(int h);
const char* stencil_cli_scriptDiagAt(int h, int i, int* sev, int* line, int* col, int* len,
                                     const char** code);
// The calling `@use stencil` of a template-body diagnostic: 1 written, 0 none, -1 unknown.
int stencil_cli_scriptDiagRelated(int h, int i, int* line, int* col, int* len);

int stencil_cli_scriptTokenCount(int h);
int stencil_cli_scriptTokenAt(int h, int i, int* kind, int* line, int* col, int* len);
// The first `cap` tokens as (kind, line, col, len) quadruples: the count written, -1 unknown.
int stencil_cli_scriptTokens(int h, int* out, int cap);

int stencil_cli_scriptBlockCount(int h);
const char* stencil_cli_scriptBlockAt(int h, int i, int* kind, int* frame, int* opStart,
                                      int* opCount);

int stencil_cli_scriptOpCount(int h);
int stencil_cli_scriptOpAt(int h, int i, int* kind, int* block, int* editIndex, int* line,
                           int* col, int* strCount, int* numCount);
const char* stencil_cli_scriptOpStr(int h, int i, int k);
int stencil_cli_scriptOpTokCount(int h, int i);
const char* stencil_cli_scriptOpTok(int h, int i, int k);
int stencil_cli_scriptOpNum(int h, int i, int k, double* out);

/* Length tokens -> pixels against the CURRENT image size; see abi/scriptShared.inc for the
 * per-kind layout. Returns the count written, -1 unknown handle/index, -2 when cap is small. */
int stencil_cli_scriptOpResolve(int h, int i, double imageW, double imageH, double pxPerCmX,
                                double pxPerCmY, double* out, int cap);

const char* stencil_cli_scriptDump(int h);

/* LLM op plans (llm-contract.md §1): opRegistry.json resolved for a surface into a schema handle,
 * then a model reply walked into one result JSON; abi/opplanShared.inc states each call. The
 * strings are handle-owned, and both tables are mutex-guarded. */
int stencil_cli_opplanSchemaCreate(const char* registryJson, int len, const char* surface,
                                   const char* capabilities);
const char* stencil_cli_opplanSchemaError(int s);
const char* stencil_cli_opplanSchemaEntries(int s);
void stencil_cli_opplanSchemaDestroy(int s);
int stencil_cli_opplanParse(int s, const char* text, int len);
int stencil_cli_opplanStatus(int p);
const char* stencil_cli_opplanJson(int p);
void stencil_cli_opplanDestroy(int p);

#ifdef __cplusplus
}  /* extern "C" */
#endif
