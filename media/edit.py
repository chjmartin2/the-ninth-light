"""Assemble the local cut using FFmpeg. Inputs are the original phone movie, untrimmed Roxio capture and thumbnail master."""

import argparse
import hashlib
import json
import subprocess

import numpy as np
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor

SOURCE_HASHES = {
    "phone": "db8ffd7e16a8af651f6ae15223c117e3aab382ed39ca679fe5b078d3f19ae977",
    "capture": "e1a7d081cee6c2d9e389a382af1e24e9112773e3dd1cccd9204d8d34fcf83ced",
    "thumbnail": "2d68dcdfcec6502e4246c28dbf2fd001114e3ee10c26bbc7fda4f565916b7a65",
}


def verify_source(path, expected):
    hash_value = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            hash_value.update(chunk)
    if hash_value.hexdigest() != expected:
        raise ValueError(
            f"Unexpected source file {path}. The edit is timed for the original recording."
        )


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("phone", type=Path)
parser.add_argument("capture", type=Path)
parser.add_argument("thumbnail", type=Path)
parser.add_argument("output", type=Path)
parser.add_argument("--cpu", action="store_true")
parser.add_argument(
    "--verify", action="store_true", help="Check inputs only, without rendering."
)
opt = parser.parse_args()
try:
    for key, expected in SOURCE_HASHES.items():
        verify_source(getattr(opt, key), expected)
except (OSError, ValueError) as exc:
    parser.error(str(exc))
if opt.verify:
    parser.exit(0, "Video inputs verified.\n")
out = opt.output.resolve()
if out.exists() and (not out.is_dir() or any(out.iterdir())):
    parser.error("Choose a new or empty output directory.")
out.mkdir(parents=True, exist_ok=True)
rate = "60000/1001"


def sec(n):
    return int(n) * 1001 / 60000


def samples(n):
    return round(sec(n) * 48000)


cc = [
    "-color_primaries",
    "bt709",
    "-colorspace",
    "bt709",
    "-color_trc",
    "bt709",
    "-color_range",
    "tv",
]


def run(args):
    subprocess.run(
        [
            "ffmpeg",
            "-hide_banner",
            "-nostdin",
            "-loglevel",
            "error",
            "-stats_period",
            "8",
            "-n",
            *map(str, args),
        ],
        check=True,
    )


def encode(final=False):
    if opt.cpu:
        return ["-c:v", "libx264", "-preset", "fast", "-crf", 16 if final else 13]
    return [
        "-c:v",
        "h264_nvenc",
        "-preset",
        "p6" if final else "p4",
        "-tune",
        "hq",
        "-rc",
        "vbr",
        "-cq",
        16 if final else 12,
        "-b:v",
        0,
        "-maxrate",
        "36M" if final else "65M",
        "-bufsize",
        "72M" if final else "130M",
        "-spatial_aq",
        "1",
        "-aq-strength",
        "7",
        "-rc-lookahead",
        "24",
        "-bf",
        "3",
        "-profile:v",
        "high",
    ]


hdr = "zscale=w=1920:h=1080:f=lanczos:t=linear:npl=300,format=gbrpf32le,zscale=p=bt709,tonemap=tonemap=hable:desat=2.5:peak=3.33,zscale=t=bt709:m=bt709:r=tv,format=yuv444p,eq=contrast=1.045:saturation=1.14:brightness=0.006,format=yuv420p"
# Frames at 60000/1001, exact real-time source seeks.
pieces = [
    ("machine", 0.0, 1878),
    ("command", 36.02, 147),
    ("drive", 48.46, 392),
    ("monitor", 66.8, 313),
]


def make_clip(spec):
    name, at, count = spec
    f = out / (name + ".mp4")
    vf = "fps=" + rate + "," + hdr
    if name == "command":
        vf += ",crop=1584:892:150:166,scale=1920:1080:flags=lanczos"
    if name == "monitor":
        # Use a gentle push into the real CRT before dissolving to the matching NTSC title.
        e = "clip((on-128)/157,0,1)"
        z = "1+0.45*(1-cos(PI*" + e + "))/2"
        vf += f",scale=3840:2160:flags=bicubic,zoompan=z='{z}':x='(iw-iw/zoom)*0.52':y='(ih-ih/zoom)*0.537':d=1:s=1920x1080:fps={rate}"
    vf += ",setsar=1,format=yuv420p"
    run(
        [
            "-threads",
            "6",
            "-ss",
            at,
            "-i",
            opt.phone,
            "-map",
            "0:v:0",
            "-vf",
            vf,
            "-frames:v",
            count,
            "-an",
            "-map_metadata",
            "-1",
            *encode(),
            *cc,
            f,
        ]
    )
    print(name, count, flush=True)


with ThreadPoolExecutor(3) as pool:
    list(pool.map(make_clip, pieces))
intro = 132
diss = 36
joining = [0, 0, 19]
take = 46
title = 2871
last = 15165
lead = 124
# Let the official sound begin on the CRT title, ahead of the picture dissolve.
# Total before the first clean title field. The last camera shot overlaps it by take frames.
roll = intro - diss + sum(n for _, _, n in pieces) - sum(joining) - take
duration = roll + last - title - lead
filters = []


def filt(x):
    filters.append(x)


def init(f):
    return f"fps={rate},settb=1/60000,setsar=1,format=yuv444p[{f}]"


filt(
    f"[0:v]scale=1920:1080:flags=lanczos:out_color_matrix=bt709:out_range=tv,trim=end_frame={intro},"
    + init("thumb")
)
for j, (name, at, n) in enumerate(pieces):
    filt(f"[{j + 1}:v]" + init(name))
# Cut away the load waits. The dramatic cabinet close-up is retained.
filt("[machine][command][drive]concat=n=3:v=1:a=0,fps=" + rate + ",settb=1/60000[pre]")
filt(
    f"[thumb][pre]xfade=transition=fade:duration={sec(diss)}:offset={sec(intro - diss)},fps={rate},settb=1/60000[first]"
)
filt(
    f"[first][monitor]xfade=transition=fade:duration={sec(joining[-1])}:offset={sec(roll + take - pieces[-1][2])},fps={rate},settb=1/60000[open]"
)
# Include the musical performance once, full height in its native 4:3 proportions.
filt(
    f"[5:v]trim=start_frame={title + lead}:end_frame={last},crop=w=604:h=400:x='if(lt(n,13881-{title + lead}),43,35)':y=42:exact=1,scale=1440:1080:flags=lanczos+accurate_rnd:in_color_matrix=bt601:out_color_matrix=bt709:in_range=tv:out_range=tv,format=yuv444p,setsar=1,pad=1920:1080:240:0:black,setpts=PTS-STARTPTS,fps={rate},settb=1/60000[show]"
)
filt(
    f"[open][show]xfade=transition=fade:duration={sec(take)}:offset={sec(roll)},format=yuv420p,fade=t=out:start_frame={duration - 120}:nb_frames=117,tpad=stop_mode=add:stop=25:color=black,setsar=1[v]"
)


# Preserve camera ambience and disk sounds until the direct audio takes over.
def sound(inp, fx):
    cmd = [
        "ffmpeg",
        "-loglevel",
        "error",
        "-i",
        str(inp),
        "-map",
        "0:a:0",
        "-af",
        fx,
        "-ar",
        "48000",
        "-ac",
        "2",
        "-f",
        "f32le",
        "-",
    ]
    return np.frombuffer(subprocess.check_output(cmd), dtype="<f4").reshape(-1, 2)


def ramp(x, fi, fo):
    x[:fi] *= np.linspace(0, 1, fi)[:, None]
    x[-fo:] *= np.linspace(1, 0, fo)[:, None]


mix = np.zeros((samples(duration + 25), 2), np.float32)
mic = sound(opt.phone, "highpass=f=58,volume=6.4dB")
cursor = intro - diss
for j, (name, at, n) in enumerate(pieces):
    if j:
        cursor -= joining[j - 1]
    if name == "monitor":
        n -= take + lead
    y = mic[
        round(at * 48000) : round(at * 48000) + samples(cursor + n) - samples(cursor)
    ].copy()
    ramp(y, [21600, 1200, 1200, samples(19)][j], [1200, 1200, samples(19), 17280][j])
    mix[samples(cursor) : samples(cursor + n)] += y
    cursor += n
assert cursor == roll - lead
direct = sound(opt.capture, "volume=9dB")[samples(title) : samples(last)].copy()
ramp(direct, 3840, samples(last) - round(249.75 * 48000))
mix[samples(cursor) : samples(cursor) + len(direct)] = direct
print("peak", abs(mix).max(), flush=True)
if abs(mix).max() >= 1:
    raise ValueError("Audio peak exceeds the encoding range.")
wave = out / "sound.f32"
mix.tofile(wave)
graph = ";\n".join(filters)
(out / "edit.ffgraph").write_text(graph)
(out / "timing.json").write_text(
    json.dumps(
        dict(
            roll=roll,
            lead=lead,
            frames=duration + 25,
            fps=rate,
            title=title,
            exclusive_end=last,
            pieces=pieces,
        ),
        indent=2,
    )
)
print("Full cut", roll, duration + 25, flush=True)
sources = ["-loop", "1", "-framerate", rate, "-i", opt.thumbnail]
for name, _, _ in pieces:
    sources += ["-i", out / (name + ".mp4")]
sources += ["-an", "-i", opt.capture]
sources += ["-f", "f32le", "-ar", "48000", "-ac", "2", "-i", wave]
run(
    [
        *sources,
        "-filter_complex_threads",
        "10",
        "-filter_complex",
        graph,
        "-map",
        "[v]",
        "-map",
        "6:a:0",
        "-map_metadata",
        "-1",
        "-map_chapters",
        "-1",
        *encode(True),
        *cc,
        "-pix_fmt",
        "yuv420p",
        "-g",
        "120",
        "-c:a",
        "aac",
        "-b:a",
        "256k",
        "-ar",
        "48000",
        "-metadata",
        "title=The Ninth Light | Christmas in 360K",
        "-metadata",
        "artist=RetroComputerist",
        "-movflags",
        "+faststart",
        "-progress",
        out / "progress.txt",
        out / "The-Ninth-Light-YouTube.mp4",
    ]
)
