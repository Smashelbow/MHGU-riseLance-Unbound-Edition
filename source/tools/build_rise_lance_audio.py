"""Convert selected Switch Sunbreak Lance WEMs into a private GU audio ARC.

Chain copied from the author's stage_rise_audio.py / import_rise_longsword_audio.py:
vgmstream WEM -> 16-bit PCM -> VGAudio Nintendo DSP ADPCM -> GU 0x78-byte WAV
header, then SBKR (voices) + SRQR (requests) into an ARC v17 file.

The GU format templates (wave header, SBKR voice, SRQR row) are lifted from the
already-installed private rise_lance_audio.arc so no GU romfs copy is needed.
"""

from array import array
from pathlib import Path
import struct
import subprocess
import tempfile
import wave
import zlib

WAVE_TYPE = 0x79C47B59
BANK_TYPE = 0x15D782FB
REQUEST_TYPE = 0x1BCC4966

ROOT = Path(r"C:\gu")
TEMPLATE_ARC = ROOT / "mods/riseLance/romfs/nativeNX/arc/forge/rise_lance_audio.arc"
OUTPUT = ROOT / "mods/riseLance/romfs/nativeNX/arc/forge/rise_lance_rise_audio.arc"
WEMS = ROOT / ".research/rise-audio/target_wems"
VGMSTREAM = ROOT / ".tools/rise-tools/audio-tools/vgmstream/vgmstream-cli.exe"
VGAUDIO = ROOT / ".tools/rise-tools/audio-tools/VGAudioCli.exe"
RESOURCE = r"sound\se\forge\rise_lan\snd_lan"
RESOURCE_FX = RESOURCE + "_fx"
FOLDER = RESOURCE.rsplit("\\", 1)[0]

# Switch plw_Lance_100.motlist.484 clips -> Wwise event -> oneoff_110 media
# (weapon switch branch 1356166406 = 2016381608):
#   SHIELD_BASH (155) frame 25 event 0x3d2c0cd9 -> 1058799695, 149686634
#   DASH_F (441)      frame 32 event 0xa7f10d05 -> 466771053, 412887238, 858686852
#   COUNTER (104)     frame 21 event 0x3bf5a58b -> 648537997, 482157173
#   COUNTER (104)     frame 40 / POWER_START (107) frame 20
#                     event 0x4ad282a6 -> 111364259, 694802592
#   COUNTER (104)     frame 48 / POWER_START (107) frame 18
#                     event 0x60b3ce7d -> 466771053, 412887238, 858686852
#   Rise EPV effect layer (pl_wp_lan_epv_madia.bnk, eventlist pl_wp_lan_epvsp.wel):
#   EPV 0xf073ae43 -> 395345835 (counter-guard raise shimmer)
#   EPV 0xd3d444bf -> 621739898 (shield impact crack/whoosh)
#   EPV 0x49609e56 -> 453911330 (guard-dash / shield-charge speed-up whoosh;
#                                 the earlier 0xea7fcccd -> 607411563 was a
#                                 4.98 s, nearly constant quiet wind and was
#                                 not audible as a distinct effect)
# Selection order:
#   0,1 = Rise shield impact (2 random variants, for SHIELD_SWING / TACKLE)
#   2,3,4 = Rise guard-dash step (3 random variants, for ARMOR_STEP / DASH_F)
#   5,6 = Rise counter-guard raise (2 random variants, for COUNTER)
#   7,8 = Rise guard settle / light shield hit (2 random variants,
#         for COUNTER / POWER_START)
#   9 = Rise EPV counter-guard raise effect (layered on top of selections 5/6)
#   10 = Rise EPV shield impact effect (layered on top of selections 0/1)
#   11 = Rise EPV dash / shield-charge speed-up whoosh (layered on top of
#        selections 2/3/4 and the SHIELD_RUN equipment selections)
WEM_ORDER = [1058799695, 149686634, 466771053, 412887238, 858686852,
             648537997, 482157173, 111364259, 694802592,
             395345835, 621739898, 453911330]
# Request gain in dB.  The authored guard-raise/guard-settle WEMs are much
# quieter at source than the impact/step samples (RMS about 0.008 and 0.02
# versus about 0.08).  Boost the new groups at the request row so they are
# audible in the same GU playback path; source peaks stay below 0.2, so
# +18/+10 dB keeps the peaks below 0.95.
# Selections 9/10 are quiet EPV samples (RMS about 0.039 / 0.023), so keep
# +8/+10 dB.  Selection 11 (453911330) is already strong (RMS 0.081, peak
# 0.798 in the first 0.4 s) and needs no boost; its peak stays at 0.80.
GAIN_DB = [0.0, 0.0, 0.0, 0.0, 0.0, 18.0, 18.0, 10.0, 10.0,
           8.0, 10.0, 0.0]
if len(GAIN_DB) != len(WEM_ORDER):
    raise ValueError("GAIN_DB and WEM_ORDER must have the same length")


def arc_entries(arc_bytes):
    magic, version, count, _ = struct.unpack_from("<4sHHI", arc_bytes, 0)
    if (magic, version) != (b"ARC\0", 17):
        raise ValueError("Expected ARC v17")
    entries = {}
    for i in range(count):
        rec = arc_bytes[12 + 80 * i:12 + 80 * (i + 1)]
        name = rec[:64].split(b"\0", 1)[0].decode("ascii")
        kind, stored, unpacked, offset = struct.unpack_from("<IIII", rec, 64)
        entries[name, kind] = zlib.decompress(arc_bytes[offset:offset + stored])
    return entries


def gu_templates():
    source = arc_entries(TEMPLATE_ARC.read_bytes())
    wave = next(v for (n, k), v in source.items() if k == WAVE_TYPE)
    header = wave[:0x78]
    if header[:8] != b"\x02\x00\x00\x00\x01\x00\x00\x01":
        raise ValueError("Unexpected GU wave header template")
    name = r"sound\se\forge\rise_ls\snd_rise_ls"
    bank = source[name, BANK_TYPE]
    if struct.unpack_from("<4s4I", bank) != (b"SBKR", 4, 1, 17, 1):
        raise ValueError("Unexpected SBKR template")
    end = bank.index(0, 32)
    voice = bank[end + 5:end + 81]
    if voice[71:74] != bytes([61, 61, 61]):
        raise ValueError("Unexpected SBKR voice template")
    request = source[name, REQUEST_TYPE]
    if struct.unpack_from("<4sI", request) != (b"SRQR", 5):
        raise ValueError("Unexpected SRQR template")
    row = request[52:52 + 132]
    if row[2] != 61 or row[3] != 127 or struct.unpack_from("<I", row, 84)[0] != 0:
        raise ValueError("Unexpected SRQR row template")
    return header, voice, struct.pack("<f", 1.0) + bank[-4:], row


def encode(wem_id, header, stage):
    source = WEMS / f"{wem_id}.wem"
    wem = source.read_bytes()
    if not wem.startswith(b"RIFF"):
        raise ValueError(f"Unexpected WEM wrapper for {wem_id}")
    pcm_path = stage / f"{wem_id}.wav"
    dsp_path = stage / f"{wem_id}.dsp"
    subprocess.run([str(VGMSTREAM), "-i", "-o", str(pcm_path), str(source)],
                   check=True, capture_output=True)
    with wave.open(str(pcm_path), "rb") as clip:
        channels = clip.getnchannels()
        if channels not in (1, 2) or clip.getsampwidth() != 2:
            raise ValueError(f"Expected 16-bit mono/stereo PCM for {wem_id}")
        rate, frames = clip.getframerate(), clip.getnframes()
        samples = array("h", clip.readframes(frames))
    if channels == 2:
        samples = array("h", (round((left + right) / 2)
                              for left, right in zip(samples[::2], samples[1::2])))
        with wave.open(str(pcm_path), "wb") as clip:
            clip.setparams((1, 2, rate, frames, "NONE", ""))
            clip.writeframes(samples.tobytes())
    subprocess.run([str(VGAUDIO), str(pcm_path), str(dsp_path)],
                   check=True, capture_output=True)
    raw = dsp_path.read_bytes()
    count, nibbles, dsp_rate, loop, fmt = struct.unpack_from(">3I2H", raw)
    if (count, dsp_rate, loop, fmt) != (frames, rate, 0, 0):
        raise ValueError(f"Unexpected DSP header for {wem_id}: "
                         f"{(count, dsp_rate, loop, fmt)} vs {(frames, rate, 0, 0)}")
    if struct.unpack_from(">2h", raw, 0x40) != (0, 0):
        raise ValueError(f"Expected non-looping DSP for {wem_id}")
    size = (nibbles + 1) // 2
    head = bytearray(header)
    struct.pack_into("<If", head, 8, size, count / rate)
    struct.pack_into("<16h", head, 0x18, *struct.unpack_from(">16h", raw, 0x1C))
    struct.pack_into("<6I", head, 0x60, count, rate, 0, 0, count - 1, 0)
    if len(raw[0x60:0x60 + size]) != size:
        raise ValueError(f"DSP data truncated for {wem_id}")
    print(f"  {wem_id}: {count} frames @ {rate} Hz = {count / rate:.3f}s, "
          f"DSP {size} bytes -> GU {0x78 + (size + 255) // 256 * 256} bytes")
    return bytes(head) + raw[0x60:0x60 + size] + bytes(-size % 256)


def build():
    header, voice, volume_group, row_template = gu_templates()
    resources = {}
    requests = []
    scratch_root = ROOT / ".tools/tmp"
    scratch_root.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="rise_lance_audio_", dir=scratch_root) as scratch:
        stage = Path(scratch)
        for index, wem_id in enumerate(WEM_ORDER):
            path = rf"{FOLDER}\wav\w{wem_id}"
            resources[path, WAVE_TYPE] = encode(wem_id, header, stage)
            key = 61 + index
            if key > 127:
                raise ValueError("Too many request rows")
            params = bytearray(voice)
            params[1], params[5] = 1, 127
            struct.pack_into("<3hH", params, 12, 0, 0, 0, 0)
            params[71:74] = bytes([key] * 3)
            # SBKR voice: NUL-terminated resource name + kind + 76-byte params.
            name_for_voice = path  # same folder, distinct WAV name
            # The first 32 bytes of the template name are not reused; the voice
            # references the actual WAV resource path via the following block.
            resources.setdefault(("__voice_rows__", 0), [])
            resources[("__voice_rows__", 0)].append(
                name_for_voice.encode("ascii") + b"\0" + struct.pack("<I", WAVE_TYPE) + params)
            row = bytearray(row_template)
            struct.pack_into("<HB", row, 0, index, key)
            struct.pack_into("<h", row, 14, 0x500 + index)
            struct.pack_into("<2f2i", row, 36,
                             GAIN_DB[index], GAIN_DB[index], 0, 0)
            requests.append(row)
    voices = resources.pop(("__voice_rows__", 0))
    count = len(requests)
    bank = (struct.pack("<4s4IHHII", b"SBKR", 4, 1, count, 1, 0, 0x800 + 2 * count, 0, 0)
            + b"".join(voices) + volume_group)

    def request_data(resource):
        name = resource.encode("ascii") + b"\0"
        directory = 52 + 132 * count
        end = (directory + 4 + len(name) + 15) & ~15
        request = (struct.pack("<4s7I5I", b"SRQR", 5, count, 0, 0, 0, 0, 0x0291DF77,
                               directory, end, end, end, end)
                   + b"".join(requests) + struct.pack("<I", directory + 4) + name)
        return request.ljust(end, b"\0")

    # 2.0.69: the guard / shield / dash effect layers and the equipment layer are
    # played on the same frame.  GU's PlaySoundRequest call consumes a single
    # SRQR selection per frame; calling the same request object twice made the
    # second call overwrite the first.  Give the EPV effect layer its own
    # request+bank pair so both layers can be queued in the same frame.
    resources[RESOURCE, BANK_TYPE] = bank
    resources[RESOURCE, REQUEST_TYPE] = request_data(RESOURCE)
    resources[RESOURCE_FX, BANK_TYPE] = bank
    resources[RESOURCE_FX, REQUEST_TYPE] = request_data(RESOURCE_FX)

    offset = 12 + 80 * len(resources)
    records, payload = [], []
    for (path, kind), data in resources.items():
        blob = zlib.compress(data, 9)
        records.append(struct.pack("<64s4I", path.encode("ascii"), kind, len(blob),
                                   len(data) | 0x40000000, offset))
        payload.append(blob)
        offset += len(blob)
    OUTPUT.write_bytes(struct.pack("<4sHHI", b"ARC\0", 17, len(records), 0)
                       + b"".join(records) + b"".join(payload))
    print(f"wrote {OUTPUT} ({OUTPUT.stat().st_size} bytes, {len(records)} entries)")


if __name__ == "__main__":
    build()
