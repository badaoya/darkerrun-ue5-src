"""Select and prepare the gameplay cues from local SFX005 and the decoded Troll roar."""

from pathlib import Path
import subprocess

import imageio_ffmpeg


ROOT = Path(__file__).resolve().parents[1]
STAGE = ROOT / "Saved/M4/Audio"
CUES = STAGE / "Cues"
FFMPEG = imageio_ffmpeg.get_ffmpeg_exe()


def source(archive, basename):
    out = STAGE / basename
    data = subprocess.check_output(["tar", "-xOf", str(archive), f"*/{basename}"])
    if data[:4] != b"RIFF":
        raise RuntimeError(f"No WAV found for {basename}")
    out.write_bytes(data)
    return out


def convert(name, path, filters, seconds):
    subprocess.run([
        FFMPEG, "-hide_banner", "-loglevel", "error", "-y", "-i", str(path),
        "-filter_complex", filters, "-t", str(seconds), "-ar", "48000", "-ac", "1",
        "-c:a", "pcm_s16le", str(CUES / f"{name}.wav"),
    ], check=True)


def main():
    CUES.mkdir(parents=True, exist_ok=True)
    archive, = (ROOT.parent / "SFX005").glob("*.rar")
    hammer = source(archive, "WEAPBlnt_War Hammer Hit_JSE_MW.wav")
    metal = source(archive, "WEAPArmr_Metal Shield Drops_JSE_MW.wav")
    wood = source(archive, "WOODFric_Wood Scrapes 01_JSE_MW.wav")
    break_sound = source(archive, "WEAPArmr_Wooden Shield Drops_JSE_MW.wav")
    air = source(archive, "SWSH_Airy Whooshes 01_JSE_MW.wav")
    start = "aformat=sample_rates=48000:channel_layouts=mono,silenceremove=start_periods=1:start_threshold=-41dB"
    convert("Forge_Hit", hammer, f"{start},highpass=f=110,volume=.78", .55)
    convert("Camp_Upgrade", metal,
            f"{start},atrim=duration=0.22,asplit=3[a][b][c];[a]asetrate=42667,aresample=48000[x];"
            "[b]adelay=185[y];[c]asetrate=57081,aresample=48000,adelay=390[z];"
            "[x][y][z]amix=inputs=3:normalize=0,alimiter=limit=.9", .72)
    convert("Reliquary_Open", wood, f"{start},highpass=f=140,volume=.80", .71)
    convert("Reliquary_Break", break_sound, f"{start},asetrate=53000,aresample=48000,volume=.82", .56)
    convert("Extraction_Success", metal,
            f"{start},highpass=f=750,atrim=duration=0.17,asplit[a][b];"
            "[a]asetrate=64000,aresample=48000[x];[b]asetrate=80000,aresample=48000,adelay=140[y];"
            "[x][y]amix=inputs=2:normalize=0", .42)
    convert("Troll_Windup", air, f"{start},asetrate=30000,aresample=48000,lowpass=f=245,volume=2", 1.05)
    convert("Troll_Impact", hammer,
            f"{start},asetrate=29000,aresample=48000,lowpass=f=520,volume=1.5,alimiter=limit=.94", .9)
    convert("Troll_Roar", STAGE / "original_roar.wav", "highpass=f=50,volume=.85", 2.0)
    print(f"Prepared {len(list(CUES.glob('*.wav')))} M4 cues")


if __name__ == "__main__":
    main()
