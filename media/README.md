# Christmas in 360K

[Thumbnail](thumbnail/Christmas-in-360K.jpg) · [Thumbnail master](thumbnail/Christmas-in-360K-master.png) · [Stills](stills/)

The film opens on the thumbnail. The Vendex powers up, the 5¼-inch disk comes out of its sleeve, and the drive starts reading. As the camera moves in on the CRT, the film dissolves to the direct New CGA capture of the same title screen. The closing card fades to black before the DOS report appears.

## Master

| Picture | Sound | Running time | Size |
| --- | --- | --- | ---: |
| 1920×1080, 60000/1001 fps, H.264, Rec. 709 | AAC, 48 kHz, stereo | 4 min 9.516 s · 14,956 frames | 638,853,391 bytes |

The YouTube master has SHA-256 `a459d47282f5402069287799cf4582fd4c987673f57be7e9cdc6d89b48e27bd6`. The editing PC stores the MP4, thumbnail, chapters and captions in `media/video/YouTube/`. Git tracks the edit, selected images and thumbnail. A fresh clone requires the two original recordings to render the film.

## Sources and timing

- **Phone** · `IMG_1131.MOV`, 4K HLG. The cut keeps the power switch, floppy insertion, DOS commands and physical drive audio. It shortens the two waits for the drive.
- **Direct capture** · `Roxio-20261226-155504-852757.mp4`. This is the completed 8 MHz V8CAL run from the physical floppy after a power cycle. The edit keeps the original performance, corrects the capture to 4:3 and centers it within the widescreen frame.
- **Opening artwork** · The 1280×720 thumbnail and the opening frame use the print artwork from the physical disk. The label spans about three quarters of the jacket width, matching the [camera still](stills/label.jpg).

| Film time | Edit |
| --- | --- |
| 0:00.000 | Opening artwork, dissolving to the camera at 0:01.602 |
| 0:43.994 | Direct sound begins under the filmed CRT, starting at source frame 2871 |
| 0:46.063 | The 46-frame dissolve to the direct picture starts at source frame 2995 |
| 4:07.097 | Closing fade on the greeting. Source frame 15165 is excluded, along with all subsequent DOS output. |

The room sound fades out before the first direct note. A fixed 9 dB gain raises the level of the captured soundtrack. The music and scene timing inside the demo are unchanged.

The revised master replaces the first 240 frames through the first keyframe after the opening dissolve. The entire AAC stream and all video from 4.004 seconds onward are identical to the original film. The original artwork and edit remain available in the [V8CAL tag](https://github.com/chjmartin2/the-ninth-light/tree/v8cal/media). A complete render from the inputs below will re-encode the full timeline.

## Recreate the cut

Use Python with NumPy and FFmpeg with zscale, tonemap and H.264 encoding. The original export used FFmpeg 7.0.2 and NVENC. Different encoders and drivers may produce different file hashes. Run these commands from the project root on the editing PC. Adjust the first two paths if the originals have moved.

```powershell
$phone = "$HOME/Downloads/IMG_1131.MOV"
$capture = "../Roxio Video Captuire USB/captures/Roxio-20261226-155504-852757.mp4"
$art = "media/thumbnail/Christmas-in-360K-master.png"
python -B media/edit.py $phone $capture $art build/film --verify
python -B media/edit.py $phone $capture $art build/film
```

Use a fresh output directory for each render. Add `--cpu` to use libx264 without an NVIDIA card. The script checks all three input hashes before writing any files.

## Gallery

[The stills index](stills.json) gives the timestamp in seconds in each original recording. The three JPEGs come from the phone. The thirteen PNGs come from the Roxio signal, with the active picture corrected to 1200×900. A direct capture shows the video signal. Only the camera images show the physical display.

The [CRT contact sheet](CRT/contact-sheet.png) shows the eight selected gallery views. The [title](CRT/title/crt-title.png) uses the same inner-bezel framing. [Framing notes](CRT/framing.json) identify the sources and corners.

The [Old CGA](simulation/old-cga.png) and [New CGA](simulation/new-cga.png) previews each show one field from every scene, in playback order. The simulator recorded the 8 MHz player’s video signal. Each preview uses the corresponding NTSC color model. The actual CRT photographs show New CGA.

Place new CRT photos in [incoming](incoming/). Files there stay local for selection. Keep the originals intact and copy only approved selections to the site gallery.
