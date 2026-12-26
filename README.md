# The Ninth Light

**A Christmas demo for the Vendex Headstart Turbo-888-XT, on one 360K floppy.**

The windows of a snowy village light up, eleven scopes trace the music, and fireworks reflect in a river. The last spiral becomes a Christmas tree. The show runs for about 3 minutes 25 seconds after loading.

[Disk image](release/V8CAL.IMG) · [DOS files](DOS/) · [Player source](Player/electric.asm) · [Hardware notes](docs/HARDWARE.md)

[![Christmas in 360K, a Christmas tree on the Vendex CRT beside the floppy](media/thumbnail/Christmas-in-360K.jpg)](media/README.md)

[Film and edit notes](media/README.md) · [Gallery](media/stills/) · [Incoming CRT photographs](media/incoming/)

## Play it

1. Boot DOS separately. `V8CAL.IMG` is a 360 KiB FAT12 **data disk**. Write the image with a disk imaging tool, use a floppy emulator, or copy all three files in `DOS/` to one DOS directory.
2. Select the CPU speed before launch. The primary target is 8 MHz. A 4.77 MHz run also completed with slower animation.
3. Use New CGA with NTSC composite output and a composite display. Allow 540 KiB of free conventional memory in one block.
4. Match `BLASTER` to the card. The example below matches the recorded Vendex setup with the demo disk in drive A. If you copied the files to a hard disk, run `SOLSTICE` from that directory instead.

```dos
SET BLASTER=A220 I7 D1
A:
SOLSTICE
```

**Known issue in V8CAL.** On some launches the village windows and other 80×100 effects stay still while the sound and other scenes continue. Press **Esc**, then try `SOLSTICE` again. One physical floppy run worked after a power cycle. There is no confirmed fix. The released image retains the original timing code.

## Picture and sound

The player switches between 80×100 and 40×100 CGA text and bitmap effects across 19 scenes. The soundtrack, **Frost**, pairs nine AdLib FM channels with two sampled parts mixed on the XT and sent to the Sound Blaster as one mono stream. All disk reads finish before playback begins.

| File | Bytes | Contents |
| --- | ---: | --- |
| `SOLSTICE.COM` | 54,288 | 8086-compatible player, effects and timing tables |
| `MUSIC.XTG` | 112,647 | Packed FM performance |
| `SHOW.DAT` | 185,310 | Pictures, animation data and sampled sounds |

The 368,640-byte disk has 8,192 bytes free after filesystem overhead and allocation.

## Verify or rebuild

Use Python 3.10 or newer. No third-party Python packages are required. Verification reads both FAT copies and follows each file’s cluster chain. It checks the extracted contents, the [disk manifest](release/Disk.json) and the image hash.

```powershell
python -B build.py --verify
```

To rebuild, install NASM 2.16.03 and run the following from the project root. If NASM is outside your PATH, supply `--nasm` followed by the executable path.

```powershell
python -B build.py
```

The command assembles `Player/electric.asm`, compares the result to the original DOS program, repacks the original data and verifies the disk byte for byte. Generated files go into `build/`. The repository contains the player and its prepared assets. The offline music and image production tools remain separate.

Run `python -B -m unittest tools.test_release` to check round-trip packing and rejection of damaged images. The tests use in-memory copies.

**V8CAL SHA-256**

```text
563bb04c41b9688b5d12d7f8148642375fab4c330ccd41eabfe635e0f62c2bf3
```

## Credits

Demo by RetroComputerist, December 2026. The soundtrack is an AdLib and PCM arrangement of “Christmas Eve / Sarajevo 12/24” by Trans-Siberian Orchestra.
