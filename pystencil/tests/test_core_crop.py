"""The ctypes core binding's crop and quarter-turn geometry (pystencil.core.Core over
pystencil/_raster/ops.py): crop specs, crop windows and rotated dims.

These exercise the real compiled shared library, so they self-skip when no C++ compiler
is available to build it (e.g. a minimal CI image without a toolchain).
"""

from __future__ import annotations

import unittest

from pystencil.core import Core

from tests.helpers.nativecase import require_core


class CoreCropTest(unittest.TestCase):
  @classmethod
  def setUpClass(cls) -> None:
    require_core()
    cls.core = Core.load()

  def test_rotated_dims(self) -> None:
    self.assertEqual(self.core.rotated_dims(4, 2, 1), (2, 4))

  def test_snap_crop_rect_keeps_the_window_whole_inside(self) -> None:
    self.assertEqual(self.core.snap_crop_rect((95, -3, 20, 400), 100, 50), (80, 0, 20, 50))

  def test_rotate_edit_quarter_turns_the_window_and_wraps_the_count(self) -> None:
    # A 10x4 window at (1,2) of a 100x50 original, right → x = 50 − 2 − 4 in the 50x100 turn.
    self.assertEqual(self.core.rotate_edit_quarter((1, 2, 10, 4), 0, 100, 50, True), ((44, 1, 4, 10), 1))
    self.assertEqual(self.core.rotate_edit_quarter((44, 1, 4, 10), 1, 100, 50, False), ((1, 2, 10, 4), 0))

  def test_crop_image_rgba(self) -> None:
    # 2x2 image, extract the top-left 1x1 -> 4 bytes.
    src = bytes(2 * 2 * 4)
    dst = self.core.crop_image_rgba(src, 2, 2, 0, 0, 1, 1)
    self.assertEqual(len(dst), 4)

  def test_crop_image_rgba_far_outside_is_transparent_never_wrapped(self) -> None:
    src = bytes([9]) * (2 * 2 * 4)
    far = 2**31 - 1
    for rx, ry in ((far, far), (0, far), (-far, -far), (2**32, 0), (0, 2**32 + 1), (-(2**32), 0), (2**70, -(2**70))):
      with self.subTest(rx=rx, ry=ry):
        self.assertEqual(self.core.crop_image_rgba(src, 2, 2, rx, ry, 2, 2), bytearray(16))
    self.assertEqual(self.core.crop_image_rgba(src, 2, 2, 1, 1, 2, 2), bytearray([9] * 4 + [0] * 12))
    for rw, rh in ((2**31, 1), (1, 2**32 + 1), (-1, 1)):
      with self.assertRaises(ValueError): self.core.crop_image_rgba(src, 2, 2, 0, 0, rw, rh)

  def test_resolve_crop(self) -> None:
    rect = self.core.resolve_crop(
      "x1=0px x2=2px y1=0px y2=2px",
      image_w=100.0,
      image_h=100.0,
      px_per_cm_x=10.0,
      px_per_cm_y=10.0,
      page_wcm=21.0,
      page_hcm=29.7,
      landscape=False,
    )
    self.assertEqual(rect, (0, 0, 2, 2))
    # A bare number is a delta from the edge's default, so x2=2 lands past the far edge: refused.
    for spec in ("x1=0 x2=2 y1=0 y2=2", "y2=-200%", "x1=50px x2=50px"):
      self.assertIsNone(self.core.resolve_crop(spec, 100.0, 100.0, 10.0, 10.0, 21.0, 29.7, False))


if __name__ == "__main__":
  unittest.main()
