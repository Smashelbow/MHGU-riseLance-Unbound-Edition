"""Pre-rotate the imported M_RUN_TURN clip so HEADING can flip on frame 1.

M_RUN_TURN (slot 192, Rise MOT119) carries its visual 180-degree turn in the
pelvis.  The game will now set the actor heading to the turned direction on the
first frame of the turn, so the clip is compensated by -180 degrees:

  * pelvis local rotation: left-multiply by a -180-degree yaw;
  * pelvis local translation: rotate by -180 degrees in the root frame;
  * root translation: rotate by -180 degrees in the actor frame.

With actor heading = old + 180, the displayed pose and world-space root path
are identical to the original clip played with the old heading.

Usage:
    python patch_run_turn.py <input.arc> <output.arc>
"""
from __future__ import annotations

import math
import struct
import sys
from pathlib import Path

# Import the ARC reader/writer used to build the preview bank.
sys.path.insert(0, str(Path(__file__).resolve().parent))
from port_swap_motions import arc_entries, pack_arc

ENTRY_NAME = rb"player\mot\w03\w03_rise_preview"
SLOT = 192
TRACK_SIZE = 0x24


def qmul(a, b):
    x, y, z, w = a
    X, Y, Z, W = b
    return (
        w * X + x * W + y * Z - z * Y,
        w * Y - x * Z + y * W + z * X,
        w * Z + x * Y - y * X + z * W,
        w * W - x * X - y * Y - z * Z,
    )


def qnorm(q):
    length = math.sqrt(sum(v * v for v in q))
    if not 0.9 < length < 1.1:
        raise ValueError(("invalid quaternion", q, length))
    return tuple(v / length for v in q)


def unpack_quat(packed: int):
    mask = 16383
    vals = []
    for shift in (42, 28, 14, 0):
        v = (packed >> shift) & mask
        if v >= mask // 2 + 1:
            v -= mask + 1
        vals.append(v / 4096.0)
    return qnorm(tuple(vals))


def pack_quat(q, tag: int) -> int:
    mask = 16383
    values = []
    for v in q:
        scaled = min(mask // 2, int(abs(v) * 4096 + 0.5))
        values.append((-scaled if v < 0 else scaled) & mask)
    return (
        ((tag & 0xFF) << 56)
        | (values[0] << 42)
        | (values[1] << 28)
        | (values[2] << 14)
        | values[3]
    )


# Left-multiplying by a 180-degree yaw rotates the body by -180 degrees in the
# parent frame.  (0, 1, 0, 0) and (0, -1, 0, 0) are the same rotation.
YAW_180 = (0.0, 1.0, 0.0, 0.0)
YAW_180_FLOATS = (0.0, -1.0, 0.0, 0.0)  # used only for the reference value


def rotate_pos(x, y, z):
    return -x, y, -z


def patch_payload(payload: bytearray) -> tuple[bytes, list[tuple[int, int]], int]:
    original = bytes(payload)
    assert payload[:4] == b"LMT\0" and struct.unpack_from("<H", payload, 4)[0] == 67
    count = struct.unpack_from("<H", payload, 6)[0]
    offsets = struct.unpack_from(f"<{count}I", payload, 8)
    start = offsets[SLOT]
    assert start
    table, track_count, frames = struct.unpack_from("<III", payload, start)
    assert track_count == 21, track_count

    protected = bytearray(original)
    changed_ranges: list[tuple[int, int]] = []
    rotation_count = 0
    position_count = 0

    def mark(a: int, size: int) -> None:
        changed_ranges.append((a, a + size))

    for i in range(track_count):
        t = table + TRACK_SIZE * i
        typ, usage, joint, bone = struct.unpack_from("<4B", payload, t)
        size, ptr = struct.unpack_from("<II", payload, t + 8)

        # Pelvis rotation: one dynamic quaternion track.
        if usage == 0 and bone == 0:
            assert typ == 6 and size % 8 == 0, (typ, size)
            reference = qnorm(struct.unpack_from("<4f", payload, t + 0x10))
            new_reference = qnorm(qmul(YAW_180, reference))
            struct.pack_into("<4f", payload, t + 0x10, *new_reference)
            mark(t + 0x10, 16)
            for k in range(size // 8):
                at = ptr + 8 * k
                packed = struct.unpack_from("<Q", payload, at)[0]
                tag = packed >> 56
                q = qnorm(qmul(YAW_180, unpack_quat(packed)))
                struct.pack_into("<Q", payload, at, pack_quat(q, tag))
                rotation_count += 1
            mark(ptr, size)
            # The reference's translated equivalent is not stored; only the
            # q_new = YAW_180 * q form is used for all keys.

        # Root translation (bone 255) and pelvis local translation (bone 0).
        elif typ == 3 and ((usage == 4 and bone == 255) or (usage == 1 and bone == 0)):
            assert size % 16 == 0, size
            ref = struct.unpack_from("<4f", payload, t + 0x10)
            rx, ry, rz, rw = ref
            nx, ny, nz = rotate_pos(rx, ry, rz)
            struct.pack_into("<4f", payload, t + 0x10, nx, ny, nz, rw)
            mark(t + 0x10, 16)
            for k in range(size // 16):
                at = ptr + 16 * k
                x, y, z, extra = struct.unpack_from("<3fI", payload, at)
                nx, ny, nz = rotate_pos(x, y, z)
                struct.pack_into("<3fI", payload, at, nx, ny, nz, extra)
                position_count += 1
            mark(ptr, size)

    # No other bytes may change.  (The three track bodies are the only edits.)
    allowed = set()
    for a, b in changed_ranges:
        allowed.update(range(a, b))
    for index, (old, new) in enumerate(zip(original, payload)):
        if old != new and index not in allowed:
            raise AssertionError(("unexpected modified byte", hex(index)))
    assert rotation_count == frames, (rotation_count, frames)
    assert position_count == 2 * frames, (position_count, frames)
    return bytes(payload), changed_ranges, frames


def main() -> int:
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    source, output = map(Path, sys.argv[1:])
    entries = arc_entries(source.read_bytes())
    matches = [e for e in entries if e["name"] == ENTRY_NAME]
    assert len(matches) == 1, [e["name"] for e in entries]
    entry = matches[0]
    payload, ranges, frames = patch_payload(bytearray(entry["payload"]))
    new_entries = [dict(entry, payload=payload)]
    if len(arc_entries(source.read_bytes())) == 1:
        result = pack_arc(new_entries)
    else:
        # The preview bank is a single-entry ARC; refuse to guess about other
        # members if the input shape ever changes.
        raise AssertionError("preview ARC must contain exactly one entry")
    output.write_bytes(result)
    print(f"PASS M_RUN_TURN slot {SLOT}: {frames} frames, "
          f"{len(ranges)} patched ranges; ARC {output.stat().st_size} bytes")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
