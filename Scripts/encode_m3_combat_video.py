"""Encode native UE screenshots into a real-time reel and a quarter-speed review."""

import argparse
from pathlib import Path
import subprocess

import imageio_ffmpeg


def main():
    parser = argparse.ArgumentParser(__doc__)
    parser.add_argument("frames", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--checkpoint", type=Path)
    parser.add_argument("--prefix", default="combat_dual_weapon")
    parser.add_argument("--frame-seconds", type=float, default=.05)
    args = parser.parse_args()
    frames = sorted(args.frames.glob("frame_*.png"))
    if len(frames) < 30:
        raise RuntimeError(f"Insufficient Unreal frames: {len(frames)}")
    manifest = args.frames / "video.txt"
    sources = []
    if args.checkpoint:
        sources.extend((frame, .10) for frame in sorted(args.checkpoint.glob("tp_*.png")))
    sources.extend((frame, args.frame_seconds) for frame in frames)
    manifest.write_text("ffconcat version 1.0\n" + "".join(
        f"file '{frame.resolve().as_posix()}'\nduration {seconds:.8f}\n" for frame, seconds in sources
    ) + f"file '{frames[-1].resolve().as_posix()}'\n", encoding="utf-8")
    encoder = imageio_ffmpeg.get_ffmpeg_exe()
    for suffix, speed in (("real_time", 1), ("slowmo", 4)):
        destination = args.output / f"{args.prefix}_{suffix}.mp4"
        subprocess.run([
            encoder, "-hide_banner", "-loglevel", "error", "-y", "-f", "concat", "-safe", "0", "-i", str(manifest),
            "-vf", f"setpts={speed}*PTS,fps=30", "-c:v", "libx264", "-preset", "fast", "-crf", "19",
            "-pix_fmt", "yuv420p", "-movflags", "+faststart", str(destination),
        ], check=True)
        print(f"{destination.name}: {len(frames)} source frames, {destination.stat().st_size} bytes")


if __name__ == "__main__":
    main()
