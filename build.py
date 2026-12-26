"""Build and verify The Ninth Light V8CAL from the archived player and data."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

from tools.fat12 import FILES, make_image, verify_image


ROOT = Path(__file__).resolve().parent
MASTER = ROOT / "release" / "V8CAL.IMG"
MANIFEST = MASTER.with_name("Disk.json")
SHA256 = "563bb04c41b9688b5d12d7f8148642375fab4c330ccd41eabfe635e0f62c2bf3"


def verify(image, files):
    """Validate the disk independently of assembly, including both FAT copies."""
    info = verify_image(image, files)
    if info["sha256"] != SHA256:
        raise ValueError("Disk SHA-256 differs from the released V8CAL image")
    if info != json.loads(MANIFEST.read_bytes()):
        raise ValueError("Disk details differ from release/Disk.json")
    return info


def rebuild(nasm, files, master):
    build = ROOT / "build"
    build.mkdir(exist_ok=True)
    # Keep intermediate files isolated. Only publish a matching result.
    with tempfile.TemporaryDirectory(dir=build) as folder:
        exe = Path(folder) / "SOLSTICE.COM"
        subprocess.run(
            [nasm, "-f", "bin", "-Wall", "-w-reloc-abs-word", "-Werror",
             "-DHOLLY=1", "-DSTAR_VOICE=8", "-DELECTRIC_FULL=1",
             "-o", str(exe), "electric.asm"],
            cwd=ROOT / "Player", check=True,
        )
        binary = exe.read_bytes()
        if binary != files["SOLSTICE.COM"]:
            raise ValueError("Rebuilt player differs from DOS/SOLSTICE.COM")
        payload = dict(files)
        payload["SOLSTICE.COM"] = binary
        image = make_image(payload)
        if image != master:
            raise ValueError("Rebuilt disk differs from the master")
        verify(image, payload)
        output = Path(folder) / MASTER.name
        output.write_bytes(image)
        exe.replace(build / exe.name)
        output.replace(build / output.name)
    if (build / MASTER.name).read_bytes() != master:
        raise ValueError("Rebuilt disk failed readback")
    print("Identical player and disk in build/")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--nasm", default="nasm", help="NASM executable name or path")
    parser.add_argument("--verify", action="store_true",
                        help="Verify the master and DOS files without assembling")
    args = parser.parse_args()
    try:
        master = MASTER.read_bytes()
        files = {name: (ROOT / "DOS" / name).read_bytes() for name, _ in FILES}
        info = verify(master, files)
        print(f"Verified FAT12, {info['bytes']:,} bytes, {info['free_bytes']:,} bytes free")
        print("SHA-256", hashlib.sha256(master).hexdigest())
        if not args.verify:
            nasm = Path(args.nasm)
            command = str(nasm.resolve()) if nasm.is_file() else args.nasm
            rebuild(command, files, master)
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        parser.exit(1, f"Verification or build failed. {exc}\n")


if __name__ == "__main__":
    main()
