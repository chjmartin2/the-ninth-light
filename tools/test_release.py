"""Run from the repository root with python -B -m unittest tools.test_release."""
from pathlib import Path
import re
import struct
import unittest
import zlib

import build
from tools import fat12


ROOT = Path(__file__).resolve().parents[1]


class ReleaseTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.disks = {key: build.load_release(key) for key in build.EDITIONS}

    def test_repack(self):
        for edition, (image, files) in self.disks.items():
            with self.subTest(edition=edition):
                self.assertEqual(fat12.make_image(files), image)
                info = build.verify(image, files, edition)
                self.assertEqual(info["bytes"], 368640)
                if edition == "new":
                    self.assertEqual(info["free_bytes"], 8192)
                    self.assertEqual(image, (ROOT / "release/V8NEW.IMG").read_bytes())

    def test_same_performance_different_visuals(self):
        _, new = self.disks["new"]
        _, old = self.disks["old"]
        self.assertEqual(new["MUSIC.XTG"], old["MUSIC.XTG"])
        self.assertEqual(new["SHOW.DAT"][-79573:], old["SHOW.DAT"][-79573:])
        self.assertTrue(new["SHOW.DAT"][16:-79573] != old["SHOW.DAT"][16:-79573])
        self.assertEqual(len(new["SOLSTICE.COM"]), len(old["SOLSTICE.COM"]))
        self.assertIn(b"New CGA", new["SOLSTICE.COM"])
        self.assertIn(b"Old CGA", old["SOLSTICE.COM"])

    def test_shared_cues(self):
        # Check all musical boundaries in both programs at the same offset.
        starts = struct.pack("<20H", 0, 175, 379, 566, 769, 943, 1117, 1271,
                             1426, 1574, 1729, 1883, 2198, 2526, 2855, 3184,
                             3512, 3667, 3821, 4108)
        offset = self.disks["new"][1]["SOLSTICE.COM"].index(starts)
        for edition, (_, files) in self.disks.items():
            with self.subTest(edition=edition):
                self.assertEqual(files["SOLSTICE.COM"].index(starts), offset)

    def test_same_prefetch_schedule_and_pipes(self):
        def schedule(source):
            text = (source / "assets.inc").read_text("ascii")
            entries = text.split("load_list:\n", 1)[1].split("polar equ", 1)[0]
            return re.findall(r"^\s*dw (\d+,\d+,\d+),", entries, re.M)

        new, old = ROOT / "Player", ROOT / "Old/Player"
        self.assertEqual(len(schedule(new)), 9)
        self.assertEqual(schedule(new), schedule(old))
        # Same bell mask and motion, followed by the card-specific metal colors.
        a, b = (path.joinpath("pipes.bin").read_bytes() for path in (new, old))
        self.assertEqual((len(a), len(b)), (1848, 1848))
        self.assertEqual(a[:1496], b[:1496])
        self.assertNotEqual(a[1496:], b[1496:])

    def test_pianist_moves_the_same_cells(self):
        def motion(edition):
            source = (ROOT / "Old" if edition == "old" else ROOT) / "Player"
            code = (source / "electric.asm").read_text("ascii")
            assets = (source / "assets.inc").read_text("ascii")
            show = self.disks[edition][1]["SHOW.DAT"]
            lengths = re.search(r"(?m)^%define FROST_SIZES ([0-9,]+)$", code)[1]
            banks, cursor = [], build.FROST.size
            for n in map(int, lengths.split(",")):
                banks.append(show[cursor:cursor + n])
                cursor += n
            self.assertEqual(len(banks), 9)
            self.assertEqual(cursor, len(show) - build.PCM_BYTES)

            def row(name):
                line = assets.split(name + ":\n dw ", 1)[1].splitlines()[0]
                numbers = list(map(int, line.split(",")))
                self.assertEqual(len(numbers), 12)
                return numbers

            frames = []
            for slot, start, count in zip(row("delta_slot"), row("delta_start"), row("delta_length")):
                self.assertIn(slot, (6, 8, 10, 16))
                data = banks[slot // 2][start:start + 4 * count]
                self.assertEqual(len(data), count * 4)
                cells = [offset for offset, _ in struct.iter_unpack("<HH", data)]
                self.assertGreater(len(cells), 0)
                self.assertEqual(len(set(cells)), count)
                self.assertTrue(all(x < 16000 and x % 2 == 0 for x in cells))
                frames.append(cells)
            return frames

        # The background colors differ. A hand or arm must still move at the
        # same addresses on all twelve transitions, including the loop boundary.
        self.assertEqual(motion("old"), motion("new"))

    def test_reject_changed_audio(self):
        for edition, (_, files) in self.disks.items():
            with self.subTest(edition=edition):
                damaged = dict(files)
                damaged["MUSIC.XTG"] = damaged["MUSIC.XTG"][:-1]
                with self.assertRaisesRegex(ValueError, "FM score"):
                    build.check_show(damaged)
                damaged = dict(files)
                buf = bytearray(files["SHOW.DAT"])
                buf[-1] ^= 1
                damaged["SHOW.DAT"] = buf
                with self.assertRaisesRegex(ValueError, "CRC"):
                    build.check_show(damaged)
                # Recomputing the envelope checksum cannot conceal changed PCM.
                struct.pack_into("<I", buf, 12, zlib.crc32(buf[16:]))
                with self.assertRaisesRegex(ValueError, "PCM"):
                    build.check_show(damaged)

    def test_reject_corruption(self):
        for edition, (image, files) in self.disks.items():
            # Geometry, FAT mirror, directory, payload, then unused space.
            for offset in [11, 3 * 512, 5 * 512, 12 * 512, -1]:
                with self.subTest(edition=edition, offset=offset):
                    damaged = bytearray(image)
                    damaged[offset] ^= 1
                    with self.assertRaises(ValueError):
                        build.verify(damaged, files, edition)

    def test_reject_shared_loop(self):
        for edition, (image, files) in self.disks.items():
            with self.subTest(edition=edition):
                damaged = bytearray(image)
                for start in (512, 3 * 512):
                    damaged[start + 3] = 2  # Cluster 2 points to itself in both FATs.
                with self.assertRaisesRegex(ValueError, "cyclic"):
                    build.verify(damaged, files, edition)
