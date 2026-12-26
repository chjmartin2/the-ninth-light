# Vendex hardware notes

The reference machine is a Vendex Headstart Turbo-888-XT with New CGA and NTSC composite output. The disk, `V8CAL.IMG`, is identical to the tested 8 MHz candidate. The 4.77 MHz run used the same image.

## Sound card

The player uses OPL at 388h and Sound Blaster single-cycle DMA. The [DOS configuration parser](../Player/xt_sound.inc) accepts A220 or A240, I2, I3, I5 or I7, and D1. Use I2 only on a true XT. If `BLASTER` is absent the default is A220 I7 D1. The program does not probe IRQs.

| DOS command | Purpose |
| --- | --- |
| `SOLSTICE /T` | Play two test pairs, check the sample interrupts and exit. |
| `SOLSTICE /C` | Compare FM and PCM balance with test tones. Adjust sampled parts with + or −, press R to repeat, Enter to play or Esc to stop. |
| `SOLSTICE -2` | Lower the sample level 2 dB for this run. The supported range is −6 to +6 dB. |
| `SOLSTICE /K` | Leave the card mixer settings alone. |

## Physical New CGA runs

| DOS counter | 8 MHz physical floppy | 4.77 MHz |
| --- | ---: | ---: |
| Scenes | 19 | 19 |
| Effect updates | 3,758 | 3,065 |
| Piano changes | 71 | 65 |
| Sample interrupts received | 791 | 791 |
| Mix jobs completed | 395 | 395 |
| Missed mix jobs | 0 | 0 |

These figures describe individual completed runs. They do not predict how often startup succeeds.

## Old CGA checks

[V8OLD.IMG](../release/V8OLD.IMG) shares V8CAL’s 19 scenes, timing and Frost performance. The two revisions produce different colors from the same dot pattern. The Old CGA edition uses the earlier card’s 80-column artwork, six newly fitted 40-column backgrounds, updated color tables and separate metallic shading for the pipes. All 12 piano poses move the same cells in each edition.

These are simulator results for the Old CGA image. Each run animated every scene, issued 64,375 FM writes and received 791 sample interrupts. No live 80-column video memory accesses were logged during active display. Physical Old CGA output and startup reliability remain unverified.

| Simulated run | Effect updates | Piano changes | Audio mixes | Misses |
| --- | ---: | ---: | ---: | ---: |
| 8 MHz, first start | 3,762 | 71 | 395 | 0 |
| 8 MHz, alternate clock phase | 3,771 | 71 | 395 | 0 |
| 4.77 MHz | 2,982 | 59 | 395 | 0 |

For a physical check, select the correct image before copying the disk. Confirm the startup banner identifies the expected CGA revision. Watch the opening windows, the bell and pipes, the moving piano hands, the tree and the closing card. Compare the DOS report with the counters above. The update counts can vary with timing.

## Intermittent animation

The opening windows are an early check. On affected starts, they stay dark and the candle scene stays still, even though the scopes and other effects can move. The player waits for a safe interval before writing live 80-column video memory. A missed timing reference is one possible explanation.

To record evidence, press Esc after observing the issue. Keep the DOS report visible for five seconds. An intentional exit gives `EXIT=0002`. Save the entire screen, especially BOOT, REF, FIX, LP, RAW, SIGNALS, EDGE, VSYNC, PIT, SAFE and SKIPFX. A successful run may show zero VSYNC grants. Record the speed, drive and whether the run followed a reboot or a DOS relaunch.
