"""Port the Rise Long Sword Switch Skill Swap motions into the Lance bank.

The Long Sword and Lance motion lists are the same LMT v67 container. The
author's Long Sword ARC stores the nine Sunbreak swap clips in slots 83..91.
The Lance preview bank has unused low slots 24..32 (the generated but unused
MOT_* clips). We copy those nine clips into 24..32, relocate every embedded
absolute pointer, and rebuild the single-entry Forge ARC.

Usage:
    python port_swap_motions.py <riseTachi w07.arc> <lance preview.arc> <output.arc>
"""

from __future__ import annotations

import struct
import sys
import zlib
from pathlib import Path


SOURCE_SLOTS = list(range(83, 92))
TARGET_SLOTS = list(range(24, 33))
TRACK_SIZE = 0x24


def u32(data: bytes | bytearray, offset: int) -> int:
    return struct.unpack_from("<I", data, offset)[0]


def put32(data: bytearray, offset: int, value: int) -> None:
    struct.pack_into("<I", data, offset, value)


def arc_entries(raw: bytes) -> list[dict]:
    assert raw[:6] == b"ARC\0\x11\0", raw[:6]
    count = struct.unpack_from("<H", raw, 6)[0]
    result = []
    for index in range(count):
        at = 12 + 80 * index
        name = raw[at : at + 64].split(b"\0", 1)[0]
        kind, csize, flags, offset = struct.unpack_from("<4I", raw, at + 64)
        blob = raw[offset : offset + csize]
        payload = zlib.decompress(blob)
        assert (flags & 0x3FFFFFFF) == len(payload), (
            index,
            hex(flags),
            len(payload),
        )
        result.append(
            {
                "name": name,
                "kind": kind,
                "flags": flags,
                "payload": payload,
                "compressed": blob,
            }
        )
    return result


def pack_arc(entries: list[dict]) -> bytes:
    out = bytearray(struct.pack("<4sHHI", b"ARC\0", 17, len(entries), 0))
    out.extend(bytes(80 * len(entries)))
    for index, entry in enumerate(entries):
        out.extend(bytes(-len(out) % 0x100))
        offset = len(out)
        blob = zlib.compress(entry["payload"], 9)
        out.extend(blob)
        at = 12 + 80 * index
        name = entry["name"]
        assert len(name) < 64 and b"\0" not in name
        out[at : at + len(name)] = name
        flags = (entry["flags"] & 0x40000000) | len(entry["payload"])
        struct.pack_into(
            "<4I",
            out,
            at + 64,
            entry["kind"],
            len(blob),
            flags,
            offset,
        )
    return bytes(out)


def lmt_offsets(raw: bytes) -> tuple[int, list[int]]:
    assert raw[:4] == b"LMT\0"
    version, count = struct.unpack_from("<HH", raw, 4)
    assert version == 67, version
    # LMT v67 has magic + version/count, then the slot directory at +8.
    return count, list(struct.unpack_from(f"<{count}I", raw, 8))


def block_end(offsets: list[int], file_size: int, slot: int) -> int:
    start = offsets[slot]
    assert start
    return min([o for o in offsets if o > start] + [file_size])


def pointer_locations(raw: bytes, start: int, end: int) -> list[tuple[int, int, str]]:
    """Return (file offset, pointer value, role) for one embedded animation."""

    pointers: list[tuple[int, int, str]] = []

    def add(location: int, role: str, limit: int = 0) -> int:
        value = u32(raw, location)
        if not value:
            return 0
        assert start <= value < end, (hex(start), hex(end), role, hex(value))
        if limit:
            assert value + limit <= end, (role, hex(value), hex(end))
        pointers.append((location, value, role))
        return value

    tracks = add(start + 0x00, "tracks", 0)
    count = u32(raw, start + 4)
    assert tracks and start <= tracks < end
    track_bytes = count * TRACK_SIZE
    assert tracks + track_bytes <= end
    for index in range(count):
        track = tracks + index * TRACK_SIZE
        buffer_size = u32(raw, track + 8)
        add(track + 0x0C, f"track{index}.buffer", buffer_size)
        add(track + 0x20, f"track{index}.extremes", 32)

    events = add(start + 0x34, "events", 4 * 72)
    if events:
        for group in range(4):
            at = events + group * 72
            event_count = u32(raw, at + 64)
            add(at + 68, f"events.group{group}", event_count * 8)

    floats = add(start + 0x38, "floats", 4 * 12)
    if floats:
        for group in range(4):
            at = floats + group * 12
            float_count = u32(raw, at + 4)
            add(at + 8, f"floats.group{group}", float_count * 16)

    return pointers


def validate_animation(raw: bytes, start: int, end: int) -> None:
    tracks = u32(raw, start)
    count = u32(raw, start + 4)
    assert tracks + count * TRACK_SIZE <= end
    for index in range(count):
        track = tracks + index * TRACK_SIZE
        size = u32(raw, track + 8)
        if u32(raw, track + 0x0C):
            assert u32(raw, track + 0x0C) + size <= end
        if u32(raw, track + 0x20):
            assert u32(raw, track + 0x20) + 32 <= end
    events = u32(raw, start + 0x34)
    if events:
        assert events + 4 * 72 <= end
        for group in range(4):
            at = events + group * 72
            event_count = u32(raw, at + 64)
            if u32(raw, at + 68):
                assert u32(raw, at + 68) + event_count * 8 <= end


def main() -> int:
    if len(sys.argv) != 4:
        print(__doc__)
        return 2
    source_arc, target_arc, output_arc = map(Path, sys.argv[1:])

    source_entries = arc_entries(source_arc.read_bytes())
    [source_motion] = [
        entry for entry in source_entries if entry["name"] == rb"player\mot\w07\w07"
    ]
    source_raw = source_motion["payload"]
    source_count, source_offsets = lmt_offsets(source_raw)
    assert source_count == 435, source_count
    for slot in SOURCE_SLOTS:
        assert source_offsets[slot]

    starts = [source_offsets[slot] for slot in SOURCE_SLOTS]
    chunk_start = starts[0]
    chunk_end = block_end(source_offsets, len(source_raw), SOURCE_SLOTS[-1])
    assert starts == sorted(starts), starts
    assert all(chunk_start <= start < chunk_end for start in starts)

    relocated: dict[int, list[tuple[int, int, str]]] = {}
    for slot in SOURCE_SLOTS:
        start = source_offsets[slot]
        end = block_end(source_offsets, len(source_raw), slot)
        validate_animation(source_raw, start, end)
        relocated[slot] = pointer_locations(source_raw, start, end)

    target_entries = arc_entries(target_arc.read_bytes())
    assert len(target_entries) == 1, len(target_entries)
    target_entry = target_entries[0]
    assert target_entry["name"] == rb"player\mot\w03\w03_rise_preview"
    target_raw = bytearray(target_entry["payload"])
    target_count, target_offsets = lmt_offsets(bytes(target_raw))
    assert target_count == 256, target_count
    for slot in TARGET_SLOTS:
        # Keep the slot count and every native carrier intact. These clips are
        # generated but unreferenced by the plugin's ground state machine.
        assert target_offsets[slot] or slot < 24, (slot, target_offsets[slot])

    # Append the complete 83..91 span so all nine blocks receive one uniform
    # relocation delta and keeps their contiguous layout.
    chunk = bytearray(source_raw[chunk_start:chunk_end])
    while len(target_raw) % 16:
        target_raw.append(0)
    new_chunk_start = len(target_raw)
    delta = new_chunk_start - chunk_start
    assert delta > 0
    for slot in SOURCE_SLOTS:
        for location, value, role in relocated[slot]:
            position = location - chunk_start
            assert 0 <= position <= len(chunk) - 4
            put32(chunk, position, value + delta)
    target_raw.extend(chunk)

    for index, slot in enumerate(TARGET_SLOTS):
        target_offsets[slot] = new_chunk_start + (
            source_offsets[SOURCE_SLOTS[index]] - chunk_start
        )
    struct.pack_into(f"<{target_count}I", target_raw, 8, *target_offsets)

    # Validate every copied animation after relocation.
    new_offsets = lmt_offsets(bytes(target_raw))[1]
    for slot, source_slot in zip(TARGET_SLOTS, SOURCE_SLOTS):
        start = new_offsets[slot]
        end = block_end(new_offsets, len(target_raw), slot)
        source_start = source_offsets[source_slot]
        source_end = block_end(source_offsets, len(source_raw), source_slot)
        assert start == new_chunk_start + source_start - chunk_start
        assert end - start == source_end - source_start
        validate_animation(bytes(target_raw), start, end)
        assert struct.unpack_from("<II", target_raw, start + 4) == struct.unpack_from(
            "<II", source_raw, source_start + 4
        )
        for location, value, role in relocated[source_slot]:
            position = start + (location - source_start)
            assert u32(target_raw, position) == value + delta, role

    # Apart from the directory entries we repointed, nothing before the append
    # point may change.
    untouched = 8 + target_count * 4
    assert (
        bytes(target_raw[untouched : len(target_entry["payload"])])
        == target_entry["payload"][untouched:]
    )

    new_entries = [dict(target_entry, payload=bytes(target_raw))]
    output_arc.write_bytes(pack_arc(new_entries))

    # Round-trip the output ARC and the LMT directory.
    written = arc_entries(output_arc.read_bytes())
    assert len(written) == 1 and written[0]["payload"] == bytes(target_raw)
    count, offsets = lmt_offsets(written[0]["payload"])
    assert count == 256
    for slot in TARGET_SLOTS:
        assert offsets[slot] == new_offsets[slot]
    print(
        "PASS: copied slots",
        ",".join(map(str, SOURCE_SLOTS)),
        "->",
        ",".join(map(str, TARGET_SLOTS)),
        f"(LMT {len(target_raw):,} bytes, ARC {output_arc.stat().st_size:,} bytes)",
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
