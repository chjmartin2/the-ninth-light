"""Run from the repository root with python -B -m unittest tools.test_release."""
import unittest
from pathlib import Path

import build
from tools import fat12


ROOT = Path(__file__).resolve().parents[1]


class ReleaseTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.files = {name: (ROOT / "DOS" / name).read_bytes() for name, _ in fat12.FILES}
        cls.image = build.MASTER.read_bytes()

    def test_repack(self):
        self.assertEqual(fat12.make_image(self.files), self.image)
        self.assertEqual(build.verify(self.image, self.files)["free_bytes"], 8192)

    def test_reject_corruption(self):
        # Geometry, FAT mirror, directory, payload, then unused space.
        for offset in [11, 3 * 512, 5 * 512, 12 * 512, -1]:
            with self.subTest(offset=offset):
                damaged = bytearray(self.image)
                damaged[offset] ^= 1
                with self.assertRaises(ValueError):
                    build.verify(damaged, self.files)

    def test_reject_shared_loop(self):
        damaged = bytearray(self.image)
        for start in (512, 3 * 512):
            damaged[start + 3] = 2  # Cluster 2 now points to itself in both FATs.
        with self.assertRaisesRegex(ValueError, "cyclic"):
            build.verify(damaged, self.files)
