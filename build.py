"""Build and verify The Ninth Light for New CGA, Old CGA or both."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import zlib

from tools.fat12 import FILES, make_image, verify_image


ROOT = Path(__file__).resolve().parent
MASTER = ROOT / "release" / "V8CAL.IMG"
NEW_SHA256 = "563bb04c41b9688b5d12d7f8148642375fab4c330ccd41eabfe635e0f62c2bf3"
OLD_SHA256 = "70ee4ec62f29d7cda2103f475f8aeb7e4c7e01f35c05e84b66339b2b1b867ef5"
# Each edition can be checked independently against the archived performance.
FM_SHA256 = "07e32f3414164e508a5dd84375595545e72779195f51536c5832d3712f22858b"
PCM_SHA256 = "20b2ea9b9d425f545507fb77abb3f07b459b88c7fea7281dbc2a19202750235f"
PCM_BYTES = 79573
FROST = struct.Struct("<4sI4sI")
EDITIONS = {
    "new": (MASTER, "Disk.json", NEW_SHA256),
    "old": (MASTER.with_name("V8OLD.IMG"), "Old.json", OLD_SHA256),
}
OLD_OVERLAY = {
    "electric.asm", "assets.inc", "scenes.inc", "street.inc",
    "polish.inc", "overlay.inc", "pipes.bin",
}


def check_show(files):
    """Pictures vary by card. The FM score and packed sample banks stay fixed."""
    if len(files["SOLSTICE.COM"]) != 54288:
        raise ValueError("Unexpected V8CAL player size")
    if sha256(files["MUSIC.XTG"]).hexdigest() != FM_SHA256:
        raise ValueError("FM score differs from V8CAL")
    show = files["SHOW.DAT"]
    if len(show) <= FROST.size + PCM_BYTES:
        raise ValueError("Truncated SHOW.DAT")
    tag, size, version, crc = FROST.unpack_from(show)
    if (tag, size, version) != (b"SOLS", len(show), b"FR01"):
        raise ValueError("Invalid Frost header")
    if zlib.crc32(show[FROST.size:]) != crc:
        raise ValueError("SHOW.DAT CRC mismatch")
    if sha256(show[-PCM_BYTES:]).hexdigest() != PCM_SHA256:
        raise ValueError("PCM banks differ from V8CAL")


def verify(image, files, edition="new"):
    """Follow both FATs and compare the payload, full image and release manifest."""
    path, manifest, expected = EDITIONS[edition]
    info = verify_image(image, files)
    check_show(files)
    if info["sha256"] != expected:
        raise ValueError(f"Disk SHA-256 differs from {path.name}")
    if info != json.loads(path.with_name(manifest).read_bytes()):
        raise ValueError(f"Disk details differ from release/{manifest}")
    return info


def load_release(edition):
    path = EDITIONS[edition][0]
    image = path.read_bytes()
    if edition == "new" and path.with_name("V8NEW.IMG").read_bytes() != image:
        raise ValueError("V8NEW.IMG differs from the V8CAL.IMG master")
    dos = (ROOT / "Old" if edition == "old" else ROOT) / "DOS"
    files = {name: (dos / name).read_bytes() for name, _ in FILES}
    return image, files


def prepare_source(edition, dest):
    """Assemble in a private copy. Keep all timing and audio includes shared."""
    shutil.copytree(ROOT / "Player", dest)
    if edition == "old":
        overlay = ROOT / "Old" / "Player"
        names = {p.name for p in overlay.iterdir() if p.suffix in {".asm", ".inc", ".bin"}}
        if names != OLD_OVERLAY:
            raise ValueError(f"Unexpected Old/Player file set: {sorted(names ^ OLD_OVERLAY)}")
        for name in sorted(names):
            shutil.copyfile(overlay / name, dest / name)


def rebuild(nasm, files, master, edition="new"):
    build = ROOT / "build" / edition.title()
    build.mkdir(parents=True, exist_ok=True)
    target = EDITIONS[edition][0].name
    # Keep intermediate files isolated. Only publish a matching result.
    with tempfile.TemporaryDirectory(dir=build) as folder:
        source = Path(folder) / "Player"
        prepare_source(edition, source)
        exe = Path(folder) / "SOLSTICE.COM"
        subprocess.run(
            [nasm, "-f", "bin", "-Wall", "-w-reloc-abs-word", "-Werror",
             "-DHOLLY=1", "-DSTAR_VOICE=8", "-DELECTRIC_FULL=1",
             "-o", str(exe), "electric.asm"],
            cwd=source, check=True,
        )
        binary = exe.read_bytes()
        if binary != files["SOLSTICE.COM"]:
            raise ValueError(f"Rebuilt {edition.title()} player differs from its DOS copy")
        payload = dict(files)
        payload["SOLSTICE.COM"] = binary
        image = make_image(payload)
        if image != master:
            raise ValueError(f"Rebuilt disk differs from {target}")
        verify(image, payload, edition)
        outputs = {exe.name: binary, target: image}
        if edition == "new":
            outputs["V8NEW.IMG"] = image
        for name, data in outputs.items():
            output = Path(folder) / name
            if output != exe:
                output.write_bytes(data)
            output.replace(build / name)
            if (build / name).read_bytes() != data:
                raise ValueError(f"Readback failed for {name}")
    print(f"Identical player and disk in build/{build.name}/")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--edition", choices=(*EDITIONS, "both"), default="both",
                        help="CGA revision to check or assemble (default: both)")
    parser.add_argument("--nasm", default="nasm", help="NASM executable name or path")
    parser.add_argument("--verify", action="store_true",
                        help="Check the release images and DOS files without assembling")
    args = parser.parse_args()
    editions = EDITIONS if args.edition == "both" else (args.edition,)
    try:
        for edition in editions:
            master, files = load_release(edition)
            info = verify(master, files, edition)
            print(f"{edition.title()} CGA verified FAT12, {info['bytes']:,} bytes, "
                  f"{info['free_bytes']:,} bytes free")
            print("SHA-256", info["sha256"])
            if not args.verify:
                nasm = Path(args.nasm)
                command = str(nasm.resolve()) if nasm.is_file() else args.nasm
                rebuild(command, files, master, edition)
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        parser.exit(1, f"Verification or build failed. {exc}\n")


if __name__ == "__main__":
    main()
