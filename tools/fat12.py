"""FAT12 writer and readback from the V8CAL archive, without the legacy emulator launcher."""

import struct
from hashlib import sha256

FILES = (
    ("SOLSTICE.COM", b"SOLSTICECOM"),
    ("MUSIC.XTG", b"MUSIC   XTG"),
    ("SHOW.DAT", b"SHOW    DAT"),
)
LIMITS = {"SOLSTICE.COM": 56, "MUSIC.XTG": 180, "SHOW.DAT": 180}
# Extended AXZ1 players identify themselves even when verifying just the
# three files extracted from a disk. Older players keep their 180 KiB limit.
SB_TRAILER = struct.Struct("<4sBH")
FROST_TRAILER = struct.Struct("<4sBI")
SB_BANK_MAX = 59118
SB_PHOTOS = 144016
SB_CLOCKS = {"Residual": 165, "Air": 206, "Duo": 165}
SIZE = 360 * 1024
SECTOR = 512
CLUSTER = 2 * SECTOR
DIRECTORY = 5 * SECTOR
DATA = 12 * SECTOR
CLUSTERS = (SIZE - DATA) // CLUSTER
# Standard 5.25-inch double-sided, double-density DOS format.
BPB = struct.Struct("<HBHBHHBHHHII")
GEOMETRY = (512, 2, 1, 2, 112, 720, 0xFD, 2, 9, 2, 0, 0)


def _clusters(size):
    return (size + CLUSTER - 1) // CLUSTER


def extended_show_size(exe, music):
    """Return the compiled exact show length for an extended AXZ1 kit."""
    if len(exe) >= FROST_TRAILER.size and music.startswith(b"AXZ1"):
        tag, tc, size = FROST_TRAILER.unpack_from(exe, len(exe) - FROST_TRAILER.size)
        if tag == b"SBF1":
            if tc != 165 or not 16 < size <= SIZE - DATA:
                raise ValueError("Invalid Frost asset size")
            return size
    if len(exe) >= SB_TRAILER.size and music.startswith(b"AXZ1"):
        tag, tc, bank = SB_TRAILER.unpack_from(exe, len(exe) - SB_TRAILER.size)
        if tag == b"SBAX":
            if tc not in SB_CLOCKS.values() or not 0 < bank <= SB_BANK_MAX:
                raise ValueError("Invalid extended kit descriptor")
            return SB_PHOTOS + bank
    return None


def _check_budget(files):
    if set(files) != set(LIMITS):
        raise ValueError("Expected only SOLSTICE.COM, MUSIC.XTG and SHOW.DAT")
    for name, kib in LIMITS.items():
        if name == "SHOW.DAT":
            limit = extended_show_size(files["SOLSTICE.COM"], files["MUSIC.XTG"])
            if limit is not None:
                if len(files[name]) != limit:
                    raise ValueError("SHOW.DAT size differs from the extended kit descriptor")
                continue
        if not 0 < len(files[name]) <= kib * 1024:
            raise ValueError(f"{name} must fit in {kib} KiB")
    count = sum(_clusters(len(data)) for data in files.values())
    if count > CLUSTERS:
        raise ValueError(
            f"The three files need {count} KiB after allocation, disk holds {CLUSTERS} KiB"
        )


def make_image(files):
    """Use contiguous, ascending chains to minimize seeks on the real floppy."""
    _check_budget(files)
    image = bytearray(SIZE)
    image[:11] = b"\xeb\x3c\x90MSDOS5.0"
    BPB.pack_into(image, 11, *GEOMETRY)
    struct.pack_into(
        "<BBBI11s8s", image, 36, 0, 0, 0x29, 0x12241996, b"NO NAME    ", b"FAT12   "
    )
    # A data disk only. Hand control back to the BIOS if booted.
    image[62:66] = b"\xcd\x18\xeb\xfe"
    image[510:512] = b"\x55\xaa"
    fat = [0xFFD, 0xFFF]
    for slot, (name, short_name) in enumerate(FILES):
        payload = files[name]
        first = len(fat)
        # DOS date 2026-12-17, midnight. Fixed for byte-identical image builds.
        struct.pack_into(
            "<11sB10xHHHI",
            image,
            DIRECTORY + 32 * slot,
            short_name,
            0x20,
            0,
            (46 << 9) + (12 << 5) + 17,
            first,
            len(payload),
        )
        start = DATA + (first - 2) * CLUSTER
        image[start : start + len(payload)] = payload
        fat.extend(range(first + 1, first + _clusters(len(payload))))
        fat.append(0xFFF)
    fat.extend([0] * (len(fat) % 2))
    table = b"".join(
        (a | (b << 12)).to_bytes(3, "little") for a, b in zip(fat[::2], fat[1::2])
    )
    for offset in (SECTOR, 3 * SECTOR):
        image[offset : offset + len(table)] = table
    return bytes(image)


def verify_image(image, files):
    """Follow the FAT from each directory entry and compare with the input."""
    _check_budget(files)
    if (
        len(image) != SIZE
        or BPB.unpack_from(image, 11) != GEOMETRY
        or image[510:512] != b"\x55\xaa"
    ):
        raise ValueError("Invalid 360 KiB geometry")
    table = image[SECTOR : 3 * SECTOR]
    if table != image[3 * SECTOR : DIRECTORY] or table[:3] != b"\xfd\xff\xff":
        raise ValueError("Damaged FAT or missing duplicate")

    def link(n):
        word = struct.unpack_from("<H", table, n * 3 // 2)[0]
        return word >> 4 if n & 1 else word & 0xFFF

    info = {}
    used = set()
    for slot, (name, short_name) in enumerate(FILES):
        off = DIRECTORY + 32 * slot
        if image[off : off + 12] != short_name + b"\x20":
            raise ValueError("Invalid DOS directory entry")
        n, size = struct.unpack_from("<HI", image, off + 26)
        if not size or size != len(files[name]):
            raise ValueError("Invalid file size")
        payload = bytearray()
        while n != 0xFFF:
            if not 2 <= n < CLUSTERS + 2 or n in used:
                raise ValueError("Bad, shared, or cyclic cluster chain")
            used.add(n)
            start = DATA + (n - 2) * CLUSTER
            payload.extend(image[start : start + CLUSTER])
            n = link(n)
        if len(payload) != CLUSTER * _clusters(size) or payload[:size] != files[name]:
            raise ValueError(f"Incorrect contents of {name}")
        info[name] = dict(
            bytes=size,
            clusters=_clusters(size),
            sha256=sha256(payload[:size]).hexdigest(),
        )
    if any(image[DIRECTORY + 32 * len(FILES) : DATA]) or any(
        link(n) for n in range(2, 2 + CLUSTERS) if n not in used
    ):
        raise ValueError("Unexpected directory entries or orphan clusters")
    return dict(
        bytes=SIZE,
        sha256=sha256(image).hexdigest(),
        files=info,
        free_bytes=(CLUSTERS - len(used)) * CLUSTER,
    )
