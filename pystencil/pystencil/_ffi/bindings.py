"""ctypes .argtypes/.restype declarations for every stencil_cli_* entry point: the whole ABI
signature table and nothing else. Every bound function needs its types set once, before first
use — a double* parameter without argtypes corrupts memory silently on 64-bit.
"""

from __future__ import annotations

import ctypes


# Shorthands for the ctypes pointer types used across the ABI.
_u8p = ctypes.POINTER(ctypes.c_uint8)
# A read-only pixel source: ctypes hands bytes and a from_buffer array over without a copy.
_src = ctypes.c_void_p
_intp = ctypes.POINTER(ctypes.c_int)
_dblp = ctypes.POINTER(ctypes.c_double)
_cstr = ctypes.c_char_p


def bind(lib: ctypes.CDLL) -> None:
  """Set .argtypes/.restype on every ABI function exactly once (required for safety)."""
  lib.stencil_cli_parseColor.restype = ctypes.c_int
  lib.stencil_cli_parseColor.argtypes = [_cstr, _intp, _intp, _intp, _intp]

  lib.stencil_cli_namedPageSize.restype = ctypes.c_int
  lib.stencil_cli_namedPageSize.argtypes = [_cstr, _dblp, _dblp]

  lib.stencil_cli_pageFormats.restype = _cstr
  lib.stencil_cli_pageFormats.argtypes = list()

  lib.stencil_cli_defaultBlankSizePx.restype = None
  lib.stencil_cli_defaultBlankSizePx.argtypes = [ctypes.c_double] * 3 + [_intp, _intp]
  _d2 = [ctypes.c_double] * 2
  lib.stencil_cli_pageFitDimensions.restype = lib.stencil_cli_pageMapping.restype = None
  lib.stencil_cli_pageFitDimensions.argtypes = [_cstr, ctypes.c_int, ctypes.c_int] + _d2 + [_cstr, _dblp, _dblp]
  lib.stencil_cli_pageMapping.argtypes = _d2 + [ctypes.c_int, ctypes.c_int, _cstr, _cstr, _dblp]

  lib.stencil_cli_resolveCrop.restype = ctypes.c_int
  lib.stencil_cli_resolveCrop.argtypes = [_cstr] + [ctypes.c_double] * 6 + [ctypes.c_int] + [_intp] * 4

  _d = ctypes.c_double
  lib.stencil_cli_validateFormula.restype = ctypes.c_int
  lib.stencil_cli_validateFormula.argtypes = [_cstr, ctypes.c_int]

  lib.stencil_cli_applyFormula.restype = ctypes.c_double
  lib.stencil_cli_applyFormula.argtypes = [_cstr, ctypes.c_int, ctypes.c_double, ctypes.c_int]

  lib.stencil_cli_validateFormulaCtx.restype = ctypes.c_int
  lib.stencil_cli_validateFormulaCtx.argtypes = [_cstr, _d, _d, _d, _d, _d, _d, _cstr]

  lib.stencil_cli_applyFormulaCtx.restype = ctypes.c_double
  lib.stencil_cli_applyFormulaCtx.argtypes = [
    _cstr,
    ctypes.c_int,
    _d,
    ctypes.c_int,
    _d, _d, _d, _d, _d, _d,   # x, y, pageWcm, pageHcm, imageW, imageH
    _cstr,
  ]

  lib.stencil_cli_layoutCaps.restype = None
  lib.stencil_cli_layoutCaps.argtypes = [_intp, _intp, _intp, _intp]

  lib.stencil_cli_historyCaps.restype = None
  lib.stencil_cli_historyCaps.argtypes = [_intp, _intp]

  lib.stencil_cli_parseDuration.restype = ctypes.c_int
  lib.stencil_cli_parseDuration.argtypes = [_cstr, ctypes.POINTER(ctypes.c_longlong)]

  _bind_raster(lib)
  _bind_turn(lib)
  _bind_script(lib)
  _bind_opplan(lib)


def _bind_raster(lib: ctypes.CDLL) -> None:
  """The pixel kernels and the edit geometry beside them."""
  _d = ctypes.c_double
  lib.stencil_cli_cropImageRGBA.restype = None
  lib.stencil_cli_cropImageRGBA.argtypes = [_src] + [ctypes.c_int] * 6 + [_u8p]

  lib.stencil_cli_normalizeQuarters.restype = ctypes.c_int
  lib.stencil_cli_normalizeQuarters.argtypes = [ctypes.c_int]

  lib.stencil_cli_rotatedDims.restype = None
  lib.stencil_cli_rotatedDims.argtypes = [ctypes.c_int, ctypes.c_int, ctypes.c_int, _intp, _intp]

  lib.stencil_cli_snapCropRect.restype = None
  lib.stencil_cli_snapCropRect.argtypes = [_d] * 6 + [_dblp]

  lib.stencil_cli_rotateEditQuarter.restype = None
  lib.stencil_cli_rotateEditQuarter.argtypes = [_d] * 4 + [ctypes.c_int, _d, _d, ctypes.c_int, _dblp]

  lib.stencil_cli_rotateImageRGBA.restype = None
  lib.stencil_cli_rotateImageRGBA.argtypes = [_src, ctypes.c_int, ctypes.c_int, ctypes.c_int, _u8p]
  lib.stencil_cli_mirrorEdit.restype = None
  lib.stencil_cli_mirrorEdit.argtypes = [_d] * 4 + [ctypes.c_int, _d, _d, _dblp]
  # Half-open [y0,y1) row slices (core/cliApi.h `*Rows`), banded by _raster/bands.py.
  lib.stencil_cli_cropImageRows.restype = None
  lib.stencil_cli_cropImageRows.argtypes = [_src] + [ctypes.c_int] * 6 + [_u8p, ctypes.c_int, ctypes.c_int]
  lib.stencil_cli_rotateImageRows.restype = None
  lib.stencil_cli_rotateImageRows.argtypes = [_src] + [ctypes.c_int] * 3 + [_u8p, ctypes.c_int, ctypes.c_int]
  lib.stencil_cli_mirrorImageRows.restype = None
  lib.stencil_cli_mirrorImageRows.argtypes = [_src, ctypes.c_int, ctypes.c_int, _u8p, ctypes.c_int, ctypes.c_int]
  lib.stencil_cli_fillRGBA.restype = None
  lib.stencil_cli_fillRGBA.argtypes = [_u8p] + [ctypes.c_int] * 5
  lib.stencil_cli_applyFilter.restype = None
  lib.stencil_cli_applyFilter.argtypes = [_cstr, _u8p] + [ctypes.c_int] * 4
  lib.stencil_cli_applyContour.restype = None
  lib.stencil_cli_applyContour.argtypes = [_u8p, ctypes.c_int, ctypes.c_int]
  # The contour's two row-banded phases (core/cliApi.h): every luma row before any sobel row.
  lib.stencil_cli_buildLumaRows.restype = None
  lib.stencil_cli_buildLumaRows.argtypes = [_src] + [ctypes.c_int] * 4 + [_u8p]
  lib.stencil_cli_sobelRows.restype = None
  lib.stencil_cli_sobelRows.argtypes = [_src, _u8p] + [ctypes.c_int] * 4

  # The double* parameter here is the one that MUST be typed or the call corrupts.
  lib.stencil_cli_rasterizeLine.restype = None
  lib.stencil_cli_rasterizeLine.argtypes = [
    _u8p, ctypes.c_int, ctypes.c_int, _dblp, ctypes.c_int, _cstr, _d, _d, _cstr, ctypes.c_int, _cstr,
    _cstr,   # pointColor — "" inherits `color` (Line::pointColor)
  ]


def _bind_turn(lib: ctypes.CDLL) -> None:
  """The image turn: a turn crosses as t[3] = {degrees, dx, dy} (core/geometry/turnGeometry.hpp)."""
  _d, _i = ctypes.c_double, ctypes.c_int
  lib.stencil_cli_turnAbout.restype = lib.stencil_cli_turnQuarter.restype = None
  lib.stencil_cli_turnAbout.argtypes = [_dblp] + [_d] * 5 + [_dblp]
  lib.stencil_cli_turnQuarter.argtypes = [_dblp, _i, _dblp]
  lib.stencil_cli_turnMirror.restype = lib.stencil_cli_turnImageRows.restype = None
  lib.stencil_cli_turnMirror.argtypes = [_dblp, _dblp]
  lib.stencil_cli_turnEdit.restype = _d
  lib.stencil_cli_turnEdit.argtypes = [_dblp, _i, _dblp] + [_d] * 5
  lib.stencil_cli_rotateLine.restype = _d
  lib.stencil_cli_rotateLine.argtypes = [_dblp, _i, _d, _dblp, _d, _d]
  lib.stencil_cli_turnImageRows.argtypes = [_src, _i, _i, _dblp, _u8p, _i, _i]


def _bind_script(lib: ctypes.CDLL) -> None:
  """The .stc script family. Every ``_cstr`` restype here points INTO the handle, so
  ctypes' own bytes copy is what keeps it valid past ``scriptDestroy``."""
  _i = ctypes.c_int
  _d = ctypes.c_double
  _cstrp = ctypes.POINTER(_cstr)

  lib.stencil_cli_scriptParse.restype = _i
  lib.stencil_cli_scriptParse.argtypes = [_cstr, _i]
  lib.stencil_cli_scriptDestroy.restype = None
  lib.stencil_cli_scriptDestroy.argtypes = [_i]
  lib.stencil_cli_scriptErrorCount.restype = _i
  lib.stencil_cli_scriptErrorCount.argtypes = [_i]
  lib.stencil_cli_scriptDiagCount.restype = _i
  lib.stencil_cli_scriptDiagCount.argtypes = [_i]
  lib.stencil_cli_scriptDiagAt.restype = _cstr
  lib.stencil_cli_scriptDiagAt.argtypes = [_i, _i, _intp, _intp, _intp, _intp, _cstrp]
  lib.stencil_cli_scriptDiagRelated.restype = _i
  lib.stencil_cli_scriptDiagRelated.argtypes = [_i, _i, _intp, _intp, _intp]
  lib.stencil_cli_scriptTokenCount.restype = _i
  lib.stencil_cli_scriptTokenCount.argtypes = [_i]
  lib.stencil_cli_scriptTokenAt.restype = _i
  lib.stencil_cli_scriptTokenAt.argtypes = [_i, _i, _intp, _intp, _intp, _intp]
  lib.stencil_cli_scriptTokens.restype = _i
  lib.stencil_cli_scriptTokens.argtypes = [_i, _intp, _i]
  lib.stencil_cli_scriptBlockCount.restype = _i
  lib.stencil_cli_scriptBlockCount.argtypes = [_i]
  lib.stencil_cli_scriptBlockAt.restype = _cstr
  lib.stencil_cli_scriptBlockAt.argtypes = [_i, _i, _intp, _intp, _intp, _intp]
  lib.stencil_cli_scriptOpCount.restype = _i
  lib.stencil_cli_scriptOpCount.argtypes = [_i]
  lib.stencil_cli_scriptOpAt.restype = _i
  lib.stencil_cli_scriptOpAt.argtypes = [
    _i, _i, _intp, _intp, _intp, _intp, _intp, _intp, _intp,
  ]
  lib.stencil_cli_scriptOpStr.restype = _cstr
  lib.stencil_cli_scriptOpStr.argtypes = [_i, _i, _i]
  lib.stencil_cli_scriptOpTokCount.restype = _i
  lib.stencil_cli_scriptOpTokCount.argtypes = [_i, _i]
  lib.stencil_cli_scriptOpTok.restype = _cstr
  lib.stencil_cli_scriptOpTok.argtypes = [_i, _i, _i]
  lib.stencil_cli_scriptOpNum.restype = _i
  lib.stencil_cli_scriptOpNum.argtypes = [_i, _i, _i, _dblp]
  lib.stencil_cli_scriptOpResolve.restype = _i
  lib.stencil_cli_scriptOpResolve.argtypes = [_i, _i, _d, _d, _d, _d, _dblp, _i]
  lib.stencil_cli_scriptDump.restype = _cstr
  lib.stencil_cli_scriptDump.argtypes = [_i]


def _bind_opplan(lib: ctypes.CDLL) -> None:
  """The op-plan family. Input text travels as pointer + length (never NUL-read); every
  ``_cstr`` restype points into its handle, copied by ctypes before the handle goes."""
  _i = ctypes.c_int

  lib.stencil_cli_opplanSchemaCreate.restype = _i
  lib.stencil_cli_opplanSchemaCreate.argtypes = [_cstr, _i, _cstr, _cstr]
  lib.stencil_cli_opplanSchemaError.restype = _cstr
  lib.stencil_cli_opplanSchemaError.argtypes = [_i]
  lib.stencil_cli_opplanSchemaEntries.restype = _cstr
  lib.stencil_cli_opplanSchemaEntries.argtypes = [_i]
  lib.stencil_cli_opplanSchemaDestroy.restype = None
  lib.stencil_cli_opplanSchemaDestroy.argtypes = [_i]
  lib.stencil_cli_opplanParse.restype = _i
  lib.stencil_cli_opplanParse.argtypes = [_i, _cstr, _i]
  lib.stencil_cli_opplanStatus.restype = _i
  lib.stencil_cli_opplanStatus.argtypes = [_i]
  lib.stencil_cli_opplanJson.restype = _cstr
  lib.stencil_cli_opplanJson.argtypes = [_i]
  lib.stencil_cli_logoBanner.restype = _i
  lib.stencil_cli_logoBanner.argtypes = [_cstr, _i, _i, ctypes.c_char_p, _i]
  lib.stencil_cli_opplanDestroy.restype = None
  lib.stencil_cli_opplanDestroy.argtypes = [_i]
