# The Ninth Light

**A Christmas demo for the Vendex Headstart Turbo-888-XT, on one 360K floppy.**

The windows of a snowy village light up, eleven scopes trace the music, and fireworks reflect in a river. The last spiral becomes a Christmas tree. The show runs for about 3 minutes 25 seconds after loading.

[Download New CGA](https://github.com/chjmartin2/the-ninth-light/releases/download/v8cal/V8NEW.IMG) · [Download Old CGA](https://github.com/chjmartin2/the-ninth-light/releases/download/v8cal/V8OLD.IMG) · [Player source](Player/electric.asm) · [Hardware notes](docs/HARDWARE.md)

[![Christmas in 360K, a Christmas tree on the Vendex CRT beside the floppy](media/thumbnail/Christmas-in-360K.jpg)](media/README.md)

[Film and edit notes](media/README.md) · [CRT gallery](media/CRT/contact-sheet.png) · [Capture stills](media/stills/)

## Choose your CGA card

| Composite output | 360K disk | Loose DOS files | Simulated scenes |
| --- | --- | --- | --- |
| New CGA, including the filmed Vendex | [V8NEW.IMG](https://github.com/chjmartin2/the-ninth-light/releases/download/v8cal/V8NEW.IMG) | [DOS](DOS/) | [New CGA preview](media/simulation/new-cga.png) |
| Old CGA | [V8OLD.IMG](https://github.com/chjmartin2/the-ninth-light/releases/download/v8cal/V8OLD.IMG) | [Old/DOS](Old/DOS/) | [Old CGA preview](media/simulation/old-cga.png) |

The New CGA disk is a byte-for-byte copy of the [V8CAL master](release/V8CAL.IMG). The Old CGA disk uses artwork and effect colors fitted for the earlier composite output. It passed three simulated runs and still needs a test on a physical Old CGA card. Both editions play the same Frost performance with the same scene cues. Choose by CGA revision, regardless of CPU speed.

## Play it

1. Boot DOS separately. Both images are FAT12 data disks. Write one image with a disk imaging tool, use a floppy emulator, or copy all three files from the matching DOS folder into one directory. Keep each player with its own `SHOW.DAT`.
2. Select the CPU speed before launch. The primary target is 8 MHz. A 4.77 MHz run also completed with slower animation.
3. Use an NTSC composite display connected to the CGA card. Allow 540 KiB of free conventional memory in one block.
4. Match `BLASTER` to the card. The example below matches the recorded Vendex setup with the demo disk in drive A. If you copied the files to a hard disk, run `SOLSTICE` from that directory instead.

```dos
SET BLASTER=A220 I7 D1
A:
SOLSTICE
```

**Known issue in V8CAL.** Both editions share the same timing code. On some launches the village windows and other 80×100 effects stay still while the sound and other scenes continue. Press **Esc**, then try `SOLSTICE` again. One physical floppy run worked after a power cycle. There is no confirmed fix.

## Picture and sound

The player switches between 80×100 and 40×100 CGA text and bitmap effects across 19 scenes. The soundtrack, **Frost**, pairs nine AdLib FM channels with two sampled parts mixed on the XT and sent to the Sound Blaster as one mono stream. All disk reads finish before playback begins.

| File | Bytes | Contents |
| --- | ---: | --- |
| `SOLSTICE.COM` | 54,288 | 8086-compatible player, effects and timing tables |
| `MUSIC.XTG` | 112,647 | Packed FM performance |
| `SHOW.DAT` | 185,310 New / 184,806 Old | Pictures, animation data and sampled sounds |

Each 368,640-byte disk has 8,192 bytes free after filesystem overhead and allocation.

## Verify or rebuild

Use Python 3.10 or newer. No third-party Python packages are required. Verification reads both FAT copies and follows each file’s cluster chain. It checks the extracted contents, the [New](release/Disk.json) and [Old](release/Old.json) manifests, both disk hashes, the FM score and all 79,573 bytes of packed PCM.

```powershell
python -B build.py --verify
```

To rebuild, install NASM 2.16.03 and run the following from the project root. If NASM is outside your PATH, supply `--nasm` followed by the executable path.

```powershell
python -B build.py
```

The default build assembles both players and verifies both complete images byte for byte. Add `--edition old` or `--edition new` to select one. The Old CGA build starts with a copy of `Player/` and replaces seven files from [Old/Player](Old/Player/). The original New CGA inputs stay intact. Outputs go to `build/Old/` and `build/New/`. The offline music and image production tools remain separate.

Run `python -B -m unittest tools.test_release` to check round-trip packing and rejection of damaged images. The tests use in-memory copies.

**Disk SHA-256**

```text
563bb04c41b9688b5d12d7f8148642375fab4c330ccd41eabfe635e0f62c2bf3  V8NEW.IMG (V8CAL.IMG)
70ee4ec62f29d7cda2103f475f8aeb7e4c7e01f35c05e84b66339b2b1b867ef5  V8OLD.IMG
```

## Credits

Demo by RetroComputerist, December 2026. The soundtrack is an AdLib and PCM arrangement of “Christmas Eve / Sarajevo 12/24” by Trans-Siberian Orchestra.
