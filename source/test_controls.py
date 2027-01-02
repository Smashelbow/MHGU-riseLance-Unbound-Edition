"""Unicorn tests for the compiled ZR-guard / R-sprint control remap."""

import struct
import sys
import hashlib
import re
import zlib
from pathlib import Path

sys.path.insert(0, r"C:\gu\.tools\python")
from unicorn import UC_ARCH_ARM, UC_HOOK_CODE, UC_MODE_ARM, Uc
from unicorn.arm_const import (
    UC_ARM_REG_LR,
    UC_ARM_REG_R0,
    UC_ARM_REG_R1,
    UC_ARM_REG_R2,
    UC_ARM_REG_R3,
    UC_ARM_REG_SP,
)

ROOT = Path(__file__).resolve().parent
NRO = ROOT / "build" / "rise_lance_preview.nro"
ELF = ROOT / "build" / "rise_lance_preview.elf"
ARC = ROOT / "build" / "rise_lance_preview.arc"

X = 0x20
A = 0x100
Y = 0x10
R = 0x40
ZR = 0x800
WEAPON_R = 0x8000
L = 0x400
ZL = 0x200
GUARD = ZR | WEAPON_R
SHOULDERS = R | ZR | WEAPON_R
WAIT, INPUT_MID, INPUT_HIGH, INPUT_SWEEP, INPUT_STEP, INPUT_GUARD, INPUT_COUNTER = range(7)
INPUT_DASH, INPUT_SHIELD_RUN, INPUT_TACKLE, INPUT_GUARD_POKE = 7, 8, 9, 10
SENTINEL = 0x7F000


def elf_symbols(elf: bytes) -> dict[str, int]:
    shoff, = struct.unpack_from("<I", elf, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", elf, 0x2E)
    sections = []
    for index in range(shnum):
        sections.append(struct.unpack_from("<10I", elf, shoff + index * shentsize))
    shstr = sections[shstrndx]
    for name, kind, _flags, _addr, offset, size, link, _info, _align, _entsize in sections:
        if kind != 2:
            continue
        strings = sections[link]
        table = elf[strings[4]:strings[4] + strings[5]]
        result = {}
        for index in range(size // 16):
            name_off, value, _size, _info, _other, _shndx = struct.unpack_from(
                "<IIIBBH", elf, offset + index * 16
            )
            end = table.find(b"\0", name_off)
            symbol = table[name_off:end].decode("utf-8", "replace")
            if symbol:
                result[symbol] = value
        return result
    raise ValueError("ELF has no symbol table")


def elf_import_slot(elf: bytes, wanted: str) -> int:
    """Return the GOT slot of an imported host function."""
    shoff, = struct.unpack_from("<I", elf, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", elf, 0x2E)
    sections = [struct.unpack_from("<10I", elf, shoff + i * shentsize)
                for i in range(shnum)]
    shstr = sections[shstrndx]
    names = elf[shstr[4]:shstr[4] + shstr[5]]

    def name_of(section):
        start = section[0]
        return names[start:names.find(b"\0", start)].decode()

    dynsym = next(s for s in sections if name_of(s) == ".dynsym")
    dynstr = sections[dynsym[6]]
    strings = elf[dynstr[4]:dynstr[4] + dynstr[5]]
    relplt = next(s for s in sections if name_of(s) == ".rel.plt")
    for index in range(relplt[5] // 8):
        offset, info = struct.unpack_from("<II", elf, relplt[4] + index * 8)
        symbol = info >> 8
        name_off, _value, _size, _info, _other, _shndx = struct.unpack_from(
            "<IIIBBH", elf, dynsym[4] + symbol * 16)
        name = strings[name_off:strings.find(b"\0", name_off)].decode("utf-8", "replace")
        if name == wanted:
            return offset
    raise ValueError(f"missing import {wanted}")


NRO_BYTES = NRO.read_bytes()
SYMBOLS = elf_symbols(ELF.read_bytes())
FUNC_QUEST_INPUT = SYMBOLS["lance_quest_input"]
FUNC_READ_INPUT = SYMBOLS["read_input"]
FUNC_ON_LOAD = SYMBOLS["forge_onLoad"]
FUNC_PL_INPUT = SYMBOLS["lance_pl_input"]
ADDR_BASE = SYMBOLS["base"]
ADDR_QUEST_HOOK = SYMBOLS["native_quest_input"]
ADDR_PL_HOOK = SYMBOLS["native_pl_input"]
ADDR_REMAP_APPLIED = SYMBOLS["input_remap_applied"]
ADDR_SHEATH_ACTOR = SYMBOLS["sheath_actor"]
ADDR_SHEATH_WAIT = SYMBOLS["sheath_wait"]
ADDR_SHEATH_INJECTED = SYMBOLS["sheath_injected"]
ADDR_BOOK_PRECISE = SYMBOLS["book_precise_guard"]
ADDR_BOOK_CHARGE = SYMBOLS["book_shield_charge"]
ADDR_BOOK_TACKLE = SYMBOLS["book_shield_tackle"]
ADDR_ACTIVE_BOOK = SYMBOLS["active_book"]
ADDR_BOOK_PENDING = SYMBOLS["book_switch_pending"]
ADDR_BOOK_TARGET = SYMBOLS["book_switch_target"]
FUNC_SWAP_READY = SYMBOLS["swap_assets_ready"]
ADDR_PREVIEW = SYMBOLS["preview"]
ADDR_GROUND = SYMBOLS["ground"]
ADDR_ZR_SHEATH_ACTIONABLE_PREV = SYMBOLS["zr_sheath_actionable_prev"]
ADDR_ZR_DRAWN_ACTIONABLE_PREV = SYMBOLS["zr_drawn_actionable_prev"]
ADDR_CHORD_ACTOR = SYMBOLS["chord_actor"]
ADDR_CHARGE_CART_ACTOR = SYMBOLS["charge_human_cart_chord_actor"]
ADDR_CHARGE_CART_TTL = SYMBOLS["charge_human_cart_chord_ttl"]


def call_read_input(held: int, pressed: int, guard: int, directed: bool,
                    remap_active: bool = True, shield_charge: bool = True,
                    shield_tackle: bool = True, precise: bool = True,
                    active_book: int = 0) -> int:
    mu = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    mu.mem_map(0, 0x100000)
    mu.mem_write(0, NRO_BYTES)
    mu.mem_write(ADDR_REMAP_APPLIED, bytes([1 if remap_active else 0]))
    mu.mem_write(ADDR_ACTIVE_BOOK, bytes([active_book]))
    mu.mem_write(ADDR_BOOK_PRECISE + active_book, bytes([1 if precise else 0]))
    mu.mem_write(ADDR_BOOK_CHARGE + active_book, bytes([1 if shield_charge else 0]))
    mu.mem_write(ADDR_BOOK_TACKLE + active_book, bytes([1 if shield_tackle else 0]))
    mu.mem_map(0x300000, 0x1000)
    log_stub = 0x301000
    mu.mem_map(log_stub, 0x1000)
    mu.mem_write(log_stub, b"\x1e\xff\x2f\xe1")
    try:
        mu.mem_write(elf_import_slot(ELF.read_bytes(), "forge_log"),
                     struct.pack("<I", log_stub))
    except ValueError:
        # Formal builds compile all forge_log calls out, so the import may
        # legitimately be absent.  The tests still exercise the same code.
        pass
    for register, value in zip((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3),
                               (held, pressed, guard, int(directed))):
        mu.reg_write(register, value)
    mu.reg_write(UC_ARM_REG_SP, 0x300800)
    mu.reg_write(UC_ARM_REG_LR, SENTINEL)
    mu.emu_start(FUNC_READ_INPUT, SENTINEL)
    return mu.reg_read(UC_ARM_REG_R0)


def expected_remap(bits: int, sprint: int, drawn: bool, can_sprint: bool) -> int:
    if drawn:
        mapped = bits & ~SHOULDERS
        if bits & ZR:
            mapped |= ZR | WEAPON_R | (R if sprint == R else 0)
        return mapped
    mapped = bits
    if sprint == R:
        mapped &= ~(R | ZR)
        if bits & R:
            mapped |= ZR
        if bits & ZR:
            mapped |= R
    if can_sprint and (bits & (X | A)) != (X | A):
        mapped = (mapped & ~sprint) | (sprint if bits & R else 0)
    if bits & ZR:
        mapped |= ZR | sprint | WEAPON_R
    return mapped


def run_quest_input(case: dict) -> tuple[int, dict, list[int]]:
    base = 0x10000000
    actor = 0x20000000
    pad = 0x21000000
    original = 0x22000000
    stack = 0x24000000
    sprint_stub = base + 0x65F93C
    pad_pointer = base + 0x188C670
    original_buttons = [
        0,
        case.get("held", 0),
        case.get("previous", 0),
        case.get("pressed", 0),
        case.get("released", 0),
    ]
    captured = {"calls": 0, "buttons": None, "actor": None}

    mu = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    mu.mem_map(0, 0x100000)
    mu.mem_write(0, NRO_BYTES)
    mu.mem_write(ADDR_BASE, struct.pack("<I", base))
    mu.mem_write(ADDR_QUEST_HOOK, struct.pack("<I", original))
    mu.mem_write(ADDR_PL_HOOK, struct.pack("<I", 0x22000100))
    mu.mem_map(base, 0x800000)
    mu.mem_map(0x11880000, 0x20000)
    mu.mem_map(actor, 0x4000)
    mu.mem_map(pad, 0x10000)
    mu.mem_map(original, 0x1000)
    mu.mem_map(stack, 0x10000)
    # stubs: bx lr
    mu.mem_write(sprint_stub, b"\x1e\xff\x2f\xe1")
    mu.mem_write(original, b"\x1e\xff\x2f\xe1")
    log_stub = original + 0x400
    mu.mem_write(log_stub, b"\x1e\xff\x2f\xe1")
    try:
        mu.mem_write(elf_import_slot(ELF.read_bytes(), "forge_log"),
                     struct.pack("<I", log_stub))
    except ValueError:
        pass
    mu.mem_write(pad_pointer, struct.pack("<I", pad))
    mu.mem_write(pad + 0x6B98, struct.pack("<5I", *original_buttons))
    vtable = base + (0x174B4F0 if case.get("lance", True) else 0x174CF64)
    mu.mem_write(actor, struct.pack("<I", vtable))
    mu.mem_write(actor + 0x13CC, bytes([1 if case.get("local", True) else 0]))
    mu.mem_write(actor + 0x2506, struct.pack("<H", case.get("state", 1)))
    mu.mem_write(actor + 0x250A, struct.pack("<H", case.get("action", 1)))
    mu.mem_write(actor + 0x2505, bytes([case.get("physics", 0)]))
    mu.mem_write(actor + 0x2749, bytes([1 if case.get("drawn", True) else 0]))
    mu.mem_write(actor + 0x2514, struct.pack("<I", case.get("air", 0)))
    book = case.get("active_book", 0)
    mu.mem_write(ADDR_ACTIVE_BOOK, bytes([book]))
    for index in (0, 1):
        mu.mem_write(ADDR_BOOK_PRECISE + index,
                     bytes([1 if case.get("precise", True) else 0]))
        mu.mem_write(ADDR_BOOK_CHARGE + index,
                     bytes([1 if case.get("shield_charge", True) else 0]))
        mu.mem_write(ADDR_BOOK_TACKLE + index,
                     bytes([1 if case.get("shield_tackle", True) else 0]))
    sprint_value = case["sprint"]
    held_case = case.get("held", 0)
    previous_case = case.get("previous", 0)
    drawn_case = case.get("drawn", True)
    state_case = case.get("state", 1)
    action_case = case.get("action", 1)
    air_case = case.get("air", 0)
    zr_prev = (previous_case & ZR) != 0
    sheathed_ready = (
        not drawn_case and zr_prev and state_case in (1, 2) and action_case <= 5
        and not (air_case & 0x400) and not (held_case & ZL)
    )
    drawn_ready = (
        drawn_case and zr_prev and not (held_case & ZL) and not (air_case & 0x400)
        and (((state_case in (1, 2)) and action_case <= 5) or
             (state_case == 16 and action_case == 0))
    )
    mu.mem_write(ADDR_ZR_SHEATH_ACTIONABLE_PREV, bytes([1 if sheathed_ready else 0]))
    mu.mem_write(ADDR_ZR_DRAWN_ACTIONABLE_PREV, bytes([1 if drawn_ready else 0]))
    # The static actor-change block would otherwise clear the seeded
    # held-through-recovery history on the first call of each fresh emulator.
    mu.mem_write(ADDR_CHORD_ACTOR, struct.pack("<I", actor))

    def on_code(uc, address, _size, _user):
        if address == sprint_stub:
            uc.reg_write(UC_ARM_REG_R0, sprint_value)
        elif address == original:
            captured["calls"] += 1
            captured["actor"] = uc.reg_read(UC_ARM_REG_R0)
            captured["buttons"] = list(struct.unpack("<5I", uc.mem_read(pad + 0x6B98, 20)))
            uc.reg_write(UC_ARM_REG_R0, 0xA5A5A5A5)

    mu.hook_add(UC_HOOK_CODE, on_code)
    mu.reg_write(UC_ARM_REG_R0, actor)
    mu.reg_write(UC_ARM_REG_SP, stack + 0x8000)
    mu.reg_write(UC_ARM_REG_LR, SENTINEL)
    mu.emu_start(FUNC_QUEST_INPUT, SENTINEL)
    result = mu.reg_read(UC_ARM_REG_R0)
    after = list(struct.unpack("<5I", mu.mem_read(pad + 0x6B98, 20)))
    assert result == 0xA5A5A5A5, f"{case['name']}: return {result:#x}"
    assert captured["calls"] == 1, f"{case['name']}: original called {captured['calls']} times"
    assert captured["actor"] == actor, f"{case['name']}: original got wrong actor"
    assert after == original_buttons, f"{case['name']}: pad words were not restored"
    captured["sheath_wait"] = mu.mem_read(ADDR_SHEATH_WAIT, 1)[0]
    captured["sheath_actor"] = struct.unpack("<I", mu.mem_read(ADDR_SHEATH_ACTOR, 4))[0]
    captured["active_book"] = mu.mem_read(ADDR_ACTIVE_BOOK, 1)[0]
    captured["book_pending"] = mu.mem_read(ADDR_BOOK_PENDING, 1)[0]
    captured["book_target"] = mu.mem_read(ADDR_BOOK_TARGET, 1)[0]
    captured["charge_cart_actor"] = struct.unpack(
        "<I", mu.mem_read(ADDR_CHARGE_CART_ACTOR, 4))[0]
    captured["charge_cart_ttl"] = mu.mem_read(ADDR_CHARGE_CART_TTL, 1)[0]
    return result, captured, after


def test_on_load() -> None:
    mu = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    mu.mem_map(0, 0x100000)
    mu.mem_write(0, NRO_BYTES)
    mu.mem_map(0x300000, 0x1000)
    params = 0x300000
    mu.reg_write(UC_ARM_REG_R0, params)
    mu.reg_write(UC_ARM_REG_SP, 0x300800)
    mu.reg_write(UC_ARM_REG_LR, SENTINEL)
    mu.emu_start(FUNC_ON_LOAD, SENTINEL)
    raw = bytes(mu.mem_read(params, 70))
    major, minor, patch = struct.unpack_from("<HHH", raw)
    name = raw[6:70].split(b"\0", 1)[0].decode("utf-8")
    assert (major, minor, patch) == (2, 0, 287), (major, minor, patch)
    assert name == "riseLance: Unbound Edition", name
    print(f"PASS forge_onLoad: ABI {major}.{minor}.{patch}, name={name}")


def test_sheathe_injection() -> None:
    base = 0x20000000
    stub = 0x22000000
    stack = 0x24000000
    mu = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    mu.mem_map(0, 0x100000)
    mu.mem_write(0, NRO_BYTES)
    mu.mem_write(ADDR_PL_HOOK, struct.pack("<I", stub))
    mu.mem_map(base, 0x4000)
    mu.mem_map(stub, 0x1000)
    mu.mem_map(stack, 0x10000)
    mu.mem_write(stub, b"\x1e\xff\x2f\xe1")

    def reset(*, actor_value=base, drawn=1, group=1, action=0, wait=1, injected=0):
        for off, size in ((0x1414, 0x10), (0x2500, 4)):
            mu.mem_write(base + off, bytes(size))
        mu.mem_write(base + 0x2749, bytes([drawn]))
        mu.mem_write(base + 0x2506, struct.pack("<H", group))
        mu.mem_write(base + 0x250A, struct.pack("<H", action))
        mu.mem_write(ADDR_SHEATH_ACTOR, struct.pack("<I", actor_value))
        mu.mem_write(ADDR_SHEATH_WAIT, bytes([wait]))
        mu.mem_write(ADDR_SHEATH_INJECTED, bytes([injected]))

    def call_pl(actor=base):
        mu.reg_write(UC_ARM_REG_R0, actor)
        mu.reg_write(UC_ARM_REG_SP, stack + 0x8000)
        mu.reg_write(UC_ARM_REG_LR, SENTINEL)
        mu.emu_start(FUNC_PL_INPUT, SENTINEL)

    reset()
    call_pl()
    assert struct.unpack("<I", mu.mem_read(base + 0x1414, 4))[0] & ((1 << 0x0D) | (1 << 0x0E))
    assert struct.unpack("<I", mu.mem_read(base + 0x141C, 4))[0] & (1 << 28)
    assert struct.unpack("<I", mu.mem_read(base + 0x2500, 4))[0] & 0x20000
    assert mu.mem_read(ADDR_SHEATH_INJECTED, 1)[0] == 1
    assert mu.mem_read(ADDR_SHEATH_WAIT, 1)[0] == 1
    print("PASS R alone raises native standing/walking/Valor sheathe keys")

    reset(group=1, action=2)
    call_pl()
    assert mu.mem_read(base + 0x1414, 8) == b"\0" * 8
    assert mu.mem_read(base + 0x141C, 4) == b"\0" * 4
    assert mu.mem_read(ADDR_SHEATH_WAIT, 1)[0] == 0
    assert mu.mem_read(ADDR_SHEATH_INJECTED, 1)[0] == 0
    print("PASS sheathe-in-progress clears the request without extra keys")

    reset(wait=0)
    call_pl()
    assert mu.mem_read(base + 0x1414, 8) == b"\0" * 8
    assert mu.mem_read(ADDR_SHEATH_INJECTED, 1)[0] == 0
    reset(actor_value=base + 0x100)
    call_pl()
    assert mu.mem_read(base + 0x1414, 8) == b"\0" * 8
    print("PASS sheathe keys require an armed request for this local lance")


def test_swap_motion_archive() -> None:
    raw = ARC.read_bytes()
    assert raw[:6] == b"ARC\0\x11\0", raw[:6]
    count = struct.unpack_from("<H", raw, 6)[0]
    assert count == 1, count
    name = raw[12:76].split(b"\0", 1)[0]
    kind, compressed, size, offset = struct.unpack_from("<4I", raw, 76)
    assert name == rb"player\mot\w03\w03_rise_preview", name
    assert kind == 0x76820D81, hex(kind)
    payload = zlib.decompress(raw[offset:offset + compressed])
    assert (size & 0x3FFFFFFF) == len(payload)
    assert payload[:4] == b"LMT\0"
    version, slots = struct.unpack_from("<HH", payload, 4)
    assert (version, slots) == (67, 256), (version, slots)
    directory = struct.unpack_from(f"<{slots}I", payload, 8)
    expected = [97, 129, 33, 106, 107, 110, 107, 18, 42]
    for slot, frames in zip(range(24, 33), expected):
        start = directory[slot]
        assert start, slot
        tracks, track_count, frame_count = struct.unpack_from("<III", payload, start)
        assert (track_count, frame_count) == (21, frames), (slot, track_count, frame_count)
        assert start <= tracks < len(payload)
    print("PASS preview ARC contains the nine imported Swap clips in slots 24..32")


def test_swap_asset_guard() -> None:
    image, bank = 0x300000, 0x301000

    def ready(frames: list[int]) -> int:
        mu = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        mu.mem_map(0, 0x100000)
        mu.mem_write(0, NRO_BYTES)
        mu.mem_map(image, 0x10000)
        mu.mem_write(ADDR_PREVIEW, struct.pack("<I", image))
        mu.mem_write(image + 0x64, struct.pack("<I", bank))
        mu.mem_write(bank + 6, struct.pack("<H", 256))
        for index, frame_count in enumerate(frames):
            slot = 24 + index
            header = image + 0x2000 + index * 0x40
            mu.mem_write(bank + 8 + 4 * slot, struct.pack("<I", header))
            mu.mem_write(header + 8, struct.pack("<I", frame_count))
        mu.reg_write(UC_ARM_REG_SP, 0x300800)
        mu.reg_write(UC_ARM_REG_LR, SENTINEL)
        mu.emu_start(FUNC_SWAP_READY, SENTINEL)
        return mu.reg_read(UC_ARM_REG_R0)

    good = [97, 129, 33, 106, 107, 110, 107, 18, 42]
    assert ready(good) == 1
    bad = good.copy()
    bad[1] = 33
    assert ready(bad) == 0
    print("PASS Swap asset guard reads LMT +8 and checks all nine frame counts")


def test_chord_edge_tracking() -> None:
    base = 0x10000000
    actor = 0x20000000
    pad = 0x21000000
    original = 0x22000000
    stack = 0x24000000
    sprint_stub = base + 0x65F93C
    pad_pointer = base + 0x188C670
    chord = ZL | X | A

    mu = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    mu.mem_map(0, 0x100000)
    mu.mem_write(0, NRO_BYTES)
    mu.mem_write(ADDR_BASE, struct.pack("<I", base))
    mu.mem_write(ADDR_QUEST_HOOK, struct.pack("<I", original))
    mu.mem_write(ADDR_PL_HOOK, struct.pack("<I", 0x22000100))
    mu.mem_map(base, 0x800000)
    mu.mem_map(0x11880000, 0x20000)
    mu.mem_map(actor, 0x4000)
    mu.mem_map(pad, 0x10000)
    mu.mem_map(original, 0x1000)
    mu.mem_map(stack, 0x10000)
    mu.mem_write(sprint_stub, b"\x1e\xff\x2f\xe1")
    mu.mem_write(original, b"\x1e\xff\x2f\xe1")
    mu.mem_write(pad_pointer, struct.pack("<I", pad))
    # The new chord-queued log calls the imported forge_log; give it an
    # empty bx-lr stub instead of the unresolved host GOT slot.
    log_stub = original + 0x400
    mu.mem_write(log_stub, b"\x1e\xff\x2f\xe1")
    try:
        mu.mem_write(elf_import_slot(ELF.read_bytes(), "forge_log"),
                     struct.pack("<I", log_stub))
    except ValueError:
        pass
    mu.mem_write(actor, struct.pack("<I", base + 0x174B4F0))
    mu.mem_write(actor + 0x13CC, bytes([1]))
    mu.mem_write(actor + 0x2506, struct.pack("<H", 1))
    mu.mem_write(actor + 0x250A, struct.pack("<H", 1))
    mu.mem_write(actor + 0x2749, bytes([1]))

    def set_pad(held: int, previous: int, pressed: int) -> None:
        mu.mem_write(pad + 0x6B98, struct.pack("<5I", 0, held, previous, pressed, 0))

    def call() -> None:
        mu.reg_write(UC_ARM_REG_R0, actor)
        mu.reg_write(UC_ARM_REG_SP, stack + 0x8000)
        mu.reg_write(UC_ARM_REG_LR, SENTINEL)
        mu.emu_start(FUNC_QUEST_INPUT, SENTINEL)

    def pending() -> int:
        return mu.mem_read(ADDR_BOOK_PENDING, 1)[0]

    captured: list[list[int]] = []

    def on_code(uc, address, _size, _user) -> None:
        if address == sprint_stub:
            uc.reg_write(UC_ARM_REG_R0, R)
        elif address == original:
            captured.append(list(struct.unpack("<5I", uc.mem_read(pad + 0x6B98, 20))))

    mu.hook_add(UC_HOOK_CODE, on_code)

    set_pad(chord, 0, X | A)
    call()
    assert pending() == 1
    # Clear the consumed request, then simulate a held chord whose pad
    # "previous" word has been clobbered. The local edge state must not re-arm.
    mu.mem_write(ADDR_BOOK_PENDING, bytes([0]))
    set_pad(chord, 0, X | A)
    call()
    assert pending() == 0
    set_pad(0, chord, 0)
    call()
    set_pad(chord, 0, X | A)
    call()
    assert pending() == 1
    print("PASS ZL+X+A chord tracks the local edge without re-arming while held")

    # A lone ZL+face press must be hidden for the four-frame chord grace,
    # then replayed as a normal press so Hunter Arts keep working.
    mu.mem_write(ADDR_BOOK_PENDING, bytes([0]))
    set_pad(0, chord, 0)
    call()
    captured.clear()
    set_pad(ZL | X, ZL, X)
    call()
    assert (captured[-1][1] & X) == 0 and (captured[-1][3] & X) == 0
    for _ in range(3):
        set_pad(ZL | X, ZL | X, 0)
        call()
        assert (captured[-1][1] & X) == 0 and (captured[-1][3] & X) == 0
    set_pad(ZL | X, ZL | X, 0)
    call()
    assert (captured[-1][1] & X) and (captured[-1][3] & X)
    print("PASS lone ZL+face is held for the chord grace and replayed once")

    # Releasing the face inside the ZL grace (a quick hunter-art tap) must
    # replay it immediately with ZL rather than waiting for the grace to end.
    set_pad(0, ZL | X, 0)
    call()
    captured.clear()
    set_pad(ZL | X, ZL, X)
    call()
    assert (captured[-1][1] & X) == 0 and (captured[-1][3] & X) == 0
    set_pad(ZL, ZL | X, 0)
    call()
    assert (captured[-1][1] & X) and (captured[-1][3] & X)
    assert captured[-1][1] & ZL
    print("PASS quick ZL+face tap is replayed when the face is released")

    # If the second face arrives inside the grace, it must become a chord
    # without leaking either face or ZL into the native input call.
    set_pad(0, ZL | X, 0)
    call()
    captured.clear()
    set_pad(ZL | X, 0, X)
    call()
    set_pad(ZL | X | A, ZL | X, A)
    call()
    assert pending() == 1
    assert (captured[-1][1] & chord) == 0 and (captured[-1][3] & chord) == 0
    print("PASS second face inside the grace selects the swap chord only")

    # A stale A held over from a mount/finisher must not turn a fresh ZL+X
    # Hunter Art press into ZL+X+A.  Hide only A; ZL+X must still reach the
    # native art input after the single-face grace.
    set_pad(0, chord, 0)
    call()
    mu.mem_write(ADDR_BOOK_PENDING, bytes([0]))
    set_pad(A, 0, A)
    call()
    for _ in range(5):
        set_pad(A, A, 0)
        call()
    captured.clear()
    set_pad(chord, A, ZL | X)
    call()
    assert pending() == 0
    assert (captured[-1][1] & A) == 0 and (captured[-1][3] & A) == 0
    assert captured[-1][1] & ZL
    for _ in range(3):
        set_pad(chord, chord, 0)
        call()
        assert (captured[-1][1] & A) == 0
    set_pad(chord, chord, 0)
    call()
    assert (captured[-1][1] & (ZL | X)) == (ZL | X)
    assert captured[-1][3] & X and (captured[-1][1] & A) == 0
    print("PASS stale A is hidden from a fresh ZL+X art press instead of swapping")

    # Single-face input must not be held back to wait for a possible chord.
    # Sweep recovery is handled in update_ground after X has already started
    # the normal thrust.
    set_pad(0, chord, 0)
    call()
    set_pad(0, 0, 0)
    call()
    captured.clear()
    set_pad(X, 0, X)
    call()
    assert (captured[-1][1] & X) and (captured[-1][3] & X)
    set_pad(X | A, X, A)
    call()
    assert (captured[-1][1] & (X | A)) == (X | A)
    assert captured[-1][3] & A
    set_pad(0, X | A, 0)
    call()
    print("PASS single X/A input is sent immediately without chord-wait hiding")

    # A sheathed ZR press sends the sprint R role only for the initial two
    # held frames so the native draw-guard entry starts; after that the R bit
    # is dropped and native ZR stays held so the hunter does not keep running.
    mu.mem_write(actor + 0x2749, bytes([0]))
    mu.mem_write(actor + 0x2506, struct.pack("<H", 1))
    mu.mem_write(actor + 0x250A, struct.pack("<H", 1))
    set_pad(0, 0, 0)
    call()
    captured.clear()
    set_pad(ZR, 0, ZR)
    call()
    assert captured[-1][1] & R and captured[-1][1] & ZR
    assert captured[-1][1] & WEAPON_R
    assert (captured[-1][1] & (X | A)) == (X | A)
    set_pad(ZR, ZR, 0)
    call()
    assert captured[-1][1] & R
    set_pad(ZR, ZR, 0)
    call()
    assert (captured[-1][1] & R) == 0
    assert captured[-1][1] & ZR and captured[-1][1] & WEAPON_R
    assert (captured[-1][1] & (X | A)) == (X | A)
    print("PASS sheathed ZR keeps the sprint R role only for the initial pulse")

    # Holding ZR through a non-actionable recovery state must re-press the
    # R+X+A draw-guard entry once the hunter becomes actionable again.
    mu.mem_write(actor + 0x2506, struct.pack("<H", 32))
    mu.mem_write(actor + 0x250A, struct.pack("<H", 6))
    set_pad(ZR, ZR, 0)
    call()
    captured.clear()
    mu.mem_write(actor + 0x2506, struct.pack("<H", 1))
    mu.mem_write(actor + 0x250A, struct.pack("<H", 1))
    set_pad(ZR, ZR, 0)
    call()
    assert (captured[-1][3] & (R | X | A)) == (R | X | A)
    assert captured[-1][1] & ZR and captured[-1][1] & WEAPON_R
    print("PASS held sheathed ZR re-presses the draw guard after recovery")
    mu.mem_write(actor + 0x2749, bytes([1]))

    # The same held-through-recovery case while the weapon is drawn must
    # synthesize a fresh ZR guard press once the hunter returns to idle.
    mu.mem_write(actor + 0x2506, struct.pack("<H", 32))
    mu.mem_write(actor + 0x250A, struct.pack("<H", 6))
    set_pad(ZR, ZR, 0)
    call()
    captured.clear()
    mu.mem_write(actor + 0x2506, struct.pack("<H", 1))
    mu.mem_write(actor + 0x250A, struct.pack("<H", 1))
    set_pad(ZR, ZR, 0)
    call()
    assert (captured[-1][3] & (ZR | R | WEAPON_R)) == (ZR | R | WEAPON_R)
    assert captured[-1][1] & ZR
    print("PASS held drawn ZR re-presses guard after recovery")

    # 2.0.210: no single-face hidden wait for ZR+X/A.  The guard face reaches
    # the game immediately; late chord recovery happens in the action state.
    mu.mem_write(actor + 0x2506, struct.pack("<H", 32))
    mu.mem_write(actor + 0x250A, struct.pack("<H", 0))
    set_pad(0, ZR | X, 0)
    call()
    captured.clear()
    set_pad(ZR | X, ZR, X)
    call()
    assert captured[-1][1] & X and captured[-1][3] & X
    print("PASS guard face input is sent immediately without single-face hiding")
    set_pad(0, ZR | X, 0)
    call()


def test_swap_fx_assets() -> None:
    forge = Path(r"C:\gu\mods\riseLance_unbound_edition\romfs\nativeNX\arc\forge")
    expected = {
        "rise_lance_rise_audio.arc": (
            "6cbb6241064c500372a588de6eb5fa43ddc11f2224296137254b03f1dd5b79bb", 279719
        ),
        "rise_lance_audio.arc": (
            "252ea29e73955fed0be5d8e910566bb9c3986e64e90a703cbe12626692b27fe1", 2266383
        ),
        "rise_lance_vfx_std.arc": (
            "d350e0d7f8a9cd26c879cff25d7929959ff4ad8da80fb6dd9e8669dc3c3b67b1", 855746
        ),
        "rise_lance_vfx_data.arc": (
            "0f1d8a9305a758f818dfd5121ae9c9eec2b2994fdd647d397044c9b4ea83088e", 4409855
        ),
    }
    for name, (digest, size) in expected.items():
        path = forge / name
        assert path.stat().st_size == size, (name, path.stat().st_size)
        assert hashlib.sha256(path.read_bytes()).hexdigest() == digest, name
    print("PASS swap audio/VFX ARC assets are present and unchanged")


def main() -> int:
    test_on_load()
    test_sheathe_injection()
    test_swap_motion_archive()
    test_swap_asset_guard()
    test_chord_edge_tracking()
    test_swap_fx_assets()
    # guard_button() must switch to ZR only after the input hook has applied.
    ground = (ROOT / "ground.inc").read_text(encoding="utf-8")
    assert ("return input_remap_applied ? (HUNTER_ZR | HUNTER_WEAPON_R) : "
            "(HUNTER_R | HUNTER_WEAPON_R);") in ground
    assert "bool zr_sheathed = !drawn && (held & HUNTER_ZR) && !(held & HUNTER_ZL);" in ground
    assert "bool sprint_pass = !drawn && (state == 1 || state == 2) &&" in ground
    assert "remap_lance_shoulders(held, sprint, drawn, sprint_pass);" in ground
    assert "remap_lance_shoulders(previous, sprint, drawn, sprint_pass);" in ground
    assert "mapped_held |= HUNTER_X | HUNTER_A;" in ground
    assert "zr_retrigger" in ground
    assert "2.0.176: retrigger whenever sheathed+ZR becomes actionable again" in ground
    assert "bool zr_retrigger = zr_actionable && !zr_sheath_actionable_prev;" in ground
    assert "if (input_remap_applied) {" in ground
    assert "input == INPUT_TACKLE || input == INPUT_STEP || input == INPUT_COUNTER ||" in ground
    assert "ground.buffered == INPUT_STEP || ground.buffered == INPUT_COUNTER ||" in ground
    assert "ground.buffered == INPUT_SHIELD_RUN ||" in ground
    assert "ground.buffered == INPUT_DASH)) {" in ground
    assert "input == INPUT_SHIELD_RUN || input == INPUT_DASH) &&" in ground
    assert "swap buffered dash frame=%u" in ground
    assert "swap follow dash frame=%u" in ground
    assert "swap evade buffered human cart frame=%u input=%u" in ground
    assert "swap evade follow human cart frame=%u input=%u" in ground
    assert "swap evade facing move=%u start=%u now=%u final=%u" in ground
    assert "swap_evade_final_heading" in ground
    assert "static uint16_t swap_evade_move_heading(enum Move move, uint16_t heading)" in ground
    assert "if (move == SWAP_EVADE_R) return (uint16_t)(heading - 16384u);" in ground
    assert "if (move == SWAP_EVADE_L) return (uint16_t)(heading + 16384u);" in ground
    assert "if (move == SWAP_EVADE_B) return (uint16_t)(heading + 32768u);" in ground
    assert "swap evade step facing: move=%u %u -> %u" in ground
    assert "ground.swap_evade_heading" in ground
    assert "heading + 16384u" in ground
    assert "heading - 16384u" in ground
    assert "charge turn start: heading %u -> %u" in ground
    assert "charge jump input: state=%u action=%u motion=0x%x heading=%u stick=%u" in ground
    assert "charge jump air aim: heading %u -> %u state=%u action=%u motion=0x%x frame=%.1f physics=%u air=0x%x" in ground
    assert "charge thrust start: action=%u motion=0x570 frame=%.1f landed=%u physics=%u air=0x%x" in ground
    assert "FIELD(uint16_t, actor, MOTION) != 0x570" in ground
    assert "charge jump chain start: state=16 action=%u motion=0x%x frame=%.1f landed=%u physics=%u air=0x%x" in ground
    assert "2.0.226: the first B jump from the native charge loop is" in ground
    assert "FIELD(uint16_t, actor, MOTION) == 0x598" in ground
    assert "FIELD(uint16_t, actor, MOTION) == 0x596" in ground
    assert "FIELD(uint16_t, actor, MOTION) == 0x595" in ground
    assert "unsigned attack = held_buttons | pressed_buttons;" in ground
    assert "if (!(attack & (HUNTER_X | HUNTER_A))) return;" in ground
    assert "if (charge_jump_aimed) return;" in ground
    assert "2.0.250: aim only while actually airborne" in ground
    assert "if (motion == 0x595 || landed(actor)) return;" in ground
    assert "if (held_buttons & guard_button()) return;" in ground
    assert "if (FIELD(uint16_t, actor, BUTTONS_HELD) & guard_button()) return;" in ground
    assert "heading != charge_jump_chain_heading" not in ground
    assert "charge jump attack input: action=%u motion=0x%x frame=%.1f physics=%u" in ground
    assert "charge jump late attack: heading=%u action=%u motion=0x%x frame=%.1f" in ground
    assert "static void charge_air_hit_begin(Word actor)" in ground
    assert "static void charge_air_hit_close(Word actor)" in ground
    assert "static void charge_air_hit_refresh(Word actor)" in ground
    assert "GROUND_CART_MV = 16, GROUND_FINISHER_MV = 50," in ground
    assert "AERIAL_DASH_MV = GROUND_CART_MV, AERIAL_FINISHER_MV = GROUND_FINISHER_MV," in ground
    assert "AERIAL_DASH_HIT_STOP = 4," in ground
    assert "AERIAL_DASH_POWER" not in ground
    assert "ground_finisher_mv" not in ground
    assert "charge_air_hit_power" not in ground
    assert "unsigned power = AERIAL_DASH_MV;" in ground
    assert "FIELD(uint16_t, actor, HIT_MV) = AERIAL_DASH_MV;" in ground
    assert "FIELD(uint16_t, actor, HIT_MV) = AERIAL_FINISHER_MV;" in ground
    assert "aerial finisher MV override: action=86 motion=0x%x mv=%u art=%u ground_finisher=%u" in ground
    assert "ground cart contact MV: %u" in ground
    assert "ground finisher contact MV: %u" in ground
    assert "aerial finisher contact MV: %u target=%u" in ground
    assert "if (ground_active(actor) && ground.move == CHARGE) {" in ground
    assert "art blocked during human cart: slot=%u id=%u state=%u action=%u motion=0x%x" in ground
    assert "call(0x2b7240, actor, 0, 8, 0);" not in ground
    assert "call(0x2b7240, actor, 0, 7, 5);" in ground
    assert "if (motion == 0x596 || motion == 0x595) {" in ground
    assert "static Word lance_hit_init(Word actor, Word mode, Word row, Word extra)" in ground
    assert "static Call native_hit_init;" in ground
    assert "aerial finisher hit init: row=%u motion=0x%x mv=%u art=%u target_mv=%u" in ground
    assert "hit damage: group=%u action=%u motion=0x%x mv=%u hit_id=%u target=0x%x hp_before=%d hp_after=%d delta=%d frames=%u" in ground
    assert "FIELD(uint16_t, hit_actor, HIT_ART) = AERIAL_FINISHER_MV;" in ground
    assert "FIELD(uint16_t, actor, HIT_ART) = AERIAL_FINISHER_MV;" in ground
    assert "base + 0x2b7240" in ground
    assert "hit apply: group=%u action=%u motion=0x%x mv=%u enable=%u hit_id=%u target=0x%x hp=%d hit_target=0x%x" in ground
    assert "hit result: group=%u action=%u motion=0x%x mv=%u art=%u kind=%u enable=%u hit_id=%u target=0x%x result=%u hp_before=%d hp_after=%d delta=%d hit_target_after=0x%x" in ground
    assert "int hp_after = FIELD(int32_t, target, 0x17b0);" in ground
    assert "Word hit_actor = work == bound_actor + ATTACK_WORK ? bound_actor : 0;" in ground
    assert "charge jump aerial dash hit start: action=%u motion=0x%x frame=%.1f power=%u hit_id=%u" in ground
    assert "charge jump aerial dash rearm start: timer=%.3f rate=0.600 hit_id=%u" in ground
    assert "charge jump aerial dash rearm: frame=%.1f timer=%.3f rate=0.600 hit_id=%u" in ground
    assert "charge_air_rearm_timer -= 0.6f * dt;" in ground
    assert "call(0x2b7240, actor, 0, 7, 5);" in ground
    assert "ground cart hit reset: row=%u extra=%u motion=0x%x frame=%.1f" in ground
    assert "FloatQuery2 query = (FloatQuery2)(uintptr_t)(base + 0x282870);" in ground
    assert "charge jump aerial dash hit end: action=%u motion=0x%x frame=%.1f landed=%u hit_id=%u target=0x%x enable=%u" in ground
    assert "FIELD(float, actor, HIT_TIME) = 120.f;" in ground
    assert "bool air_dash = motion == 0x598 &&" in ground
    assert "FIELD(uint8_t, actor, PHYSICS_MODE) == 2 && !landed(actor) &&" in ground
    assert "charge_air_hit_begin(actor);" in ground
    assert "charge_air_hit_refresh(actor);" in ground
    assert "charge_air_actor = actor;" in ground
    assert "charge_air_ttl = 180;" in ground
    assert "if (charge_air_ttl && --charge_air_ttl == 0) charge_air_actor = 0;" in ground
    assert "charge jump landing: attack -> no extra landing thrust frame=%.1f" in ground
    assert "static bool charge_jump_landing_follow(Word actor, enum Input input," in ground
    assert "if (input != INPUT_TACKLE && input != INPUT_STEP) return false;" not in ground
    assert "charge jump landing follow: input=%u frame=%.1f action=%u motion=0x%x" in ground
    assert "bool landing_thrust_recovery =" in ground
    assert "bool native_evade_landing =" in ground
    assert "landing thrust recovery hop: stick=%u heading=%u move=%u" in ground
    assert "bool native_bash_recovery =" in ground
    assert "native_request_group == 16 && native_request_action == 23 &&" in ground
    assert "FIELD(uint16_t, actor, MOTION) == 0x575 ||" in ground
    assert "FIELD(uint16_t, actor, MOTION) == 0x576);" in ground
    assert "} else if (native_bash_recovery) {" in ground
    assert "native bash recovery hop: stick=%u heading=%u move=%u" in ground
    assert "if (move == HOP_F) face(actor, target);" in ground
    assert "} else if (native_draw_attack_recovery) {" in ground
    assert "draw attack recovery hop: stick=%u heading=%u move=%u" in ground
    assert "native_request_group == 16 && native_request_action == 11 &&" in ground
    assert "native_current_motion == 0x60c);" in ground
    assert "if (charge_jump_follow != INPUT_TACKLE &&" not in ground
    assert "charge_jump_landing_follow(actor, charge_jump_follow," in ground
    assert "LAND_THRUST_FOLLOW_FRAME = 32," in ground
    assert "if (input == WAIT) return false;" in ground
    assert "if (frame < (float)LAND_THRUST_FOLLOW_FRAME) return false;" in ground
    assert "if (follow != WAIT) {" in ground
    assert "if (charge_jump_follow != WAIT) {" in ground
    assert "if (charge_jump_follow == INPUT_TACKLE ||" not in ground
    assert "if (charge_jump_follow != INPUT_TACKLE &&" not in ground
    assert "if (input == INPUT_TACKLE && frame < (float)LAND_THRUST_FOLLOW_FRAME)" not in ground
    assert "static Word charge_jump_mute_sound_actor;" in ground
    assert "static uint8_t charge_jump_mute_sound_ttl;" in ground
    assert "charge_jump_mute_sound_ttl = 90;" in ground
    assert "charge jump landing: attack -> LAND_THRUST frame=%.1f" not in ground
    assert "charge jump follow carried: input=%u frame=%.1f" not in ground
    assert "charge jump landing: no attack -> dash loop frame=%.1f" in ground
    assert "charge_jump_attack_wait = 1;" in ground
    assert "charge_jump_landing_done" in ground
    assert "bool landing = slot == 154 && (action == 62 || action == 47);" in ground
    assert "action != LANCE_DASH_ACTION && action != 47" in ground
    assert "post-jump charge rejump: action=%u motion=0x%x" in ground
    assert "native_action(actor, 16, 42, 0);" in ground
    assert "charge jump landing buffered: dir=%u action=%u motion=0x%x frame=%.1f" in ground
    assert "post-jump buffered input: dir=%u action=%u motion=0x%x" in ground
    assert "charge jump landing fast: action=%u motion=0x59a speed=2.0" in ground
    assert "play_lance_motion(actor, 154, 0.f, 2.0f, 0);" in ground
    assert "charge_landing_ttl = 60;" in ground
    assert "SHIELD_CHARGE_ENTRY_TURN = 65536 / 72" in ground
    assert "TURN_30_DEGREES = 65536 / 12, TURN_20_DEGREES = 65536 / 18," in ground
    assert "shield charge entry turn limited: heading=%u stick=%u applied=%d limit=%d" in ground
    assert "limited_direction(current, heading, SHIELD_CHARGE_ENTRY_TURN);" in ground
    assert "SHIELD_CHARGE_TURN_SPEED = 65536 / 448" in ground
    assert "turn_toward(actor, input_direction(actor), SHIELD_CHARGE_TURN_SPEED);" in ground
    assert "shield charge steering: heading %u -> %u" in ground
    assert "charge_thrust_aimed" not in ground
    assert "charge_thrust_heading" not in ground
    assert "bool guard_chord_state = (state == 32 && action <= 1) ||" in ground
    assert "ground.move >= HOP_F && ground.move <= HOP_LONG" in ground
    assert "guard chord grace: hop pending face=0x%x action=%u move=%u" in ground
    assert "bool hop_charge = is_hop(move) &&" in ground
    assert "(input == INPUT_SHIELD_RUN || input == INPUT_DASH);" in ground
    assert "hop charge buffered: move=%u frame=%.1f input=%u follow=%u" in ground
    assert "guard dash charge buffered: move=%u frame=%.1f input=%u follow=%u" in ground
    assert "bool guard_dash_charge = (move >= DASH_F && move <= DASH_B) &&" in ground
    assert "GUARD_DASH_CART_EARLY_FRAMES = 6," in ground
    assert "if (frame < (float)GUARD_DASH_CART_EARLY_FRAMES) {" in ground
    assert 'try_human_cart_chord(actor, input, "guard dash", frame)' in ground
    assert "guard dash human cart pre-input buffered: move=%u frame=%.1f input=%u follow=%u" in ground
    assert "else if (follow_window(move, input, frame, true)) {" in ground
    assert "guard dash human cart ignored after early window: frame=%.1f limit=%u" in ground
    assert "if (try_human_cart_chord(actor, input, source, frame)) return;" in ground
    assert 'const char *source = move == TACKLE ? "shield tackle" : "guard poke";' in ground
    assert "2.0.179: CROSS and the other followable attacks below no longer" in ground
    assert "2.0.119 timing retained; 2.0.179 allows every action at the same" in ground
    assert "2.0.179: every other action (guard, sheathe, sweep, reverse," in ground
    assert "2.0.179: ALL follow actions open at each move's own follow node" in ground
    assert "2.0.179: the landing accepts every action.  2.0.195: all actions" in ground
    assert "2.0.179: the landing's F104/B10 node now accepts every action." not in ground
    assert "case SKY_START: case SKY_UP: case SKY_DOWN:" in ground
    assert "case MID_FROM_LEAP: case HIGH_FROM_LEAP:" in ground
    assert "2.0.179: precise guard (JUST) accepts every recognised follow-up," in ground
    assert "if (move == JUST_HIT && input == INPUT_GUARD) {" in ground
    assert "const struct Motion *just_hit = &ground_motions[JUST_HIT];" in ground
    assert "JUST_HIT_REGUARD_EARLY = 24," in ground
    assert "JUST_WHIFF_REGUARD_DIVISOR = 5," in ground
    assert "unsigned open = just_hit->end > JUST_HIT_REGUARD_EARLY ?" in ground
    assert "just_hit->end - JUST_HIT_REGUARD_EARLY : 0;" in ground
    assert "unsigned open = just_hit->end > 12 ? just_hit->end - 12 : 0;" not in ground
    assert "if (buffering && just_hit->buffer < open) open -= just_hit->buffer;" in ground
    assert "unsigned open = just_hit->end > 5 ? just_hit->end - 5 : 0;" not in ground
    assert "unsigned open = just_hit->end > 10 ? just_hit->end - 10 : 0;" not in ground
    assert "if (move == JUST) guarding = true;" in ground
    assert "if (move == JUST && frame >= GUARD_OPENING)" not in ground
    assert "if (power < GUARD_MEDIUM) power = GUARD_MEDIUM;" in ground
    assert "2.0.192: the 2.0.189 all-direction precise-guard cone was too crude" in ground
    assert "if (delta > (int)GUARD_HALF_ARC &&" in ground
    assert "!(ground_active(actor) && in_carrier(actor) && power_guard(ground.move)))" in ground
    assert "return call(0x2f2ba0, actor, facing, 0, 0);" in ground
    assert "bool just_precise" not in ground
    assert "precise guard wide-angle" not in ground
    assert "if (input == INPUT_GUARD) return true;" not in ground
    assert "precise guard success: re-guard input ignored until clip ends" not in ground
    assert "POSE(CROSS,          66, 15,  0)" in ground
    assert "POSE(CROSS,          82, 15,  0)" not in ground
    assert "INVULNERABILITY_TIME = 0x2b40," in ground
    assert "static void grant_invulnerability(Word actor, float frames)" in ground
    assert "grant_invulnerability(actor, (float)ground_motions[JUST_HIT].end);" in ground
    assert "static bool try_buffered_follow(Word actor, enum Move move, float frame," in ground
    assert "all-action follow: move=%u input=%u frame=%.1f" in ground
    assert "if (try_buffered_follow(actor, move, frame, held, pressed, guard, menu))" in ground
    assert "backstep no floor -> natural fall: move=%u frame=%.1f y=%.1f floor=%.1f drop=%.1f" in ground
    assert "backstep no floor -> natural fall (empty air): move=%u frame=%.1f y=%.1f floor=%.1f drop=%.1f" in ground
    assert "if (is_backstep_hop(ground.move) && !probe_floor_near(actor)) {" in ground
    assert "if (is_backstep_hop(ground.move) && FIELD(uint8_t, actor, PHYSICS_MODE) == 0 &&" not in ground
    assert "static bool probe_floor_near(Word actor)" in ground
    assert "_Alignas(16) float lower[4] = {x, y - 50.f, z, 0.f};" in ground
    assert "requested downward threshold is 50" in ground
    assert "else if (is_backstep_hop(move) && !probe_floor_near(actor)) {" in ground
    assert "else if (is_backstep_hop(move) && FIELD(uint8_t, actor, PHYSICS_MODE) == 0 &&" not in ground
    assert "!probe_floor_near(actor)) {" in ground
    assert "native_action(actor, 4, 1, 0);" in ground
    assert "walk ZL hidden (no face input)" in ground
    assert "bool free_walk_zl_hide = (state == 1 || state == 2) && action <= 5;" in ground
    assert "free_walk_zl_hide && (mapped_held & HUNTER_ZL) && !zl_walk_show" in ground
    assert "static bool movement_owns_input(Word actor)" in ground
    assert "bool moving = !movement_owns_input(actor) && stick(actor);" in ground
    assert "bool moving = !menu_owns_input() && stick(actor);" not in ground
    assert "if (held & PAD_L) return true;" in ground
    assert "return (buttons & (HUNTER_X | HUNTER_A)) != 0;" in ground
    assert "uint16_t aim = limited_direction(ground.leap_start, ground.turn_target, TURN_20_DEGREES);" in ground
    assert "uint16_t aim = limited_direction(ground.leap_start, ground.turn_target, TURN_30_DEGREES);" not in ground
    assert "TURN_15_DEGREES" not in ground
    assert "SWEEP_CHORD_GRACE_FRAMES = 4," in ground
    assert "static uint16_t sweep_chord_pending;" in ground
    assert "sweep chord grace: paired first=0x%x" in ground
    assert "sweep chord grace: over held face=0x%x" in ground
    assert "sweep chord grace: pending face=0x%x" in ground
    assert "!(FIELD(Word, actor, AIR_STATE) & 0x400) &&" in ground
    assert "(state == 16 && ground_active(actor)));" in ground
    assert "early sweep chord -> immediate CHARGE: move=%u frame=%.1f open=%u" in ground
    assert "if (!menu && input == INPUT_SWEEP && (move == MID || move == HIGH) &&" in ground
    assert "early human cart chord -> immediate: move=%u frame=%.1f open=%u" in ground
    assert 'try_human_cart_chord(actor, input, "early attack", frame)' in ground
    assert "(move == BASH || move == LEAP) &&" in ground
    assert "guard dash follow-up human cart chord -> immediate: move=%u frame=%.1f open=%u input=%u" in ground
    assert 'try_human_cart_chord(actor, input, "guard dash follow-up", frame)' in ground
    assert "static bool chord_single_face_hide;" in ground
    assert "chord_single_face_hide && guard_chord_pending" in ground
    assert "chord_single_face_hide && !had_guard_pending && !guard_chord_pending" in ground
    assert "chord_single_face_hide && sweep_chord_pending" in ground
    assert "chord_single_face_hide && !had_sweep_pending && !sweep_chord_pending" in ground
    assert "chord_single_face_hide = true;" not in ground
    assert "whiff precise guard re-press -> JUST: frame=%.1f open=%.1f" in ground
    assert "guard re-press -> whiff precise guard: action=%u motion=0x%x" in ground
    assert "whiff guard handoff re-press -> JUST: frame=%.1f" in ground
    assert "whiff guard re-press during guard -> JUST: action=%u motion=0x%x" in ground
    assert "static Word whiff_reguard_actor;" in ground
    assert "static float whiff_reguard_ttl;" in ground
    assert "static const float WHIFF_REGUARD_GRACE_FRAMES = 30.f;" in ground
    assert "whiff_reguard_ttl -= FIELD(float, actor, 28);" in ground
    assert "whiff_reguard_actor == actor && whiff_reguard_ttl > 0.f)" in ground
    assert "whiff_reguard_actor = actor;" in ground
    assert "frame >= (float)GUARD_HOLD_FRAME && frame < (float)whiff_open" in ground
    assert "successful precise guard -> JUST_HIT: frame=%.1f" in ground
    assert "unsigned whiff_open = whiff_end - whiff_end / JUST_WHIFF_REGUARD_DIVISOR;" in ground
    assert "static unsigned native_motion_total(Word actor)" in ground
    assert "unsigned bank_index = motion >> 8;" in ground
    assert "unsigned slot = motion & 0xff;" in ground
    assert "Word object = FIELD(Word, actor, 0xf04 + 4 * bank_index);" in ground
    assert "if (!object || FIELD(Word, object, 0) != base + LMT_VTABLE) return 0;" in ground
    assert "if (!bank || FIELD(Word, bank, 0) != 0x00544d4c) return 0;" in ground
    assert "if (FIELD(uint16_t, bank, 6) <= slot) return 0;" in ground
    assert "absolute art -> draw attack: action=%u motion=0x%x frame=%.1f total=%u open=%u" in ground
    assert "absolute_group == 0x4000 && absolute_art(absolute_action)" in ground
    assert "unsigned absolute_open = absolute_art_cancel_open(absolute_total);" in ground
    assert "(absolute_total + 2) / 3 : 26;" not in ground
    assert "if (preview_actor(actor) && group == 2 && action == 1 &&" in ground
    assert "absolute_draw_actor == actor && !menu_owns_input()) {" in ground
    assert "if (art_group == 0x4000 && absolute_art(art_action)) {" in ground
    assert "static void update_absolute_art_draw(Word actor)" in ground
    assert "static void update_absolute_art_guard(Word actor)" in ground
    assert "static uint16_t absolute_art_aim(Word actor, uint16_t stored)" in ground
    assert "absolute art draw aim: dir=%u stick=%u" in ground
    assert "absolute art draw guard ZR buffered: action=%u motion=0x%x frame=%.1f" in ground
    assert "absolute art -> draw guard: action=%u motion=0x%x frame=%.1f total=%u open=%u dir=%u precise=%u" in ground
    assert "native_action(actor, 32, 7, 0);" in ground
    assert "static void update_backstep_air(Word actor)" in ground
    assert "backstep per-frame no floor -> natural fall: move=%u frame=%.1f y=%.1f floor=%.1f drop=%.1f" in ground
    assert "static bool probe_downslope_ahead(Word actor, uint16_t direction, float *drop," in ground
    assert "static bool probe_floor_drop_near(Word actor, float *drop)" in ground
    assert "backstep downslope ahead -> natural fall: move=%u frame=%.1f y=%.1f drop=%.1f dist=%.1f" in ground
    assert "bool downslope = near && current_drop > 10.f &&" in ground
    assert "slope_drop > 30.f && slope_distance <= 96.f;" in ground
    assert "static void backstep_edge_nudge(Word actor, enum Move move, float frame, float offset)" in ground
    assert "backstep edge nudge: move=%u frame=%.1f offset=%.1f x=%.1f z=%.1f" in ground
    assert "static const float BACKSTEP_EDGE_NUDGE_FIXED = 24.f;" in ground
    assert "if (slope_distance <= BACKSTEP_EDGE_NUDGE_LIMIT)" in ground
    assert "nudge = slope_distance + BACKSTEP_EDGE_NUDGE_MARGIN;" in ground
    assert "backstep_edge_nudge(actor, ground.move, frame, nudge);" in ground
    assert "backstep_edge_nudge(actor, move, frame, BACKSTEP_EDGE_NUDGE_FIXED);" in ground
    assert "high cliff ahead -> action38: move=%u dir=%u drop=%.1f dist=%.1f frame=%.1f y=%.1f" in ground
    assert "if (ground.move == HOP_F && FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&" in ground
    assert "2.0.229: the same high-cliff handoff for scroll-swap evades" in ground
    assert "if (is_swap_evade(ground.move) && FIELD(uint16_t, actor, ACTION_GROUP) == 16 &&" in ground
    assert "uint16_t nominal_direction = swap_evade_move_heading(" in ground
    assert "uint16_t cliff_direction = nominal_direction;" in ground
    assert "ATTACK_CHORD_GRACE_FRAMES = 6," in ground
    assert "ATTACK_CHORD_GRACE_FRAMES : GUARD_CHORD_GRACE_FRAMES;" in ground
    assert "bool attack_chord_move = ground.move == MID || ground.move == HIGH ||" in ground
    assert "attack chord grace: pending face=0x%x move=%u frame=%.1f" in ground
    assert "static Word absolute_draw_actor;" in ground
    assert "static Word absolute_guard_actor;" in ground
    assert "static uint16_t absolute_draw_heading;" in ground
    assert "static uint16_t absolute_guard_heading;" in ground
    assert "static Word absolute_invuln_actor;" in ground
    assert "if (((restore_held | restore_pressed) & HUNTER_X) &&" in ground
    assert "!(restore_held & (HUNTER_ZL | HUNTER_L)))" in ground
    assert "if (just_combo_ttl && just_combo_actor == actor) {" in ground
    assert "absolute_draw_actor == actor ||" in ground
    assert "if (absolute_invuln_actor != actor) {" in ground
    assert "grant_invulnerability(actor, (float)absolute_total);" in ground
    assert "absolute art invulnerability: action=%u frames=%u" in ground
    assert "absolute art draw X buffered: action=%u motion=0x%x frame=%.1f" in ground
    assert "native_action(actor, 32, 2, 0);" in ground
    assert "guard release start now: action=%u motion=0x%x" in ground
    assert "guard release skip static: motion=0x%x frame=%.1f total=%u" in ground
    assert "FIELD(float, actor, MOTION_FRAME) = (float)guard_total - 1.f;" in ground
    assert "!(held & (HUNTER_X | HUNTER_A)) && action <= 2 &&" in ground
    assert "static Word begin_guard_combo(Word actor)" in ground
    assert "if (ground_active(actor) && ground.move != JUST) {" in ground
    assert "if (just_combo_actor == actor && just_combo_ttl) {" in ground
    assert "static bool just_combo_hop_tail;" in ground
    assert "static bool hop_free_tail(Word actor, enum Move move)" in ground
    assert "just_combo_hop_tail = hop_free_tail(actor, ground.move);" in ground
    assert "just_combo_hop_tail = ground_active(actor) && hop_free_tail(actor, ground.move);" in ground
    assert "if (just_combo_hop_tail) {" in ground
    assert "hop tail->JUST guard dash -> free direction: heading=%u stick=%u move=%u" in ground
    assert "advance_move(actor, relative_direction(combo_heading, heading), 0);" in ground
    assert "JUST combo follow guard dash: heading=%u stick=%u move=%u" in ground
    assert "begin_guard_combo(actor);" in ground
    assert "if (input == INPUT_COUNTER) return INPUT_HIGH;" not in ground
    assert "if (input == INPUT_COUNTER) {\n        advance_move(actor, COUNTER, 0);" in ground
    assert "charge guard cancel: action=%u motion=0x%x frame=%.1f" in ground
    assert "if (!menu_owns_input() && (slot == 101 || slot == 102)) {" in ground
    assert "finisher inherits the dash's current facing" in ground
    assert "left stick direction at this press chooses the facing" not in ground
    assert "frame >= (input == INPUT_HIGH ? 32.f : 42.f)" not in ground
    assert "if (actor != finishing_actor || frame < 32.f) queued = WAIT;" not in ground
    assert "bool starting = actor != finishing_actor || frame < finishing_frame;" in ground
    assert "charge finish queued: input=%u frame=%.1f" in ground
    assert "charge finish follow: input=%u frame=%.1f" in ground
    assert "if (frame >= (float)CHARGE_FINISH_INPUT_FRAME &&" in ground
    assert "if (frame >= (float)CHARGE_FINISH_FOLLOW_FRAME && queued != WAIT)" in ground
    assert "finishing_started" not in ground
    assert "if (FIELD(uint8_t, actor, 7)) return begin_move(actor, RUN_DOUBLE, 0, 12);" not in ground
    assert "MHGU Guild Style's dash finisher is a single thrust" in ground
    assert "charge_finish_main" in ground
    assert "charge_finish_recovery" in ground
    assert "group == 1 && action == 56 && motion == 0x501" in ground
    assert "charge finish recovery follow: input=%u frame=%.1f" in ground
    assert "charge finish human cart native path blocked: input=%u frame=%.1f" in ground
    assert "charge finish human cart guard path blocked: input=%u action=%u" in ground
    assert "static bool follow_attack_input(enum Input input)" in ground
    assert "if (follow_attack_input(input)) {" in ground
    assert "static bool charge_finish_follow_input(enum Input input)" in ground
    assert "return follow_attack_input(input) || input == INPUT_GUARD;" in ground
    assert ground.count("charge_finish_follow_input(input)") == 2
    assert "case INPUT_HIGH: case INPUT_MID: case INPUT_COUNTER: case INPUT_STEP:" in ground
    assert "case INPUT_TACKLE: case INPUT_GUARD_POKE: case INPUT_EVADE: case INPUT_SWEEP:" in ground
    assert "case INPUT_DASH: case INPUT_SHIELD_RUN:" in ground
    assert "static bool charge_finish_art(Word actor, bool recovery)" in ground
    assert "if (menu_owns_input() || book_switch_pending) return false;" in ground
    assert "if (!(FIELD(uint16_t, actor, BUTTONS_HELD) & HUNTER_ZL)) return false;" in ground
    assert "unsigned slot = pressed_art(actor);" in ground
    assert "charge finish art start: phase=%s state=%u action=%u motion=0x%x frame=%.1f slot=%u id=%u" in ground
    assert "charge finish art not started: phase=%s state=%u action=%u motion=0x%x frame=%.1f slot=%u id=%u" in ground
    assert "charge_finish_art(actor, false)" in ground
    assert "charge_finish_art(actor, true)" in ground
    assert "2.0.62 custom extension (MHGU does not allow this)" in ground
    assert "static bool charge_finish_main(Word actor);" in ground
    assert "static bool charge_finish_recovery(Word actor);" in ground
    assert "bool finisher_follow = false;" in ground
    assert "if (finisher_frame < (float)CHARGE_FINISH_FOLLOW_FRAME) return false;" in ground
    assert "} else if (charge_finish_recovery(actor)) {" in ground
    assert "charge finish swap follow: state=%u action=%u motion=0x%x frame=%.1f" in ground
    assert "if (arts_ready && group == 16 && (param & 0x40)) {" in ground
    assert "if (move == TURN_END) return false;" not in ground
    assert "2.0.64 custom extension (MHGU does not allow this)" in ground
    assert "aerial finisher human cart follow: move=%u frame=%.1f input=%u" in ground
    assert "turn sweep human cart follow: move=%u frame=%.1f input=%u" in ground
    assert "finisher_watch_ttl = 120;" in ground
    assert "(action == 0x60 || action == 0x5f || action == LANCE_DASH_ACTION ||" in ground
    assert "(thrust_request && (held & guard) && input_remap_applied &&" in ground
    assert "book_shield_charge[active_book]))" in ground
    assert "steer_charge_thrust(actor);" in ground
    assert "guard chord dash buffered: state=32 action=%u req_action=%u" in ground
    assert "guard chord dash start: state=32 action=%u" in ground
    assert "charge_chord_ttl = 12;" in ground
    assert "trace: state=%u action=%u motion=0x%x frame=%.1f landed=%u physics=%u air=0x%x held=0x%x pressed=0x%x stick=%u" in ground
    assert "jump thrust aim: heading=%u action=0x56" in ground
    assert "guard dash jump thrust aim: heading=%u" in ground
    assert "air action request: group=%u action=%u motion=0x%x" in ground
    assert "ZR+X+A queued: state=%u action=%u motion=0x%x frameBits=0x%x" in ground
    assert "swap buffered shield run frame=%u" in ground
    assert "swap follow shield run frame=%u" in ground
    assert "action hook: state=%u action=%u req_group=%u req_action=%u" in ground
    assert "guard hook: state=%u action=%u held=0x%x" in ground
    assert "else if (directed && (held & HUNTER_ZR)" in ground
    assert "if (!(held & guard) && frame <= 43.f) ground.buffered = INPUT_HIGH;" not in ground
    assert "enum Move thrust = cancel ? COUNTER_WEAK : COUNTER_THRUST;" in ground
    assert "counter release -> %s: frame=%.1f" in ground
    assert "if (move == POWER_END && input == INPUT_HIGH)" in ground
    assert "if (move == POWER_END && input == INPUT_MID)" in ground
    assert "if (move == POWER_END && input == INPUT_MID && !book_shield_tackle[active_book])" not in ground
    assert "power guard release X -> normal thrust (shield tackle book)" not in ground
    assert "power guard release X -> leaping thrust (guard dash book)" not in ground
    assert "power guard release X -> leaping thrust" in ground
    assert "guard ZR+X: book=%s tackle=1 -> shield tackle" in ground
    assert "guard ZR+X: book=%s tackle=%u directed=%u -> %s" in ground
    assert "if (book_shield_tackle[active_book] && directed) {" in ground
    assert "return directed ? INPUT_STEP : INPUT_GUARD_POKE;" in ground
    assert "if (move == TACKLE && input == INPUT_TACKLE) input = INPUT_MID;" in ground
    assert "With the precise-guard switch skill selected, guard cancels use" in ground
    assert "if (book_precise_guard[active_book] &&" in ground
    assert "!(move >= DASH_F && move <= DASH_B) && move != TACKLE) {" in ground
    assert "if (guard_return_actor == actor &&" in ground
    assert "return native_action(actor, 32, 1, 0);" in ground
    assert "guard return: stay hold (precise guard suppressed)" in ground
    assert "whiff precise guard -> guard walk early: frame=%.1f" in ground
    assert "if ((held & guard) && stick(actor) && frame >= (float)GUARD_HOLD_FRAME) {" in ground
    assert "start = 28;" in ground
    assert "start = 20;\n            prior = 2;" not in ground
    assert "if (input == INPUT_GUARD_POKE) {\n            /* 2.0.135: no extra hold." in ground
    assert "start = 0;\n            prior = 0;" in ground
    assert "start = 24;\n            prior = 16;" not in ground
    assert "start = 30;\n            prior = 22;" not in ground
    assert "start = 16;\n            prior = 16;" not in ground
    assert "2.0.136: the full 32-frame guard poke plays" in ground
    assert "start = 18;\n            prior = 0;" in ground
    assert "if (!buffering) return false;" in ground
    assert "guard poke chain carried: frame=%.1f" in ground
    assert "keep == INPUT_GUARD_POKE" in ground
    assert "hop guard chord fed: move=%u frame=%.1f" in ground
    assert "guard_chord_pending == HUNTER_X" in ground
    assert "if (input == INPUT_GUARD_POKE) {\n            advance_move(actor, GUARD_POKE, 0);" not in ground
    assert "if (move == JUST) {" in ground
    assert "From free state (precise guard entry), ZR+X with the stick" in ground
    assert "start_free_guard_dash(actor, heading);" in ground
    assert "if (FIELD(uint16_t, actor, ACTION_GROUP) != 16) {" in ground
    assert "guard_return_ttl = 250;" in ground
    assert "if (start) return frame >= (float)start - (buffering ? prior : 0);" in ground
    assert "else if (input == INPUT_GUARD && guard_cancel_frame(move)) {" in ground
    assert "sweep charge full FX" in ground
    assert "SWEEP_THIRD_CHARGE = SWEEP_FULL_CHARGE / 3," in ground
    assert "SWEEP_TWO_THIRDS_CHARGE = (SWEEP_FULL_CHARGE * 2) / 3," in ground
    assert "static void sweep_charge_cue(Word actor, unsigned stage, float frame, bool menu)" in ground
    assert "sweep charge one third: frame=%.1f" in ground
    assert "sweep charge two thirds: frame=%.1f" in ground
    assert "sweep charge one third FX" in ground
    assert "sweep charge two thirds FX" in ground
    assert "uint8_t sweep_charge_stage;" in ground
    assert "while (ground.sweep_charge_stage < sweep_stage) {" in ground
    assert "ground.sweep_charge_stage = 0;" in ground
    assert "guard cancel -> native guard hold: move=%u frame=%.1f" in ground
    assert "Holding ZR through Shield Tackle cancels to guard at F52." in ground
    assert "power guard human cart: move=%u frame=%.1f input=%u" in ground
    assert "bool power_cart = power_input == INPUT_SHIELD_RUN || power_input == INPUT_DASH;" in ground
    assert "static Word power_pivot_actor;" in ground
    assert "static float power_pivot_elapsed;" in ground
    assert "pivot && motion_ended(actor, frame, motion->end)" not in ground
    assert "power_pivot_elapsed += FIELD(float, actor, 28);" in ground
    assert "power_pivot_actor = actor;" in ground
    assert "static bool is_windproof_tremorproof_art(enum Move move)" in ground
    assert "static bool is_art_armor_move(enum Move move)" not in ground
    assert ground.count("if (move >= SKY_START && move <= SKY_LAND) return true;") == 1
    assert ground.count("if (move >= PULL_LEFT && move <= PULL_LATE_BACK) return true;") == 1
    assert "if (move >= SKY_START && move <= SKY_LAND) return true;" in ground
    assert "if (move == SPIRAL || move == SPIRAL_SECOND || move == SPIRAL_FINISH)" in ground
    assert "if (move >= PULL_LEFT && move <= PULL_LATE_BACK) return true;" in ground
    assert "move == CHARGE || move == SWEEP || is_art_armor_move(move)" not in ground
    assert "if (is_art_armor_move(move))" not in ground
    assert "if (move == CHARGE || move == SWEEP) FIELD(Word, actor, ACTION_FLAGS) |= ARMOR_FLAG;" in ground
    assert "bool guarding = motion->guard_end == 255 || frame < motion->guard_end;" in ground
    assert "art fire/stomp immunity: move=%u blocked group=0x%x action=0x%x physics=%u" not in ground
    assert "group == 0x40u && (action == 0x21u || action == 0x24u) &&" not in ground
    assert "group 0x40 act 0x21/0x24 is a generic ground launch" in ground
    assert "art fire-source immunity: move=%u blocked group=0x%x action=0x%x n3214=0x%x n3216=0x%x" in ground
    assert "FIELD(uint16_t, actor, 0x3214) == 0x50u &&" in ground
    assert "FIELD(uint8_t, actor, 0x3216) == 0x1u) {" in ground
    assert "if (is_full_guard_art(move) ||" not in ground
    assert "art full guard contact: move=%u kind=%u frame=%.1f" not in ground
    assert "static bool is_wind_or_tremor_reaction(unsigned group, unsigned action)" in ground
    assert "case 0x02: case 0x03:" in ground
    assert "case 0x10: case 0x11: case 0x12:" in ground
    assert "case 0x13: case 0x14:" in ground
    assert "is_windproof_tremorproof_art(ground.move)) {" in ground
    assert "is_wind_or_tremor_reaction(group, action)) {" in ground
    assert "art wind/tremor immunity: move=%u blocked group=0x%x action=0x%x" in ground
    assert "art other group0x40 reaction allowed: move=%u action=0x%x" in ground
    assert "2.0.224: Rise POWER_LEFT/RIGHT ends with Root rotated +45" in ground
    assert "if (!begin_move_at(actor, POWER_LOOP, 0, 0, 0.f)) {" in ground
    assert "sweep charge full" in ground
    assert "forge_log(1, \"[rise-lance] sweep charge full: frame=%.1f\", frame);" in ground
    assert "POSE(JUST,           30, 15, GUARD_OPENING)" in ground
    assert "GUARD_OPENING = 32 * 2 / 3, GUARD_EARLY_CANCEL_FRAME = 16," in ground
    assert "GUARD_OPENING = 16" not in ground
    assert "if (frame < GUARD_EARLY_CANCEL_FRAME) {" in ground
    assert "if (input != WAIT && input != INPUT_GUARD) {" in ground
    assert "if (move == TACKLE && input == INPUT_GUARD_POKE) input = INPUT_MID;" in ground
    assert "native guard dash request (neutral) -> guard poke (tackle book)" in ground
    assert "2.0.175: only an explicit neutral guard+X press" in ground
    assert "if (input == INPUT_GUARD_POKE) {" in ground
    assert "advance_move(actor, LEAP, 1);" in ground
    assert "power guard ZR+X -> shield tackle" not in ground
    assert "bool tackle = input_remap_applied && book_shield_tackle[active_book] &&" not in ground
    assert "remember_input(actor, INPUT_TACKLE);" not in ground
    assert "enum Move next = ground.buffered == INPUT_MID ? LEAP : COUNTER_THRUST;" in ground
    assert "ground.buffered == INPUT_TACKLE ? TACKLE : COUNTER_THRUST;" not in ground
    assert "advance_move(actor, next, 1);" in ground
    assert "advance_move(actor, POWER_END, 0);" in ground
    assert "case POWER_END:" in ground
    assert "if (book_precise_guard[active_book] && begin_move(actor, JUST, 0, 6)) return 0;" in ground
    assert "if (input_remap_applied && !book_shield_charge[active_book]) return INPUT_DASH;" in ground
    assert "return INPUT_TACKLE;" in ground
    assert "native guard dash request -> shield tackle (tackle book)" in ground
    assert "if (move == DASH_F && input_remap_applied && book_shield_tackle[active_book])" in ground
    assert "native MID request with ZR+X -> shield tackle (tackle book)" in ground
    assert "native MID request with ZR+X -> guard dash (leap book)" in ground
    assert "native art request: req_action=%u selection=%u pressed_slot=%u book=%s id=%u idx=%u points=%u required=%u" in ground
    assert "native art action overridden by current book art: requested=%u expected=%u slot=%u id=%u" in ground
    assert "unsigned slot = pressed_slot < 2 ? pressed_slot : selection_slot;" in ground
    assert "scroll art sync: book=%s slot0=%u slot1=%u" in ground
    assert "scroll art sync: book=%s slot0=%u slot1=%u points0=%u points1=%u required0=%u required1=%u" in ground
    assert "scroll art sync: book=%s slot0=%u slot1=%u points0=%u points1=%u required0=%u required1=%u cap=%u stored0=%u stored1=%u" in ground
    assert "art_charge_stored[slot] = 0;" in ground
    assert "FIELD(uint16_t, actor, ART_POINTS + 2*slot) = 0;" in ground
    assert "POSE(SPIRAL,         113, 30, 30)" in ground
    assert "POSE(SPIRAL_SECOND,   86, 30,  0)" in ground
    assert "POSE(SPIRAL_SECOND,   86, 30, 58)" not in ground
    assert "{{SPIRAL_SECOND_LUNGE, 62, 8, 80, 100}}" in ground
    assert "POSE(SPIRAL_SECOND,   86, 30, 30)" not in ground
    assert "if ((move == SPIRAL || move == SPIRAL_SECOND) &&" not in ground
    assert "if (move == SPIRAL &&\n        FIELD(float, actor, MOTION_FRAME) < ground_motions[move].guard_end) {" in ground
    assert "FIELD(float, actor, MOTION_FRAME) < ground_motions[move].guard_end)" in ground
    assert "POSE(LEAP,           52, 30,  0)" in ground
    assert "POSE(SKY_START,       40,  0,  0)" in ground
    assert "POSE(SKY_UP,          20,  0,  0)" in ground
    assert "POSE(SKY_DOWN,        17,  0,  0)" in ground
    assert "POSE(SKY_LAND,        68, 30,  0)" in ground
    assert "POSE(SKY_LAND,        51, 30,  0)" not in ground
    assert "POSE(SPIRAL,          98, 30, 30)" not in ground
    assert "POSE(SPIRAL_SECOND,   62, 30,  0)" not in ground
    assert "POSE(LEAP,           48, 30,  0)" not in ground
    assert "POSE(SKY_LAND,        10, 30,  0)" not in ground
    assert "POSE(SKY_UP,          44,  0,  0)" not in ground
    assert "POSE(SKY_DOWN,        14,  0,  0)" not in ground
    assert "POSE(SKY_LAND,        72, 30,  0)" not in ground
    assert "POSE(SPIRAL,         120, 20, 30)" not in ground
    assert "POSE(SPIRAL_SECOND,   98, 20,  0)" not in ground
    assert "POSE(LEAP,           54, 20,  0)" not in ground
    assert "POSE(SKY_LAND,       104, 20,  0)" not in ground
    assert "start = motion->follow;\n        prior = 30;" not in ground
    assert "start = motion->end;\n        prior = 30;" in ground
    assert "start = motion->end;\n        prior = 20;" not in ground
    assert "if (input == INPUT_EVADE) start = 100;" not in ground
    assert "if (move >= SKY_START && move <= SKY_DOWN) return buffering;" in ground
    assert "case SKY_START: case SKY_UP: case SKY_DOWN:\n        return false;" in ground
    assert "if (move >= SKY_START && move <= SKY_DOWN)\n        return (unsigned)motion->end + 1u;" in ground
    assert "if (move == SKY_LAND)\n        return motion->follow;" in ground
    assert "enum Input keep = ground.buffered;" in ground
    assert "if (keep != WAIT && ground_active(actor) && ground.move == next) {" in ground
    assert "ground.buffered = keep;" in ground
    assert "ground.direction = keep_direction;" in ground
    assert "ground.directed = keep_directed;" in ground
    assert "native art request cancelled: no current art (slot=%u req_action=%u selection=%u)" in ground
    assert "if (id == 0 || (idx == 3 && !absolute_art(id))) {" in ground
    assert "if (absolute_art(id)) {" in ground
    assert "if (idx == 3) return 0;" not in ground
    assert "FIELD(Word, actor, ART_SELECTION) = ART_NO_SELECTION;" in ground
    assert "bool native_mid_guard_dash = false;" in ground
    assert "step = dash_direction(actor, aim);" in ground
    assert "ground.direction = aim;" in ground
    assert "native_mid_guard_dash = true;" in ground
    assert "!native_mid_guard_dash) face(actor, input_direction(actor));" in ground
    assert "power guard input: book=%s tackle=%u -> buffered=%u" in ground
    assert "power guard input before F26 ignored: button=0x%x" in ground
    assert "power guard follow: book=%s tackle=%u buffered=%u -> move=%u" in ground
    assert "power guard stamina drain start: stamina=%.1f" in ground
    assert "float power_cap = power_guard_drain_cap;" in ground
    assert "if (power_stamina < power_cap) power_cap = power_stamina;" in ground
    assert "power_cap -= 3.f * power_step;" in ground
    assert "power_cap -= 1.f * power_step;" not in ground
    assert "power_cap -= .35f * power_step;" not in ground
    assert "power guard stamina drain: frame=%.1f stamina=%.1f" in ground
    assert "FIELD(float, actor, STAMINA) = power_cap;" in ground
    assert "power guard stamina exhausted -> POWER_END: stamina=%.1f" in ground
    assert "stamina(actor, -.35f * FIELD(float, actor, 28));" not in ground
    assert "static void stamina_instant(Word actor, float amount)" in ground
    assert "((SpendStamina)(uintptr_t)(base + 0x2a3e50))(actor, 1, amount);" in ground
    assert "stamina(actor, -12.5f);" not in ground
    assert "stamina_instant(actor, -160.f);" in ground
    assert "stamina_instant(actor, -80.f);" not in ground
    assert "SHIELD_RUN_STAMINA_PER_FRAME = 2," in ground
    assert "The user measured it at about half the native" in ground
    assert "float swap_evade_hist_x[4], swap_evade_hist_z[4];" in ground
    assert "static uint16_t heading_from_vector(float dx, float dz)" in ground
    assert "static void update_swap_evade_direction(Word actor)" in ground
    assert "if (is_swap_evade(move)) update_swap_evade_direction(actor);" in ground
    assert "ground.swap_evade_dir_live" in ground
    assert "swap evade cliff aim: move=%u start=%u nominal=%u actual=%u live=%u dx=%.1f dz=%.1f" in ground
    assert "cliff_direction = heading_from_vector(" in ground
    assert "2.0.234: diagnostic only." in ground
    assert "native absolute art outside current book: action=%u param=0x%x book=%s slot0=%u slot1=%u raw0=%u raw1=%u selection=%u" in ground
    assert "native absolute art mismatch -> current book art" not in ground
    assert "native absolute art blocked:" not in ground
    assert "native absolute art source:" not in ground
    assert "GUARD_STAMINA_FREE_FRAMES = 24," in ground
    assert "static Word guard_stamina_actor;" in ground
    assert "static float guard_stamina_floor;" in ground
    assert "static uint8_t guard_stamina_ttl;" in ground
    assert "static Word guard_cost_actor;" in ground
    assert "static float guard_cost_last;" in ground
    assert "static uint8_t guard_cost_ttl;" in ground
    assert "2.0.235: successful guard-dash blocks and successful precise guards should" in ground
    assert "static Word lance_guard_contact_raw(Word actor, Word kind, Word hit, Word damage," in ground
    assert "static Word lance_guard_contact_without_stamina(Word actor, Word kind, Word hit," in ground
    guard_stamina_free = ground.split("static Word lance_guard_contact_without_stamina")[1].split("static Word lance_contact")[0]
    assert "float before = FIELD(float, actor, STAMINA);" in guard_stamina_free
    assert "float after = FIELD(float, actor, STAMINA);" in guard_stamina_free
    assert "if (after < before)\n        FIELD(float, actor, STAMINA) = before;" in guard_stamina_free
    assert "? lance_guard_contact_raw(actor, kind, hit, damage, true)" in guard_stamina_free
    assert "guard_cost_actor = 0;" in guard_stamina_free
    assert "guard_stamina_ttl = GUARD_STAMINA_FREE_FRAMES;" in guard_stamina_free
    assert "successful guard keeps stamina: move=%u precise=%u kind=%u before=%.1f after=%.1f kept=%.1f" in guard_stamina_free
    guard_contact = ground.split("static Word lance_guard_contact(Word actor, Word kind, Word hit, Word damage)")[1].split("static Word lance_guard_contact_without_stamina")[0]
    assert "FIELD(float, actor, STAMINA) = before - spent / 3.f;" in guard_contact
    assert "guard stamina cost 1/3: before=%.1f native=%.1f now=%.1f" in guard_contact
    assert "guard_cost_last = after;" in guard_contact
    assert "guard_cost_ttl = GUARD_STAMINA_FREE_FRAMES;" in guard_contact
    assert "if (actor && landed(actor) &&" in ground
    assert "(FIELD(Word, actor, ACTION_FLAGS) & GUARD_FLAG))" in ground
    assert "return lance_guard_contact(actor, kind, hit, damage);" in ground
    assert "Word result = lance_guard_contact_without_stamina(actor, 0, hit, damage,\n                                                           move, true, false);" in ground
    assert "return lance_guard_contact_without_stamina(actor, kind, hit, damage,\n                                                    move, false, true);" in ground
    assert "2.0.235 changed the Absolute Evasion follow-up from the first third to the" in ground
    assert "static unsigned absolute_art_cancel_open(unsigned total)" in ground
    assert "return total > 2 ? (total + 1) / 2 : 40;" in ground
    assert "return total > 2 ? (total * 2) / 3 : 52;" not in ground
    assert "return total > 2 ? (total * 2) / 3 : 26;" not in ground
    assert ground.count("unsigned open = absolute_art_cancel_open(total);") == 2
    assert "unsigned art_open = absolute_art_cancel_open(art_total);" in ground
    assert "unsigned absolute_open = absolute_art_cancel_open(absolute_total);" in ground
    assert "return total > 2 ? (total + 2) / 3 : 26;" not in ground
    assert "(art_total + 2) / 3" not in ground
    assert "(absolute_total + 2) / 3" not in ground
    assert "2.0.235: Skyward Thrust was the one ported art that ignored the" in ground
    assert "uint16_t spiral_to, sky_to;" in ground
    assert "bool spiral_lock_logged;" in ground
    assert "bool spiral_dir_armed;" not in ground
    assert "ground.spiral_lock_logged = false;" in ground
    assert "ground.spiral_dir_armed = !stick(actor);" not in ground
    assert "bool sky_lock_logged;" in ground
    assert "ground.sky_lock_logged = false;" in ground
    assert "spiral aim locked: direction=%u heading=%u stick=%u" in ground
    assert "ground.spiral_to = input_direction(actor);" not in ground
    assert "spiral steering ignored: locked=%u stick=%u frame=%.1f" in ground
    assert "if ((early || late) && !menu && stick(actor)) {" not in ground
    assert "if ((early || late) && !forge_graphics_isMenuOpen() && stick(actor)) {" in ground
    assert "if (!(early && dir == DASH_F)) {" in ground
    assert "Keep holding forward and it will be accepted in the late window" in ground
    assert "if (early && dir == DASH_F) {" not in ground
    assert "static bool art_uses_recorded_direction(unsigned id)" in ground
    assert "return id == ART_SPIRAL || id == ART_SKYWARD;" in ground
    assert "if (!art_uses_recorded_direction(equipped_art(art_slot)) && stick(actor))" in ground
    assert "if (!art_uses_recorded_direction(equipped_art(slot)) && stick(actor))" in ground
    assert "bool keep_recorded_aim = ground.art_slot < 2 &&\n" \
           "                        art_uses_recorded_direction(equipped_art(ground.art_slot));" in ground
    assert "ground.sky_to = direction;" in ground
    assert "if (move == SPIRAL_SECOND && input == INPUT_MID) {" in ground
    assert ground.count("if (begin_move_at(actor, SPIRAL_SECOND, 1, 12, 28.f)) face(actor, to);") == 1
    assert "advance_move(actor, SPIRAL_SECOND, 1);" not in ground
    assert "if (begin_move_at(actor, SPIRAL_SECOND, 1, 12, 0.f)) face(actor, to);" not in ground
    assert "late ? 28.f : 27.f" not in ground
    assert "finish_heading = limited_direction(current_heading, heading," in ground
    assert "spiral finish entry turn limited: heading=%u target=%u applied=%d limit=%d" in ground
    assert "if (directed) face(actor, heading);" not in ground
    assert "skyward aim start: from=%u direction=%u heading=%u->%u stick=%u" in ground
    assert "2.0.235: allow continuous left-stick aim" not in ground
    assert "uint16_t target = input_direction(actor);" in ground
    assert "if (target != ground.sky_to) {" in ground
    assert "skyward steering ignored: locked=%u stick=%u frame=%.1f" in ground
    assert "skyward aim steer:" not in ground
    assert "ground.sky_to = target;" not in ground
    assert "face(actor, ground.sky_to);" in ground
    assert "float dash_stamina_spent;" in ground
    assert "float dash_recovery_prev;" in ground
    assert "bool dash_recovery_live;" in ground
    assert "static void halve_dash_recovery(Word actor)" in ground
    assert "current = previous + (current - previous) * .5f;" in ground
    assert "if (ground.dash_recovery_live) halve_dash_recovery(actor);" in ground
    assert "static bool is_grounded_flinch_or_sitdown_reaction(unsigned group, unsigned action)" in ground
    assert "static bool is_launch_reaction(unsigned group, unsigned action)" in ground
    assert "case 0x15: case 0x16:" in ground
    assert "case 0x04: case 0x05:" in ground
    assert "case 0x06: case 0x07:" in ground
    assert "case 0x08: case 0x8b:" in ground
    assert "case 0x19: case 0x24:" in ground
    assert "case 0x51:" in ground
    assert "art launch reaction allowed: move=%u action=0x%x physics=%u" in ground
    assert "art flinch/down immunity: move=%u blocked group=0x%x action=0x%x physics=%u" in ground
    assert "art other group0x40 reaction allowed: move=%u action=0x%x physics=%u" in ground
    reaction_fn = ground.split("static bool is_grounded_flinch_or_sitdown_reaction")[1].split("static bool is_launch_reaction")[0]
    assert "case 0x04" not in reaction_fn
    assert "case 0x05" not in reaction_fn
    assert "case 0x06" not in reaction_fn
    assert "case 0x07" not in reaction_fn
    assert "case 0x08" not in reaction_fn
    assert "case 0x19" not in reaction_fn
    assert "case 0x24" not in reaction_fn
    assert "case 0x51" not in reaction_fn
    assert "case 0x8b" not in reaction_fn
    launch_fn = ground.split("static bool is_launch_reaction")[1].split("2.0.248: Guild-style")[0]
    for action in ("0x04", "0x05", "0x06", "0x07", "0x08", "0x19", "0x24", "0x51", "0x8b"):
        assert f"case {action}" in launch_fn
    assert "case 0x15" not in launch_fn
    assert "case 0x16" not in launch_fn
    assert "ground.dash_recovery_prev = FIELD(float, actor, STAMINA);" in ground
    assert "ground.dash_recovery_live = true;" in ground
    assert "ground.dash_recovery_live = false;" in ground
    assert "ground.stamina_hold_live = true;" in ground
    hold_fn = ground.split("static void hold_move_stamina")[1].split("static void halve_dash_recovery")[0]
    assert "is_hop(ground.move)" in hold_fn
    assert "DASH_F" not in hold_fn
    assert "float shield_run_stamina_cap;" in ground
    assert "uint8_t shield_run_stamina_bucket;" in ground
    assert "bool shield_run_stamina_live;" in ground
    assert "2.0.230: remember a guard dash's exact stamina cost" in ground
    assert "float available_stamina = FIELD(float, actor, STAMINA);" in ground
    assert "if (move == SHIELD_RUN && from_dash && dash_refund > 0.f)" in ground
    assert "guard dash -> shield charge stamina refund" in ground
    assert "ground.dash_stamina_spent = dash_stamina_before > dash_stamina_after ?" in ground
    assert "if (move == SHIELD_RUN) stamina(actor, -5.f);" not in ground
    assert "shield charge stamina drain start: stamina=%.1f" in ground
    assert "shield charge stamina drain: frame=%.1f stamina=%.1f" in ground
    assert "shield charge stamina exhausted -> SHIELD_STOP: frame=%.1f" in ground
    assert "if (shield_stamina < shield_cap) shield_cap = shield_stamina;" in ground
    assert "shield_cap -= (float)SHIELD_RUN_STAMINA_PER_FRAME *" in ground
    assert "if (!ground.shield_run_stamina_live) {" in ground
    assert "hop stamina cost: move=%u before=%.1f after=%.1f" in ground
    assert "dash stamina cost: move=%u before=%.1f after=%.1f" in ground
    assert "2.0.226: the guard dash" in ground
    assert "float stamina_hold_cap;" in ground
    assert "bool stamina_hold_live;" in ground
    assert "static void hold_move_stamina(Word actor)" in ground
    assert "if (ground.stamina_hold_live) hold_move_stamina(actor);" in ground
    assert "ground.stamina_hold_cap = FIELD(float, actor, STAMINA);" in ground
    assert "ground.stamina_hold_live = true;" in ground
    assert "ground.stamina_hold_live = false;" in ground
    assert "if (current > ground.stamina_hold_cap)" in ground
    assert "hop_stamina_cap" not in ground
    assert "unsigned book_chord = HUNTER_ZL | HUNTER_X | HUNTER_A;" in ground
    assert "book_switch_pending = true;" in ground
    assert "active_book = book_switch_target & 1u;" in ground
    assert "static bool try_begin_scroll_swap" in ground
    assert "bool guard_stance = state == 32;" in ground
    assert "if (try_begin_scroll_swap(actor)) return 0;" in ground
    assert "static void update_swap" in ground
    assert "case SWAP_DRAWN:\n        start = 76; prior = 76;" in ground
    assert "case SWAP_SHEATHED:\n        start = 70; prior = 70;" in ground
    assert "case SWAP_EVADE_F: case SWAP_EVADE_R: case SWAP_EVADE_B: case SWAP_EVADE_L:\n        start = 66; prior = 66;" in ground
    assert "swap art buffered: move=%u frame=%.1f slot=%u" in ground
    assert "swap art start: move=%u frame=%.1f slot=%u" in ground
    assert "if (!swap_menu_owns_input() || (held & HUNTER_ZL)) {" in ground
    assert "if (begin_lance_art(actor, art_slot, art_direction)) {" in ground
    assert "swap evade idle motion: move=%u heading=%u blend=%u" in ground
    assert "unsigned idle_blend = final_heading != current_heading ?" in ground
    assert "bool swap_assets_ready(void)" in ground
    assert "if (!swap_assets_ready())" in ground
    assert "swap motions missing; replace rise_lance_preview.arc" in ground
    assert "if (is_swap_move(move)) FIELD(uint8_t, actor, HIT_ENABLE) = 0;" in ground
    assert "static bool swap_menu_owns_input" in ground
    assert "if (!preview_actor(actor) || !landed(actor) || swap_menu_owns_input()" in ground
    assert "static bool begin_swap_evade" in ground
    assert "if (move == SWAP_SHEATHED)" in ground
    swap_ids = (ROOT / "generated" / "swap_motion_ids.h").read_text(encoding="utf-8")
    assert "M_SWAP_DRAWN = 24, F_SWAP_DRAWN = 96" in swap_ids
    assert "M_SWAP_SHEATHED = 25, F_SWAP_SHEATHED = 128" in swap_ids
    assert "ground.buffered == INPUT_EVADE && frame >= 55.f" in ground
    assert "frame >= 60.f && (ground.buffered == INPUT_MID" in ground
    assert "frame >= 76.f && directed" in ground
    assert "is_swap_slot(slot)" in (ROOT / "weapon_mount.inc").read_text(encoding="utf-8")
    style = (ROOT / "style.c").read_text(encoding="utf-8")
    assert "riseLance Unbound build 2.0.287 loaded" in style
    assert "hit_damage_probe_update();" in style
    assert "native_guard_flag_maintain(bound_actor);" in style
    assert "static void native_guard_enable_flag(Word actor)" in ground
    assert "static void native_guard_flag_maintain(Word actor)" in ground
    assert "if (FIELD(uint16_t, actor, ACTION_GROUP) != 32) return;" in ground
    assert "if (action > 7) return;" in ground
    assert "if (!landed(actor)) return;" in ground
    assert "if (!landed(actor) || !in_carrier(actor)) return;\n    if (!(FIELD(Word, actor, ACTION_FLAGS) & GUARD_FLAG))\n        FIELD(Word, actor, ACTION_FLAGS) |= GUARD_FLAG;" not in ground
    assert "native guard active: action=%u motion=0x%x frame=%.1f flags=0x%x" in ground
    assert "native_guard_enable_flag(actor);" in ground
    assert "static Word native_guard_step_actor;" in ground
    assert "static bool native_guard_step_flag_owned;" in ground
    assert "static Word native_guard_step_grace_actor;" in ground
    assert "static uint8_t native_guard_step_grace;" in ground
    assert "static Word native_guard_step_follow_actor;" in ground
    assert "static enum Move native_guard_step_follow_kind;" in ground
    assert "native_guard_step_grace_actor = actor;" in ground
    assert "native_guard_step_grace = 24;" in ground
    assert "if (native_guard_step_grace && --native_guard_step_grace == 0)" in ground
    assert "static bool native_guard_step_recent(Word actor)" in ground
    assert "(native_guard_step_grace_actor == actor && native_guard_step_grace)" in ground
    assert "static bool native_guard_step_fresh_follow_press(void)" in ground
    assert "static bool native_guard_step_fresh_dash_press(void)" in ground
    assert "static bool native_guard_step_follow_update(Word actor)" in ground
    assert "static void native_guard_step_follow_clear(void)" in ground
    assert "native_guard_step_follow_ttl = 90;" in ground
    assert "native_guard_step_follow_buffer_ttl = 30;" in ground
    assert "bool follow_chain_active = native_guard_step_follow_actor &&" in ground
    assert "!follow_chain_active &&" in ground
    assert "bool chain_step = chain_active && native_guard_step_allowed(actor);" in ground
    assert "if (!chain_step && !chain_ended)" in ground
    assert "Capture is allowed during the airborne climb part of 1:134; execution" in ground
    assert "if (kind == DASH_F && input == INPUT_MID && chain_active)" not in ground
    assert "native_guard_step_follow_buffered != WAIT;" in ground
    assert "if (follow_buffered_attack)" in ground
    assert "bool follow_buffered_request =" in ground
    assert "if (follow_buffered_request ||" in ground
    assert "climb/step attack deferred by follow buffer: req=%u/%u current=%u/%u motion=0x%x input=%u raw_pressed=0x%x" in ground
    assert "if (native_guard_step_follow_update(actor)) return 0;\n    return native_group1(actor, b, c, d);" in ground
    assert "follow_action == 0)) ||" not in ground
    assert "(follow_group == 2 && follow_action == 0)" not in ground
    assert "static bool native_guard_step_ground_idle(Word actor, unsigned group," in ground
    assert "if ((group != 1 && group != 2) || action != 0)" in ground
    assert "float vz = FIELD(float, actor, VELOCITY + 8);" in ground
    assert "return vx * vx + vz * vz < 4.f;" in ground
    assert "native_guard_step_ground_idle(follow_actor, follow_group," in ground
    assert "native_guard_step_ground_idle(actor, group, action));" in ground
    assert "supported = input == INPUT_MID || !zr_held;" not in ground
    assert "supported = !zr_held;" not in ground
    assert "enum Input input = read_input(raw_input_held, raw_input_pressed," in ground
    assert "read_input(raw_input_held, raw_input_pressed," in ground
    assert "guard_button(), stick(actor));" in ground
    assert "if (kind == TACKLE && input == INPUT_TACKLE)" in ground
    assert "bool handled = follow_move(actor, input);" in ground
    assert "ground.move = kind;" in ground
    assert "native guard step follow: kind=%u input=%u move=follow current=%u/%u motion=0x%x frame=%.1f" in ground
    assert "#define HUMAN_CART_SPEED_MULTIPLIER 1.2f" in ground
    assert "static bool human_cart_speed_state(Word actor)" in ground
    assert "if (action != LANCE_DASH_ACTION && action != 47) return false;" in ground
    assert "return FIELD(uint16_t, actor, MOTION) == 0x566;" in ground
    assert "human cart speed boost: x%.2f action=%u motion=0x%x animation=unchanged" in ground
    assert "human cart move speed restore: action=%u motion=0x%x animation=unchanged" in ground
    assert "static void human_cart_motion_update(Word actor)" in ground
    assert "bool boost = human_cart_speed_state(actor);" in ground
    assert "before_x + dx * HUMAN_CART_SPEED_MULTIPLIER;" in ground
    assert "before_z + dz * HUMAN_CART_SPEED_MULTIPLIER;" in ground
    assert "human_cart_speed_owned" not in ground
    assert "human_cart_speed_base" not in ground
    assert "human_cart_speed_slot" not in ground
    assert "human cart speed baseline update" not in ground
    assert "PLAYER_MOTION_RATE) = human_cart_speed" not in ground
    assert "MOTION_RATE) = human_cart_speed" not in ground
    assert "Word motion_update = base + 0x954a68;" in ground
    assert "(void *)human_cart_motion_update," in ground
    assert "(void **)&native_motion_update);" in ground
    assert "human cart move-only speed hook ready" in ground
    assert "human_cart_speed_update(actor);" in ground
    assert "human_cart_speed_update(bound_actor);" in style
    assert "native guard step follow queued: kind=%u input=%u current=%u/%u motion=0x%x frame=%.1f raw_pressed=0x%x" in ground
    assert "native guard step follow: kind=dash input=high move=leap current=%u/%u motion=0x%x frame=%.1f" in ground
    assert "native guard step follow: kind=dash input=mid move=bash current=%u/%u motion=0x%x frame=%.1f" in ground
    assert "native guard step follow: kind=tackle input=%u move=%u current=%u/%u motion=0x%x frame=%.1f" in ground
    assert "if (native_guard_step_follow_update(actor)) return 0;" in ground
    assert "guard dash mid-step -> native guard advance: move=%u dir=%u height=%.1f dist=%.1f frame=%.1f" in ground
    assert "bool engine_guard_dash_request = group == 16 && move == DASH_F &&" in ground
    assert "bool engine_guard_dash = engine_guard_dash_request;" in ground
    assert "enum Move step_follow_kind = DASH_F;" in ground
    assert "(engine_guard_dash && input_remap_applied &&" in ground
    assert "native_guard_step_cancel();" in style
    assert "static bool native_guard_step_allowed(Word actor)" in ground
    assert "(group == 16 && (action == 22 || action == 39))" in ground
    assert "(group == 1 && (action == 134 || action == 137 || action == 138))" in ground
    assert "(group == 4 && action == 17)" in ground
    assert "native guard advance step handoff: request=%u dir=%u height=%.1f dist=%.1f" in ground
    assert "native guard step guard active: state=%u/%u motion=0x%x frame=%.1f flags=0x%x" in ground
    assert "native guard advance step start failed: request=%u state=%u/%u" in ground
    assert "native_guard_step_prepare(actor, step_direction, step_height," in ground
    assert "probe_high_step_ahead_limit(actor, step_direction, 640.f," in ground
    assert "unsigned step_request_action = engine_guard_dash ? action : 22u;" in ground
    assert "static bool native_guard_step_begin(Word actor, uint16_t direction," in ground
    assert "if (native_guard_step_begin(actor, heading, 22u, 0, DASH_F))" in ground
    assert "bool step_started = native_guard_step_begin(" in ground
    assert "step_started = native_guard_step_begin(actor, heading, 22u, 0," in ground
    assert "if (native_guard_step_begin(actor, target, 22u, 0, TACKLE))" in ground
    assert "enum Move follow_kind" in ground
    assert "guard step follow handoff: input=%u move=%u step=%u heading=%u" in ground
    assert "climb/step stale attack suppressed: req=%u/%u current=%u/%u motion=0x%x input=%u held=0x%x pressed=0x%x raw_pressed=0x%x" in ground
    assert "climb/step attack allowed by fresh raw press: req=%u/%u current=%u/%u motion=0x%x input=%u held=0x%x pressed=0x%x raw_pressed=0x%x" in ground
    assert "bool climb_recovery = climb_or_step_group == 16 &&" in ground
    assert "(climb_recovery || native_guard_step_recent(actor)) &&" in ground
    assert "bool fresh_raw_face_press =" in ground
    assert "(raw_input_pressed & (HUNTER_X | HUNTER_A)) != 0;" in ground
    assert "if (!fresh_raw_face_press) {" in ground
    assert "guard step repeat request suppressed: req=%u/%u current=%u/%u motion=0x%x held=0x%x pressed=0x%x raw_pressed=0x%x" in ground
    assert "guard step engine follow request passed natively: req=%u/%u current=%u/%u motion=0x%x held=0x%x pressed=0x%x raw_pressed=0x%x" in ground
    assert "bool active_climb_phase =" in ground
    assert "active_step_group == 1 &&" in ground
    assert "active_step_action == 134 || active_step_action == 137 ||" in ground
    assert "(active_step_group == 4 && active_step_action == 17);" in ground
    assert "if (engine_guard_dash &&" in ground
    assert "native_guard_step_actor == actor &&" in ground
    assert "native_guard_step_ttl && active_climb_phase)" in ground
    assert "guard step engine follow request passed natively" in ground
    assert "native_guard_step_recent(actor) &&" in ground
    assert "!native_guard_step_fresh_dash_press())" in ground
    assert "guard step stale follow cleared: input=%u action=%u motion=0x%x raw_pressed=0x%x" in ground
    assert "guard release follow suppressed after step: queued=%u input=%u action=%u motion=0x%x raw_pressed=0x%x" in ground
    assert "bool native_guard_step_stale_follow =" in ground
    assert "!native_guard_step_fresh_follow_press();" in ground
    assert "if (!native_guard_step_stale_follow &&" in ground
    assert "native_guard_step_maintain(actor);" in ground
    assert "guard angle probe: incoming=%u facing=%u delta=%d state=%u action=%u motion=0x%x flags=0x%x n3214=0x%x n3215=0x%x n3216=0x%x n321c=%d" in ground
    assert "guard reaction probe: req_action=0x%x param=0x%x state=%u action=%u motion=0x%x flags=0x%x" in ground
    assert "if (guard_stamina_actor) {" in style
    assert "float guard_stamina_now = FIELD(float, guard_stamina_actor, STAMINA);" in style
    assert "guard_stamina_now < guard_stamina_floor" in style
    assert "guard stamina protected: current=%.1f floor=%.1f ttl=%u" in style
    assert "if (--guard_stamina_ttl == 0) guard_stamina_actor = 0;" in style
    assert "if (guard_cost_actor) {" in style
    assert "float guard_cost_now = FIELD(float, guard_cost_actor, STAMINA);" in style
    assert "guard_cost_now < guard_cost_last" in style
    assert "guard_cost_last - guard_cost_spent / 3.f;" in style
    assert "guard stamina cost 1/3: spent=%.1f now=%.1f" in style
    assert "#define LANCE_VERBOSE_LOGS 0" in style
    assert "#define forge_log(...) do { if (LANCE_VERBOSE_LOGS) forge_log(__VA_ARGS__); } while (0)" in style
    build_script = (ROOT / "build_lance.py").read_text(encoding="utf-8")
    assert 'verbose_logs = "--logs" in sys.argv[1:]' in build_script
    assert '"-DLANCE_VERBOSE_LOGS=1"' in build_script
    assert "if (bound_actor && ground.stamina_hold_live) hold_move_stamina(bound_actor);" in style
    assert "if (bound_actor && ground.dash_recovery_live) halve_dash_recovery(bound_actor);" in style
    assert "update_absolute_art_draw(bound_actor);" in style
    assert "update_absolute_art_guard(bound_actor);" in style
    assert "update_attack_cliff_jump(bound_actor);" in style
    assert "update_backstep_air(bound_actor);" in style
    assert "if (sheathed_guard_ttl && --sheathed_guard_ttl == 0) sheathed_guard_actor = 0;" in style
    assert "mapped |= HUNTER_ZR | sprint | HUNTER_WEAPON_R;" in ground
    assert "forge_onImGuiRender" not in SYMBOLS
    assert "forge_onImGuiRender" not in (ROOT / "exports.map").read_text(encoding="utf-8")
    assert "forge_onImGuiRender" not in style
    assert "static void show_settings_page" in style
    assert "if ((pressed & MENU_X) && row == STYLE_ROW)" in style
    assert "L/R 切换书页  A 选择  B 返回" in style
    assert "A 确认  B 返回" in style
    assert "static void show_picker_page" in style
    assert "settings_picker = true;" in style
    assert "static const Word settings_nodes[6] = {7, 8, 9, 0xa, 0x46, 0x47};" in style
    assert "call(0x54edec, cursor, 5, 1, 0);" in style
    assert "show_picker_page(box, settings_book, row, setting_current_choice(settings_book, row));" in style
    assert "choose_book_art(settings_book, settings_pick_row - 3, row)" in style
    assert "book_art_row_text(book, 0)" in style
    assert "set_text(menu, 5, 3, settings_heading(settings_book));" in style
    assert 'return book ? "蓝书替换技" : "红书替换技";' in style
    assert "使用中" not in style
    assert "ZR+X：防御冲刺" in style
    assert "ZR+A+X：突进" in style
    assert "原版防御冲刺" not in style
    assert "原版突进" not in style
    assert "原版冲刺" not in style
    assert "原版" not in style
    assert "按 A 设置红蓝书" in style
    assert "call(0x548f94, box, 5, 0, 0)" not in style
    assert "call(0x548f94, box, 1, 0, 0)" in style
    assert "Word owner = FIELD(Word, base, 0x1838bd4);" in style
    assert "FIELD(Word, base, 0x16398f0 + i * 4)" in style
    assert "call(0x55bc4c, messages, 1, message, 0)" in style
    assert 'set_text(menu, 5, 3, "选择风格");' in style
    assert "swap_fx_preload();" in style
    assert "swap_veil_update(dt);" in style
    arts = (ROOT / "arts.inc").read_text(encoding="utf-8")
    assert "static uint8_t art_picks[CHARACTERS][2][2]" in arts
    assert "if (record)" in arts
    assert "FIELD(uint16_t, record + 4, 2*slot) = (uint16_t)id;" in arts
    assert "FIELD(Word, actor, ART_SELECTION) = ART_NO_SELECTION;" in arts
    assert "bool slots_dirty = false;" in arts
    assert "if (FIELD(uint16_t, record + 4, 2*slot) != current_art_ids[slot])" in arts
    assert "native art slots resynced to current book: book=%s slot0=%u slot1=%u" in arts
    assert "if (slots_dirty) {" in arts
    assert 'sync_book_profile(actor, "native art slots reset", true);' in arts
    assert 'sync_book_profile(bound_actor, "art choice", false);' in arts
    assert 'sync_book_profile(bound_actor, "art menu", false);' in arts
    assert "rise_lance_book_arts.bin" in arts
    assert "static void choose_book_art(unsigned book, unsigned slot, unsigned choice)" in arts
    assert "choices[choice]" in arts
    assert "choices[(index + 1) % (sizeof(choices) / sizeof(*choices))]" not in arts
    assert "art_picks[__builtin_ctz(mask)][active_book & 1u][slot]" in arts
    assert "static unsigned art_charge_cost(unsigned id)" in arts
    assert "static unsigned art_charge_frames(unsigned id)" in arts
    assert "if (absolute_art(id)) return id == ART_EVASION ? 250 : 420;" in arts
    assert "if (absolute_art(id)) return id == ART_EVASION ? 10 * 60 : 15 * 60;" in arts
    assert "unsigned cost = art_charge_cost(id), duration = art_charge_frames(id);" in arts
    assert "static uint16_t art_charge_stored[2];" in arts
    assert "static Word art_charge_actor;" in arts
    assert "static void art_charge_sync_actor(Word actor)" in arts
    assert "static void art_charge_show(Word actor, unsigned slot, unsigned required)" in arts
    assert "if (visible > stored) {" not in arts
    assert "Native hit gain is allowed to fill the visible gauge." not in arts
    assert "2.0.242: the native hit-gain entry (main+0x2a2720) is hooked" in arts
    assert "static Call native_art_hit_gain;" in ground
    assert "static Word lance_art_hit_gain(Word actor, Word gain, Word c, Word d)" in ground
    assert "if (actor == bound_actor && arts_style()) {" in ground
    assert "native art attack charge blocked: actor=0x%08x gain=%u" in ground
    assert "Word art_hit_gain = base + 0x2a2720;" in ground
    assert "could not attach native art hit-gain disable" in ground
    assert "stored < required ? stored : required;" in arts
    assert "art_charge_sync_actor(actor);" in arts
    assert "art_charge_show(actor, slot, cost);" in arts
    assert "if (cost && visible == 0 && stored > 0) {" in arts
    assert "art_charge_stored[slot] = (uint16_t)stored;" in arts
    assert "static unsigned art_charge_cap(void)" in arts
    assert "unsigned cap = art_charge_cap();" in arts
    assert "if (cost && duration && cap && stored < cap) {" in arts
    assert "if (stored > cap) stored = cap;" in arts
    assert "ART_ANCHOR, ART_SPIRAL, ART_SKYWARD, ART_EVASION, ART_READINESS," in arts
    assert "if (!actor || !arts_ready || !arts_style() || style_box ||" in arts
    assert "if (idx == 3) continue;" not in arts
    assert "art HUD refresh: node=%u slot=%u id=%u old=%u book=%s" in arts
    assert "2.0.179/181: switching books must not wipe the hunter-art gauge." in arts
    assert "if (current_art_ids[slot] != id) {" not in arts
    assert "FIELD(uint16_t, actor, ART_POINTS + 2*slot) = 0;" not in arts
    assert "Absolute Evasion / Readiness move along the hunter's facing." in ground
    assert "face(actor, direction);" in ground
    absolute = ground.index("if (absolute_art(id)) {")
    facing = ground.index("face(actor, direction);", absolute)
    art_action = ground.index("native_action(actor, 0x4000, id, 0x40);", absolute)
    assert facing < art_action
    assert "swap_audio_tick(actor, move, frame);" in ground
    assert "swap_veil_tick(actor, move, frame);" in ground
    fx = (ROOT / "swap_fx.inc").read_text(encoding="utf-8")
    assert "swap_veil_layers" in fx
    assert "arc/forge/rise_lance_audio" in fx
    assert "arc/forge/rise_lance_vfx_std" in fx
    assert "arc/forge/rise_lance_vfx_data" in fx
    assert "sound/se/forge/rise_ls/snd_rise_ls" in fx
    assert "arc/forge/rise_ls_core" in fx
    assert "swap audio uses shared rise_ls_core bank" in fx
    assert "sound/se/forge/rise_ls_extra/snd_extra" in fx
    assert "SWAP_SE_EXTRA_START = 18" in fx
    assert "SWAP_SE_EXTRA_END = 19" in fx
    assert "swap extra audio ready index=" in fx
    assert "swap_extra_begin(actor);" in ground
    assert "static void swap_extra_update(float dt)" in ground
    assert "swap_extra_update(dt);" in style
    feedback = (ROOT / "feedback.inc").read_text(encoding="utf-8")
    assert "2.0.230: charge now flashes at 1/3, 2/3 and full" in feedback
    assert "call(0x32a400, charge_flash.proof, 1, 0, 0);\n        charge_flash.proof = 0;" in feedback
    assert "if (charge_jump_mute_sound_actor == actor) {" in feedback
    assert "charge jump landing follow-up sound muted: move=%u frame=%.1f" in feedback
    assert "frame >= (float)at + 15.f" in feedback
    assert "charge_jump_mute_sound_ttl && charge_jump_mute_sound_actor == actor" in ground
    assert "charge jump landing native weapon sound muted: actor=0x%x a=%u b=%u c=%u d=%u e=%d" in ground
    assert "Word weapon_sound = base + 0x4f0be8;" in ground
    assert "forge_hook_create((void *)(uintptr_t)weapon_sound," in ground
    assert "landing follow-up weapon-sound mute ready" in ground
    assert "could not attach PlayWeaponSound mute hook" in ground
    assert "if (charge_jump_mute_sound_ttl && --charge_jump_mute_sound_ttl == 0)" in style
    assert "lance_play_guard_sound(actor)" in feedback
    assert "arc/weapon/w07/snd/mat" in feedback
    assert "VALOR_GUARD_SOUND" in feedback
    assert "lance_play_armor_step(actor)" in feedback
    assert "arc/player/com/arm/04" in feedback
    assert "sound/se/pl/arm/snd_pl_arm_04" in feedback
    assert "arc/forge/rise_lance_rise_audio" in feedback
    assert "sound/se/forge/rise_lan/snd_lan" in feedback
    assert "lance_play_rise_cue(actor, 0, 2, \"rise shield\")" in feedback
    assert "lance_play_rise_cue(actor, 2, 3, \"rise step\")" in feedback
    assert "lance_play_rise_cue(actor, 5, 2, \"counter guard raise\")" in feedback
    assert "lance_play_rise_cue(actor, 7, 2, \"counter guard settle\")" in feedback
    assert "lance_play_rise_cue(actor, 2, 3, \"counter guard step\")" in feedback
    assert "lance_play_rise_cue(actor, 2, 3, \"power guard step\")" in feedback
    assert "lance_play_rise_cue(actor, 7, 2, \"power guard settle\")" in feedback
    assert "lance_play_rise_fx_cue(actor, 9, 1, \"counter guard FX\")" in feedback
    assert "lance_play_rise_fx_cue(actor, 9, 1, \"power guard FX\")" in feedback
    assert "lance_play_rise_fx_cue(actor, 10, 1, \"shield FX\")" in feedback
    assert "lance_play_rise_fx_cue(actor, 11, 1, \"dash FX\")" in feedback
    assert "if (ground.fx_cue == 0 && frame >= 5.f)" in feedback
    assert "ground.fx_cue = 0;" in ground
    assert "lance_play_rise_cue(actor, 2, 3, \"shield charge step\")" in feedback
    assert "lance_play_rise_cue(actor, 5, 2, \"shield charge guard\")" in feedback
    assert "lance_play_rise_fx_cue(actor, 11, 1, \"shield charge FX\")" in feedback
    assert "if (move == SHIELD_RUN)" in feedback
    assert "if (ground.sound_cue == 0 && frame >= 21.f)" in feedback
    assert "if (ground.sound_cue == 1 && frame >= 40.f)" in feedback
    assert "if (ground.sound_cue == 2 && frame >= 48.f)" in feedback
    assert "if (ground.sound_cue == 0 && frame >= 18.f)" in feedback
    assert "static void update_guard_charge_flash(Word actor, float step)" in feedback
    assert "update_guard_charge_flash(actor, step);" in feedback
    assert "guard_charge_left -= step;" in feedback
    assert "guard_charge_left = (float)GUARD_CHARGE_YELLOW_FRAME;" in feedback
    assert "guard_charge_done_actor == actor && guard_charge_done_uid == uid" in feedback
    assert "guard charge flash one-shot ended: uid=%u" in feedback
    assert "if (ground.sound_cue == 1 && frame >= 20.f)" in feedback
    assert "rise audio arc is stale: wavs=%u (need %u for selections 5..11); replace rise_lance_rise_audio.arc" in feedback
    assert "unsigned need = first + count > 9 ? 12 : 9;" in feedback
    assert "rise audio archive entries=%u wavs=%u" in feedback
    assert "lance_fx_path_prefix" in feedback
    assert "rise_audio_wave_count" in feedback
    assert "if (first + count > 5) {" in feedback
    audio_builder = (ROOT / "tools" / "build_rise_lance_audio.py").read_text(encoding="utf-8")
    assert "GAIN_DB = [0.0, 0.0, 0.0, 0.0, 0.0, 18.0, 18.0, 10.0, 10.0," in audio_builder
    assert "395345835" in audio_builder and "621739898" in audio_builder and "453911330" in audio_builder
    assert "8.0, 10.0, 0.0]" in audio_builder
    assert 'RESOURCE_FX = RESOURCE + "_fx"' in audio_builder
    assert "resources[RESOURCE_FX, BANK_TYPE] = bank" in audio_builder
    assert "resources[RESOURCE_FX, REQUEST_TYPE] = request_data(RESOURCE_FX)" in audio_builder
    assert "[DASH_F] = {1, 0, ARMOR_STEP}" in feedback
    assert "enum { BOOK_SWITCH_BUFFER_FRAMES = 96, BOOK_CHORD_GRACE_FRAMES = 4," in ground
    assert "GUARD_CHORD_GRACE_FRAMES = 10," in ground
    assert "static void age_book_switch_request(void)" in ground
    assert "static uint16_t chord_face_pending;" in ground
    assert "static uint16_t guard_chord_pending;" in ground
    assert "if (chord_face_pending)" in ground
    assert "pressed |= replay;" in ground
    assert "post-swap motion: state=%u action=%u motion=0x%x frame=%.1f heading=%u" in style
    assert "guard chord grace: paired first=0x%x" in ground
    assert "guard chord grace: lone face=0x%x" in ground
    assert "guard chord grace: released face replay=0x%x" in ground
    assert "guard chord grace: guard released face replay=0x%x" in ground
    assert "guard chord grace: inactive state face replay=0x%x" in ground
    assert "bool guard_chord_state = (state == 32 && action <= 1) ||" in ground
    assert "else if ((held & pending) != pending) {" in ground
    assert "swap chord grace: released face replay=0x%x" in ground
    assert "swap chord input: raw=0x%x held=0x%x pressed=0x%x" in ground
    assert "if ((held & book_chord) == book_chord)\n            chord_previous = true;" in ground
    assert "zr_sheath_age" in ground
    assert "if (sprint == HUNTER_R && zr_sheath_age > 2) {" in ground
    assert "mapped_held &= ~HUNTER_R;" in ground
    assert "sheathed ZR sprint pulse ended: holding native ZR guard" in ground
    assert "zr_sheath_actionable_prev" in ground
    assert "raw_input_actor = actor;" in ground
    assert "raw_input_held = held;" in ground
    assert "raw_input_pressed = pressed;" in ground
    assert "static Word raw_input_pressed;" in ground
    assert "unsigned held = raw_input_actor == actor ? raw_input_held : 0u;" in ground
    assert "(held & HUNTER_ZR) && preview_actor(actor) &&" in ground
    assert "(held & HUNTER_ZR) && in_carrier(actor) &&" not in ground
    assert "sheathed ZR held through recovery -> re-press draw guard" in ground
    assert "static Word sheathed_guard_actor;" in ground
    assert "static uint8_t sheathed_guard_ttl;" in ground
    assert "sheathed_guard_actor = actor;" in ground
    assert "sheathed_guard_ttl = 120;" in ground
    assert "guard_busy_actor = 0;\n        guard_busy_age = 0;\n        guard_return_actor = 0;\n        guard_return_ttl = 0;" in ground
    assert "if (!(held & HUNTER_ZR) && sheathed_guard_actor == actor) {" in ground
    assert "if (sheathed_guard_actor == actor && sheathed_guard_ttl &&" in ground
    assert "guard_zr_held && action <= 7 && guard_busy_actor != actor &&" in ground
    assert "sheathed guard -> precise guard: action=%u motion=0x%x" in ground
    assert "FIELD(uint8_t, actor, DRAWN) |= 1;" in ground
    assert "if (sheathed_guard_actor == actor && sheathed_guard_ttl && guard_zr_held &&" in ground
    assert "sheathed draw guard active: action=%u motion=0x%x" in ground
    assert "if (!landed(actor) || !in_carrier(actor) ||" in ground
    assert "if (sheathed_guard_actor == actor && sheathed_guard_ttl &&\n            (FIELD(uint16_t, actor, BUTTONS_HELD) & guard_button()) &&" in ground
    assert "zr_drawn_actionable_prev" in ground
    assert "zr_synthetic_faces" in ground
    assert "*held = (*held & ~faces) | (raw[1] & faces);" in ground
    assert "*pressed = (*pressed & ~faces) | (raw[3] & faces);" in ground
    assert "static void mask_zr_synthetic_faces(unsigned *held, unsigned *pressed)" in ground
    assert "mask_zr_synthetic_faces(&held, &pressed);" in ground
    assert "guard dash end -> native guard hold: move=%u frame=%.1f" in ground
    assert "if (((move >= DASH_F && move <= DASH_B) || move == TACKLE) && (held & guard)) {" in ground
    assert "finish_move(actor, 32, 1);" in ground
    assert "guard return -> native guard hold: action=%u motion=0x%x" in ground
    assert "finish_move(actor, 32, 6);" not in ground
    assert "guard hold requested: state=%u action=%u motion=0x%x" in ground
    assert "static bool try_human_cart_chord(Word actor, enum Input input, const char *source, float frame)" in ground
    assert "human cart chord -> immediate cancel (%s): frame=%.1f input=%u" in ground
    assert "bool guard_poke_cart = (move == GUARD_POKE || move == TACKLE) &&" in ground
    assert "try_human_cart_chord(actor, poke_input, \"guard poke hold\", frame)" in ground
    assert "try_human_cart_chord(actor, counter_input, \"counter\", frame)" in ground
    assert "guard follow: input=%u action=%u motion=0x%x" in ground
    assert "guard_queue_actor = 0;\n    guard_queue_input = WAIT;\n    return true;" in ground
    assert "guard_queue_actor = 0;\n    guard_queue_input = WAIT;\n    clear_ground(actor);" in ground
    assert "drawn ZR held through recovery -> re-press guard" in ground
    assert "static Word guard_queue_actor;" in ground
    assert "guard follow queued: input=%u action=%u motion=0x%x" in ground
    assert "guard follow: input=%u action=%u motion=0x%x" in ground
    assert "if (guard_zr_held && action > 1) {" in ground
    assert "guard busy start: action=%u motion=0x%x frame=%.1f" in ground
    assert "guard release cancel: input=%u action=%u motion=0x%x" in ground
    assert "static Word guard_blockstun_actor;" in ground
    assert "static uint8_t guard_blockstun_ttl;" in ground
    assert "if (guard_blockstun_actor == actor) {" in ground
    assert "normal guard blockstun start: action=%u motion=0x%x frame=%.1f" in ground
    assert "if (guard_queue_input != WAIT && !guard_blockstun) {" in ground
    assert "if (guard_blockstun_ttl && --guard_blockstun_ttl == 0)" in style
    assert "guard release input cancel: pressed=0x%x stick=%u action=%u" not in ground
    assert "if (pressed || stick(actor)) {\n                forge_log" not in ground
    assert "Releasing ZR keeps the native guard-lowering animation." in ground
    assert "guard block cancel: input=%u action=%u age=%u motion=0x%x" in ground
    assert "guard_busy_age >= GUARD_BLOCK_CANCEL_FRAMES &&" in ground
    assert "!guard_blockstun) {" in ground
    assert "static bool guard_follow_now(Word actor, enum Input input" in ground
    assert "guard art start: state=%u action=%u slot=%u" in ground
    assert "art start: slot=%u id=%u absolute sheathed=%u" in ground
    assert "art start: slot=%u id=%u ported" in ground
    assert "if (!arts_ready || slot >= 2) return false;" in ground
    assert "if (!arts_ready || slot >= 2 || !(FIELD(uint8_t, actor, DRAWN) & 1)) return false;" not in ground
    assert "if (!(FIELD(uint8_t, actor, DRAWN) & 1)) return false;" in ground
    assert "!absolute_art(equipped_art(FIELD(Word, actor, ART_SELECTION)))) {" in ground
    assert "case HOP_F: case HOP_L: case HOP_R: case HOP_B: case HOP_LONG:" in ground
    assert "(drawn && state == 16 && action == 0)" in ground
    assert "static bool draw_attack_recovery" in ground
    assert "unsigned open = total > 4 ? total - 4 : 1;" in ground
    assert "if (slot == 105) return true;" in ground
    assert "if (slot == 130) open = DRAW_ATTACK_OPEN_FRAME;" in ground
    assert "CHARGE_FINISH_INPUT_FRAME = 14, CHARGE_FINISH_FOLLOW_FRAME = 44," in ground
    assert "POSE(SHIELD_THRUST,  44, 30,  0)" in ground
    assert "} else if ((move == SHIELD_RUN || move == SHIELD_STOP) && (input == INPUT_MID || input == INPUT_HIGH)) {" in ground
    assert "int limit = input == INPUT_HIGH ? TURN_30_DEGREES : TURN_20_DEGREES;" not in ground
    assert "int limit = TURN_20_DEGREES;" in ground
    assert "2.0.217: the Shield Charge -> finisher thrust (A) entry turns" in ground
    assert "case SHIELD_THRUST: return 64;" in ground
    assert "else if (input == INPUT_HIGH) start = 60;" not in ground
    assert "POSE(LAND_THRUST,    32, 20,  0)" in ground
    assert "POSE(LAND_THRUST,    36, 20,  0)" not in ground
    assert "charge jump follow queued: input=%u motion=0x%x frame=%.1f" in ground
    assert "charge jump follow carried: input=%u frame=%.1f" not in ground
    assert "motion == 0x596 && FIELD(float, actor, MOTION_FRAME) >= 14.f" in ground
    assert "ground.direction = charge_jump_follow_direction;" not in ground
    assert "ground.directed = charge_jump_follow_directed;" not in ground
    assert "GUARD_DASH_PREINPUT_FRAME = 14, HOP_PREINPUT_FRAME = 12," in ground
    assert "HOP_SIDE_PREINPUT_FRAME = 8," in ground
    assert "static unsigned hop_preinput_frame(enum Move move)" in ground
    assert "POSE(DASH_F,         35, 35 - GUARD_DASH_PREINPUT_FRAME, 80)" in ground
    assert "POSE(DASH_L,         36, 36 - GUARD_DASH_PREINPUT_FRAME, 80)" in ground
    assert "POSE(HOP_F,           34, 34 - HOP_PREINPUT_FRAME,  0)" in ground
    assert "if (move == HOP_F && input == INPUT_STEP) {" in ground
    assert "HOP_F's ordinary follow-ups use F34" in ground
    assert "prior = 38 - hop_preinput_frame(move);" in ground
    assert "normal attacks after a hop are separately earlier" in ground
    assert "if (is_hop(move) && (input == INPUT_MID || input == INPUT_HIGH)) {" in ground
    assert "HOP_ATTACK_CANCEL_EARLY = 8," in ground
    assert "if (start > (unsigned)HOP_ATTACK_CANCEL_EARLY)" in ground
    assert "start -= (unsigned)HOP_ATTACK_CANCEL_EARLY;" in ground
    assert "if (start > 4) start -= 4;" not in ground
    assert "HOP_CHAIN_CANCEL_EARLY = 4," in ground
    assert "BACKSTEP_CHAIN_PREINPUT_FRAME" not in ground
    assert "hop follow buffered: move=%u frame=%.1f input=%u open=%u follow=%u" in ground
    assert "hop follow ignored (early): move=%u frame=%.1f input=%u open=%u follow=%u" in ground
    assert "hop follow execute: move=%u input=%u frame=%.1f next=%u" in ground
    assert "HOP_STEP_CLIMB_ARM_FRAME = 10," in ground
    assert "if (is_hop(move) && input == INPUT_EVADE) {" not in ground
    assert "if (is_hop(move) && !is_backstep_hop(move) && input == INPUT_EVADE) {" in ground
    assert "start -= (unsigned)HOP_CHAIN_CANCEL_EARLY;" in ground
    assert "prior = prior > (unsigned)HOP_CHAIN_CANCEL_EARLY ?" in ground
    assert "bool mid_bridge = move == MID_FROM_LEAP || move == MID_FROM_SWEEP;" in ground
    assert "return begin_move_at(actor, mid_bridge ? MID : HIGH, ground.count, 12," in ground
    assert "continuation[move - MID_FROM_LEAP]);" in ground
    assert "static void start_free_guard_dash(Word actor, uint16_t heading)" in ground
    assert "2.0.174: a normal thrust after a hop may steer toward the" in ground
    assert "2.0.175 reduced hop -> thrust to" in ground
    assert "int turn_limit = TURN_20_DEGREES;" in ground
    assert "2.0.176: the user wants the normal thrust ->" in ground
    assert "if (move == MID || move == HIGH || is_hop(move)) {" in ground
    assert "2.0.174: keep the same stick capture for a hop -> normal attack" in ground
    assert "if ((move == ANCHOR_THRUST || move == MID || move == HIGH || is_hop(move)) &&" in ground
    assert "if (start > 4) start -= 4;" not in ground
    assert "prior = start - hop_preinput_frame(move);" in ground
    assert "uint16_t hop_heading;" in ground
    assert "if (is_hop(move)) ground.hop_heading = FIELD(uint16_t, actor, HEADING);" in ground
    assert "static bool follow_hop_tail_guard_dash(Word actor, enum Move move," in ground
    assert "hop tail guard dash -> free direction: move=%u frame=%.1f follow=%u heading=%u -> %u" in ground
    assert "if (frame < (float)motion->follow) return false;" in ground
    assert "if (!menu && follow_hop_tail_guard_dash(actor, move, input, frame)) return;" in ground
    assert "hop guard dash -> free direction: move=%u frame=%.1f heading=%u -> %u" not in ground
    assert "start_free_guard_dash(actor, heading);" in ground
    assert "face(actor, ground.hop_heading);" in ground
    assert "advance_move(actor, relative_direction(ground.hop_heading, heading), 0);" in ground
    assert "case HOP_F: return 32;" not in ground
    assert "if (is_hop(move) && ground.buffered != WAIT)" in ground
    assert "hop end follow: move=%u input=%u frame=%.1f" in ground
    assert "POSE(HOP_L,           36, 36 - HOP_SIDE_PREINPUT_FRAME,  0)" in ground
    assert "POSE(HOP_LONG,        38, 38 - HOP_PREINPUT_FRAME,  0)" in ground
    assert "POSE(HOP_R,           36, 36 - HOP_SIDE_PREINPUT_FRAME,  0)" in ground
    assert "POSE(HOP_B,           36, 36 - HOP_PREINPUT_FRAME,  0)" in ground
    assert "POSE(LEAP,           56, 14,  0)" in ground
    assert "2.0.228: user asked for guard through the entire 156-frame Shield" in ground
    assert "POSE(TACKLE,         42, 34, 255)" in ground
    assert "POSE(TACKLE,         42, 34, 42)" not in ground
    assert "LEAP_CHARGE_PREINPUT_FRAME = 14" in ground
    assert "bool leap_charge = move == LEAP &&" in ground
    assert "leap charge buffered: move=%u frame=%.1f input=%u follow=%u" in ground
    assert "bool leap_early = move == LEAP &&" in ground
    assert "input == INPUT_STEP || input == INPUT_EVADE" in ground
    assert "leap follow buffered: move=%u frame=%.1f input=%u follow=%u" in ground
    assert "POSITION_X = 0x40, POSITION_Y = 0x44, POSITION_Z = 0x48," in ground
    assert "FLOOR_Y = 0x10f0, VELOCITY = 0x1010, JUMP_FLAG = 0x2ed3, ROLL_AREA = 0x1054," in ground
    assert "static bool probe_step_floor(Word actor, float *target, float *diff)" in ground
    assert "base + 0x49b4c" in ground
    assert "floor probe %s %.1f units: move=%u frame=%.1f" in ground
    assert "floor probe %s %.1f units: move=%u motion=0x%x" in ground
    assert "native step jump request: move=%u action=%u motion=0x%x y=%.1f floor=%.1f" in ground
    assert "native_action(actor, 16, 38, 0);" in ground
    assert "draw attack downstep jump request: action=%u motion=0x%x y=%.1f floor=%.1f drop=%.1f" in ground
    assert "static void update_attack_cliff_jump(Word actor)" in ground
    assert "static bool is_cliff_normal_attack_move(enum Move move)" in ground
    assert "static void sync_book_profile(Word actor, const char *reason, bool reset_runtime);" in style
    assert "book settings applied (%s): book=%s guard=%s tackle=%s charge=%s art0=%u art1=%u raw0=%u raw1=%u" in style
    assert 'sync_book_profile(actor, "actor bind", true);' in style
    assert "update_charge_human_cart(bound_actor);" in style
    assert 'sync_book_profile(actor, "scroll switch", false);' in ground
    assert "static Word charge_human_cart_chord_actor;" in ground
    assert "static uint8_t charge_human_cart_chord_ttl;" in ground
    assert "static uint8_t charge_human_cart_chord_landed;" in ground
    assert "charge_human_cart_chord_ttl = 180;" in ground
    assert "charge_human_cart_chord_landed >= 10" in ground
    assert "charge landing human cart chord queued: book=%s action=%u motion=0x%x landed=%u physics=%u" in ground
    assert "charge landing human cart chord -> shield charge: action=%u motion=0x%x landed=%u" in ground
    assert "charge landing human cart chord -> shield charge rejected: action=%u motion=0x%x" in ground
    assert "charge landing human cart chord cleared after landing: action=%u motion=0x%x" in ground
    assert "charge landing human cart chord cleared: shield charge already active" in ground
    assert "charge landing human cart chord expired: action=%u motion=0x%x" in ground
    assert "if (charge_human_cart_chord_actor == actor && charge_human_cart_chord_ttl) {" in ground
    assert "if (begin_move(actor, SHIELD_RUN, 0, 12)) return true;" in ground
    assert "static void update_charge_human_cart(Word actor)" in ground
    assert "case MID_FROM_LEAP: case HIGH_FROM_LEAP:" in ground
    assert "case MID_FROM_SWEEP: case HIGH_FROM_SWEEP:" in ground
    assert "static void arm_cliff_jump_guard(Word actor, const char *reason)" in ground
    assert "static void update_cliff_jump_guard(Word actor)" in ground
    assert "static bool cliff_jump_blocks_stale_attack(Word actor, Word group, Word action," in ground
    assert "static uint16_t attack_cliff_probe_direction(Word actor, bool draw)" in ground
    assert "return ground.step_direction;" in ground
    assert "cliff jump guard armed: why=%s group=%u action=%u motion=0x%x physics=%u landed=%u" in ground
    assert "cliff jump landed without aerial attack: action=%u motion=0x%x physics=%u fresh=%u" in ground
    assert "cliff landing stale ground attack suppressed: request=%u/%u current=%u/%u motion=0x%x held=0x%x pressed=0x%x landing_ttl=%u" in ground
    assert "normal attack cliff ahead -> action38: move=%u action=%u motion=0x%x drop=%.1f dist=%.1f y=%.1f heading=%u" in ground
    assert "draw attack cliff ahead -> action38: action=%u motion=0x%x drop=%.1f dist=%.1f y=%.1f heading=%u" in ground
    assert "attack cliff probe: kind=%u move=%u action=%u motion=0x%x heading=%u probe=%u stick=%u drop=%.1f dist=%.1f frame=%.1f y=%.1f accepted=%u" in ground
    assert "attack cliff aim: kind=%u heading %u -> %u probe=%u" in ground
    assert "if (preview_actor(actor) && group == 16 && action == 38)\n        arm_cliff_jump_guard(actor, \"native action38 request\");" in ground
    assert "if (cliff_jump_guard_fresh_attack || (pressed & (HUNTER_X | HUNTER_A)))" in ground
    assert "if (group == 16 && (action == LANCE_JUMP_THRUST || motion == 0x596))" in ground
    assert "unsigned pressed = FIELD(uint16_t, actor, BUTTONS_PRESSED);\n    mask_zr_synthetic_faces(&held, &pressed);" in ground
    assert "bool surface = probe_step_floor(actor, &target, &diff);" in ground
    assert "bool drops = surface && y - target > 30.f;" in ground
    assert "float ahead_drop = 0.f, ahead_distance = 0.f;" in ground
    assert "uint16_t probe_direction = attack_cliff_probe_direction(actor, draw);" in ground
    assert "bool accepted = ahead &&" in ground
    assert "(ahead_drop > 120.f || ahead_distance <= 32.f);" in ground
    assert "if (old_heading != probe_direction) {" in ground
    assert "face(actor, probe_direction);" in ground
    assert "bool lunge_window = draw ? motion == 0x582 : frame <= 48.f;" in ground
    assert "if (step_action != 38 && step_action != LANCE_JUMP_THRUST) {" in ground
    assert "static uint16_t hop_step_facing(enum Move move, uint16_t hop_heading)" in ground
    assert "case HOP_L: return (uint16_t)(hop_heading + 0x4000u);" in ground
    assert "case HOP_R: return (uint16_t)(hop_heading - 0x4000u);" in ground
    assert "case HOP_B: case HOP_LONG: return (uint16_t)(hop_heading + 0x8000u);" in ground
    assert "uint16_t jump_heading = hop_step_facing(ground.move, ground.hop_heading);" in ground
    assert "hop step facing: move=%u %u -> %u" in ground
    assert "if (is_hop(ground.move)) {" in ground
    assert "static bool is_backstep_hop(enum Move move)" in ground
    assert "return move == HOP_B || move == HOP_LONG;" in ground
    assert "!is_backstep_hop(ground.move) &&" in ground
    assert "static float lance_sine(uint16_t heading)" in ground
    assert "static uint16_t step_move_facing(Word actor)" in ground
    assert "static bool probe_high_step_ahead(Word actor, uint16_t direction, float *height," in ground
    assert "static const float slope_samples[2] = {0.5f, 0.75f};" in ground
    assert "mid_found && mid_up > y + 8.f && mid_up < up - 8.f" in ground
    assert "mid_found && y - mid_below > 8.f &&" in ground
    assert "y - mid_below < slope_drop - 8.f" in ground
    assert "static bool probe_upper_surface_ahead" not in ground
    assert "ground.step_direction = step_move_facing(actor);" in ground
    assert "float travel2 = dx * dx + dz * dz;" in ground
    assert "if (forward > 1.5f || travel2 > 2.25f ||" in ground
    assert "2.0.224: log146's last hops were blocked in place" in ground
    assert "(is_hop(ground.move) &&" in ground
    assert "step_frame >= (float)HOP_STEP_CLIMB_ARM_FRAME))" in ground
    assert "ground.step_armed = true;" in ground
    assert "2.0.173: log111's first forward hop was already against the" in ground
    assert "float slow_limit = ground.step_peak * .2f;" in ground
    assert "if (slow_limit < 1.5f) slow_limit = 1.5f;" in ground
    assert "if (ground.step_armed && forward < slow_limit) {" not in ground
    assert "step_frame >= (float)HOP_STEP_CLIMB_ARM_FRAME) &&" in ground
    assert "if (ground.step_armed &&" in ground
    assert "if (ground.step_armed && ground.step_slow >= 2 && !ground.step_skip) {" in ground
    assert "ground.step_forward = forward;" in ground
    assert "ground.step_peak = 0.f;" in ground
    assert "ground.step_skip = false;" in ground
    assert "ground.step_monster_push = false;" in ground
    assert "step_climb_ready_frame" not in ground
    assert "static bool is_climb_step_move(enum Move move)" in ground
    assert "return move == HOP_F || move == DASH_F || move == TACKLE;" in ground
    assert "is_climb_step_move(ground.move)" in ground
    assert "is_hop(move) || (move >= DASH_F && move <= DASH_B) || move == TACKLE ||\n        move == LEAP || move == MID || move == HIGH || is_swap_evade(move);" in ground
    assert "case 0x51b: case 0x51c: case 0x51d: case 0x51e:" in ground
    assert "static bool probe_surface_candidate(Word actor, uint16_t direction, float *height," in ground
    assert "step slowed candidate: move=%u dir=%u height=%.1f dist=%.1f frame=%.1f" in ground
    assert "step slowed candidate: none move=%u dir=%u frame=%.1f" in ground
    assert "step handoff cleared guard chord: move=%u" in ground
    assert "if (ledge_move == DASH_F || ledge_move == TACKLE) {" in ground
    assert "guard_chord_pending = 0;" in ground
    assert "guard_chord_grace = 0;" in ground
    assert "guard_queue_actor = 0;" in ground
    assert "guard_queue_input = WAIT;" in ground
    assert "charge_chord_actor = 0;" in ground
    assert "charge_chord_ttl = 0;" in ground
    assert "guard_return_actor = 0;" in ground
    assert "guard_return_ttl = 0;" in ground
    assert "static Word step_guard_hold_actor;" in ground
    assert "step_guard_hold_actor = actor;" in ground
    assert "if (step_guard_hold_actor == actor) {" in ground
    assert "if (!(held & HUNTER_ZR)) {" in ground
    assert "step_guard_climb_actor = 0;" in ground
    assert "step_guard_unmask_actor = 0;" in ground
    assert "static Word step_guard_climb_actor;" in ground
    assert "static Word step_guard_unmask_actor;" in ground
    assert "(motion == 0x53d || motion == 0x79)) {" in ground
    assert "if (step_guard_unmask_actor == actor) {" in ground
    assert "mapped_previous |= mask;" in ground
    assert "if (step_guard_hold_actor == actor && step_guard_climb_actor != actor &&" in ground
    assert "bool climb_restore_idle = (group == 1 || group == 2) && action <= 5;" in ground
    assert "bool climb_restore_recovery = group == 16 && action == 87;" in ground
    assert "step climb done -> native guard hold: state=%u/%u motion=0x%x ZR held" in ground
    assert "step guard climb starts: state=%u/%u motion=0x%x" in ground
    assert "static bool step_guard_update(Word actor)" in ground
    assert "static Word lance_group1(Word actor, Word b, Word c, Word d)" in ground
    assert "if (step_guard_update(actor)) return 0;" in ground
    assert "{0x318, 0x2cbfcc, lance_group1, (void **)&native_group1}," in ground
    assert "static Patch lance_patches[13];" in ground
    assert "static Patch lance_patches[12];" not in ground
    assert "else zr_drawn_retrigger = false;" in ground
    assert "step handoff suppresses ZR re-press: move=%u" in ground
    assert "step handoff masks ZR guard until release: move=%u" in ground
    assert "mapped_held &= ~mask;" in ground
    assert "mapped_previous &= ~mask;" in ground
    assert "if (ledge_move == HOP_F) ground.hop_heading = ledge_direction;" in ground
    assert "if (ground.step_monster_push) {" in ground
    assert "if (!stick(actor)) {" in ground
    assert "step slowed, monster push but no high step ahead: move=%u dir=%u frame=%.1f speed=%.2f peak=%.2f" in ground
    assert "step climb skipped, monster push" not in ground
    assert "step climb skipped, no stick: move=%u frame=%.1f speed=%.2f peak=%.2f" in ground
    assert "step slowed, no high step ahead: move=%u dir=%u frame=%.1f speed=%.2f peak=%.2f" in ground
    assert "ground.step_skip = true;" in ground
    assert "static void mark_step_monster_push(Word actor, Word monster)" in ground
    assert "step monster push seen: move=%u monster=0x%x frame=%.1f" in ground
    assert "mark_step_monster_push(actor, monster);" in ground
    assert "ground.step_monster_push = true;" in ground
    assert "surface_height" not in ground
    assert "step handoff to native walking" not in ground
    assert "uint16_t ledge_direction = ground.step_direction;" in ground
    assert "high step ahead: move=%u dir=%u height=%.1f dist=%.1f frame=%.1f speed=%.2f peak=%.2f action=%u param=0xc" in ground
    assert "unsigned climb_action = ledge_rise > 200.f ? 138u : 137u;" in ground
    assert "native_action(actor, 1, climb_action, 0xc);" in ground
    assert "native ledge climb accepted: move=%u height=%.1f dist=%.1f action=%u -> state=%u/%u motion=0x%x" in ground
    assert "native ledge climb handoff: move=%u height=%.1f dist=%.1f action=%u -> state=%u/%u motion=0x%x" in ground
    assert "native ledge climb rejected: move=%u height=%.1f dist=%.1f action=%u state=%u/%u motion=0x%x" in ground
    assert "native_action(actor, 1, 137, 0);" not in ground
    assert "step_climb_wait_actor" not in ground
    assert "step climb fired from idle" not in ground
    assert "step climb handoff expired" not in ground
    assert "static bool probe_high_step_ahead_limit(Word actor, uint16_t direction," in ground
    assert "224.f, 320.f, 448.f, 640.f, 896.f};" in ground
    assert "float lower[4] = {px, y + 50.f, pz, 0.f};" in ground
    assert "float upper[4] = {px, y + 260.f, pz, 0.f};" in ground
    assert "if (found && up - y >= 50.f && up - y <= 260.f)" in ground
    assert "static Word high_step_try_actor;" not in ground
    assert "static uint8_t high_step_try_ttl;" not in ground
    assert "if (high_step_try_ttl && --high_step_try_ttl == 0) high_step_try_actor = 0;" not in style
    assert "if (group == 1 && action == 137 && preview_actor(actor)) {" in ground
    assert "if (group == 1 && action == 138 && preview_actor(actor)) {" in ground
    assert "field action trace: state=%u action=%u motion=0x%x frame=%.1f physics=%u landed=%u heading=%u contact=0x%x pos=%.1f,%.1f,%.1f" in style
    assert "if (field_group == 1 || field_group == 2 || field_group == 4) {" in style
    assert "if (bound_actor) record_field_snapshot(bound_actor);" in style
    assert "dump_field_history(bound_actor, \"native climb state\");" in style
    assert "#define FIELD_HISTORY_FRAMES 96u" in ground
    assert "#define FIELD_HISTORY_DUMP 64u" in ground
    assert "static void record_field_snapshot(Word actor)" in ground
    assert "static void dump_field_history(Word actor, const char *reason)" in ground
    assert "field history dump (%u frames): %s" in ground
    assert "field history [-%u]: state=%u/%u motion=0x%x frame=%.1f physics=%u landed=%u jump=%u drawn=%u area=%u heading=%u target=%u held=0x%x pressed=0x%x air=0x%x contact=0x%x pos=%.1f,%.1f,%.1f floor=%.1f vel=%.1f,%.1f,%.1f" in ground
    assert "field action request: req=%u/%u param=0x%x current=%u/%u motion=0x%x frame=%.1f physics=%u landed=%u heading=%u pos=%.1f,%.1f,%.1f" in ground
    assert "drawn climb B attack suppressed: current=%u/%u motion=0x%x req=%u/%u" in ground
    assert "if (group == 1 && (action == 55 || action == 56) && preview_actor(actor) &&" in ground
    assert "bool native_evade_pressed = native_evade(action) && (pressed & HUNTER_B);" in ground
    assert "bool native_evade_held_55 = action == 55 && (held & HUNTER_B) && native_request_hop;" in ground
    assert "bool native_evade_held_56 = action == 56 && (held & HUNTER_B) && native_request_hop;" in ground
    assert "bool native_request_free = (native_request_group == 1 || native_request_group == 2) &&" in ground
    assert "bool native_request_hop = native_request_free ||" in ground
    assert "(native_request_group == 16 && native_request_action == 87) ||" in ground
    assert "bool climb_chain_state =" in ground
    assert "bool native_evade_recovery = climb_chain_state &&" in ground
    assert "bool native_evade_climb_buffer =" in ground
    assert "native_evade_held_56 || native_evade_recovery ||" in ground
    assert "native_evade_climb_buffer) &&" in ground
    assert "bool buffered_climb_hop = climb_hop_buffer_actor == actor &&" in ground
    assert "if (climb_recovery_hop || native_evade_recovery ||" in ground
    assert "directed = climb_hop_directed;" in ground
    assert "target = climb_hop_direction;" in ground
    assert "bool climb_recovery_hop = current_group == 16 && current_action == 87 &&" in ground
    assert "move = hop_direction(actor, directed, target, true);" in ground
    assert "climb recovery hop: stick=%u heading=%u move=%u" in ground
    assert "CLIMB_RECOVERY_HOP_FRAME = 34," in ground
    assert "static Word climb_hop_buffer_actor;" in ground
    assert "static uint8_t climb_hop_buffer_ttl;" in ground
    assert "static uint16_t climb_hop_direction;" in ground
    assert "static bool climb_hop_directed;" in ground
    assert "bool climb_phase_recovery = climb_group == 16 && climb_action == 87;" in ground
    assert "bool climb_strong_chain = climb_group == 1 &&" in ground
    assert "(climb_action == 13 || climb_action == 56 || climb_action == 58);" in ground
    assert "bool climb_recovery = climb_phase_recovery || climb_strong_chain;" in ground
    assert "climb_hop_buffer_ttl = 240;" in ground
    assert "bool ready = climb_idle ||" in ground
    assert "climb recovery hop (buffered): stick=%u heading=%u move=%u frame=%.1f motion=0x%x" in ground
    assert "if (begin_move(actor, hop, 1, 6)) return 0;" in ground
    assert "bool hop_ready = b_down && FIELD(float, actor, STAMINA) > 0.f &&" in ground
    assert "if ((b_down || drawn_climb_b_block_actor == actor) && !hop_ready) {" in ground
    assert "STEP_CLIMB_STICK_ARC = 65536 / 8," in ground
    assert "if (stick_delta > (int)STEP_CLIMB_STICK_ARC) {" in ground
    assert "step climb skipped, stick not toward step: move=%u step_dir=%u stick_dir=%u diff=%d frame=%.1f speed=%.2f peak=%.2f" in ground
    assert "static bool probe_cliff_ahead(Word actor, uint16_t direction, float *drop," in ground
    assert "float lower[4] = {px, y - 2500.f, pz, 0.f};" in ground
    assert "if (probe_cliff_ahead(actor, ledge_direction, &cliff_drop," in ground
    assert "cliff ahead -> action38: move=%u dir=%u drop=%.1f dist=%.1f frame=%.1f y=%.1f" in ground
    assert "if (is_hop(ground.move)) {" in ground
    assert "FIELD(uint16_t, actor, ACTION_NO) == 87 &&" in ground
    assert "FIELD(uint16_t, actor, MOTION) == 0x569) {" in ground
    assert "static Word drawn_climb_b_block_actor;" in ground
    assert "if (drawn_climb_b_block_actor == actor &&" in ground
    assert "bool b_down = ((FIELD(uint16_t, actor, BUTTONS_HELD) |" in ground
    assert "if (b_down) drawn_climb_b_block_actor = actor;" in ground
    assert "if ((b_down || drawn_climb_b_block_actor == actor) && !hop_ready) {" in ground
    assert "up_step_actor" not in ground
    assert "up_step_ttl" not in ground
    assert "up_step_climb" not in ground
    assert "note_up_step" not in ground
    assert "native climb request" not in ground
    assert "native_action(actor, 4, 17, 0);" not in ground
    assert "bool native_drop = probe_target < before - 30.f;" in ground
    assert "if (!native_drop) {" in ground
    assert "if (drop > 0.5f && drop <= 30.f)" in ground
    assert "floor_drop > 0.5f && floor_drop <= 30.f" in ground
    assert "bool hop_air = is_hop(ground.move) && in_carrier(actor);" in ground
    assert "if (ground_active(actor) && in_carrier(actor) && is_step_move(ground.move) &&" in ground
    assert "static bool keep_move_small_drop(Word actor)" in ground
    assert "if (!(drop > 0.5f && drop <= 30.f)) return false;" in ground
    assert "move kept across %.1f-unit step: move=%u frame=%.1f" in ground
    assert "Word terrain_action = base + 0x2831e0;" in ground
    assert "lance_terrain_action" in ground
    assert "small-drop terrain keep ready" in ground
    assert "static bool is_step_move(enum Move move)" in ground
    assert "return is_hop(move) || (move >= DASH_F && move <= DASH_B) || move == TACKLE ||\n        move == LEAP || move == MID || move == HIGH || is_swap_evade(move);" in ground
    assert "__builtin_return_address(0) == base + 0x2e8764" not in ground
    assert "move stepped up %.1f units: move=%u frame=%.1f" in ground
    assert "move stepped down %.1f units: move=%u frame=%.1f" in ground
    assert "if (in_carrier(actor) && is_step_move(move)) {" in ground
    assert "action38 request: current=%u/%u motion=0x%x physics=%u ground=%u move=%u y=%.1f floor=%.1f" in ground
    assert "terrain drop not kept: move=%u drop=%.1f frame=%.1f" in ground
    assert "static Word terrain_drop_actor;" in ground
    assert "static uint8_t terrain_drop_ttl;" in ground
    assert "if (terrain_drop_ttl && --terrain_drop_ttl == 0) terrain_drop_actor = 0;" in ground
    assert "bool drop_state = current_group == 4 && current_action == 1;" in ground
    assert "static Word terrain_climb_actor;" in ground
    assert "static uint8_t terrain_climb_ttl;" in ground
    assert "if (terrain_climb_ttl && --terrain_climb_ttl == 0) terrain_climb_actor = 0;" in style
    assert "if (group == 4 && action == 17 && preview_actor(actor)) {" in ground
    assert "terrain_climb_actor = actor;" in ground
    assert "terrain_climb_ttl = 12;" in ground
    assert "free hop deferred for terrain climb: current=%u/%u action=%u physics=%u landed=%u ttl=%u" in ground
    assert "bool climb_pending = terrain_climb_actor == actor && terrain_climb_ttl;" in ground
    assert "bool climb_state = (current_group == 4 && current_action == 17) ||" in ground
    assert "current_group == 1 && (current_action == 137 || current_action == 138));" in ground
    assert "if (climb_pending || climb_state) {" in ground
    assert "if (ground_active(actor)) clear_ground(actor);" in ground
    assert "bool drop_pending = terrain_drop_actor == actor && terrain_drop_ttl;" not in ground
    assert "if (drop_state) {" in ground
    assert "free hop suppressed by terrain drop: current=%u/%u action=%u physics=%u landed=%u ttl=%u" in ground
    assert "terrain drop request: ground=%u move=%u y=%.1f floor=%.1f drop=%.1f stick=%u held=0x%x target=%u heading=%u" in ground
    assert "static Call native_terrain_action, native_floor;" in ground
    assert "static bool is_step_motion(unsigned motion)" in ground
    assert "case 0x5d9: case 0x5da:" in ground
    assert "case 0x5dc: case 0x5df: case 0x5e0: case 0x5e1: case 0x5e2: case 0x5e4:" in ground
    assert "static Word lance_floor(Word actor, Word b, Word c, Word d)" in ground
    assert "floor jump flag skipped: move=%u motion=0x%x physics=%u y=%.1f floor=%.1f drop=%.1f" in ground
    assert "floor stepped down %.1f units: move=%u motion=0x%x" in ground
    assert "terrain climb request: physics=%u ground=%u move=%u y=%.1f floor=%.1f" in ground
    assert "Word floor_entry = base + 0x2e846c;" in ground
    assert "floor terrain skip ready" in ground
    assert "tackle follow buffered: input=%u frame=%.1f" in ground
    assert "tackle follow: input=%u frame=%.1f" in ground
    assert "POSE(MID,            32, 18,  0)" in ground
    assert "POSE(HIGH,           32, 18,  0)" in ground
    assert "precise guard facing stick: heading=%u -> %u" in ground
    assert "if (book_precise_guard[active_book] && stick(actor)) {" in ground
    assert "start = move == DASH_F ? 54 : 50;" not in ground
    assert "prior = move == DASH_L ? 16 : 15;" not in ground
    assert "(book_precise_guard[active_book] || is_hop(move)) &&" in ground
    assert "if (!is_hop(move) || follow_window(move, input, frame, true))" in ground
    assert "swap chord ignored before step pre-input: move=%u frameBits=0x%x" in ground
    assert "swap chord ignored (stale face): x_age=%u a_age=%u" in ground
    assert "book_chord_x_age > BOOK_CHORD_GRACE_FRAMES" in ground
    assert "Word stale_chord_faces = 0;" in ground
    assert "held &= ~stale_chord_faces;" in ground
    assert "bool treat_as_book_chord = book_chord_held && stale_chord_faces == 0;" in ground
    assert "if (treat_as_book_chord) {" in ground
    assert "swap chord ignored (swap in progress): move=%u" in ground
    assert "else if (ground_active(actor) && is_swap_move(ground.move)) {" in ground
    assert "if ((move >= DASH_F && move <= DASH_B) || is_hop(move))\n        return motion->follow;" in ground
    assert 'const char *source = move == TACKLE ? "shield tackle" : "guard poke";' in ground
    assert 'guard_dash_charge ? "guard dash"' not in ground
    assert "guard dash hop queued: move=%u frame=%.1f" in ground
    assert "guard dash hop follow: move=%u frame=%.1f" in ground
    assert "static enum Move relative_direction(uint16_t facing, uint16_t direction)" in ground
    assert "return relative_direction(FIELD(uint16_t, actor, HEADING), direction);" in ground
    assert "update_free_heading" not in ground
    assert "free hop: stick=%u heading=%u reference=%u reverse=%u move=%u" not in ground
    assert "free hop: stick=%u heading=%u move=%u" in ground
    assert "if (moving) heading = target;" not in ground
    assert "if (moving) face(actor, target);" not in ground
    assert "static bool free_movement" not in ground
    assert "FREE_TURN_RATE_MULTIPLIER = 3," in ground
    assert "heading = limited_direction(heading, target, (int)(rate * FIELD(float, actor, 28) * FREE_TURN_RATE_MULTIPLIER));" in ground
    assert "Word min_bits = 0x41600000u;" in ground
    assert "min_bits = 0x41000000u;" in ground
    assert "DRAW_ATTACK_OPEN_FRAME = 50, DRAW_ATTACK_INPUT_FRAME = 34," in ground
    assert "GUARD_BLOCK_CANCEL_FRAMES = 12 };" in ground
    assert "draw attack follow queued: input=%u frame=%.1f motion=0x%x" in ground
    assert "draw attack follow: input=%u frame=%.1f motion=0x%x" in ground
    assert "bool in_draw_attack = preview_actor(actor) && draw_group == 16 &&" in ground
    assert "bool starting = draw_attack_queue_actor != actor;" in ground
    assert "draw_frame >= (float)DRAW_ATTACK_INPUT_FRAME" in ground
    assert "return frame >= (float)open;" in ground
    assert "static unsigned ground_swap_open" in ground
    assert "finisher_frame < (float)ground_swap_open(ground.move)" in ground
    for window in (
        "case MID: case HIGH: case COUNTER_WEAK: rise = 64;",
        "case COUNTER_THRUST: rise = 104;",
        "case LEAP: rise = 103;",
        "case SWEEP: rise = 94;",
        "case POWER_END: rise = 57;",
        "case SPIRAL: case SPIRAL_SECOND: rise = 94;",
        "case SPIRAL_FINISH: rise = 42;",
        "unsigned recovery = motion->follow ? motion->follow : motion->end;",
        "open = rise && rise < recovery ? rise : recovery;",
        "if (hit_end && hit_end <= motion->end && open && open <= hit_end)",
    ):
        assert window in ground, window
    assert "if (move >= SKY_START && move <= SKY_DOWN)\n        return (unsigned)motion->end + 1u;" in ground
    assert "if (move >= MID_FROM_LEAP && move <= HIGH_FROM_SWEEP)\n        return motion->end;" in ground
    assert "if (ground_active(actor) && is_swap_move(ground.move))" in ground
    assert "is_swap_move(ground.move) || (ground.move >= SKY_START && ground.move <= SKY_LAND)" not in ground
    assert ("swap chord queued: state=%u action=%u motion=0x%x frameBits=0x%x "
            "drawn=%u ground=%u move=%u") in ground
    assert ("swap start state=%u action=%u motion=0x%x frame=%u "
            "drawn=%u ground=%u move=%u") in ground
    assert "!draw_attack_recovery(actor, state, action, finisher_frame)" in ground
    assert "age_book_switch_request();" in style
    assert "book_switch_pending = false;" in ground
    assert "swap chord dropped after %u frames" in ground
    sound_data = (ROOT / "swap_sound_data.h").read_text(encoding="utf-8")
    cues = re.findall(r"\{\s*[0-9.]+f\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*\d+u\s*\}", sound_data)
    assert len(cues) == 28, len(cues)
    for first, count in cues:
        assert int(count) > 0 and int(first) + int(count) <= 17, (first, count)
    assert "event 1422435439 -> compact 0..1" in sound_data

    # Hook active: neutral ZR+X is the guard poke; a direction makes it the
    # shield tackle (Shield Tackle book). R is not guard.
    assert call_read_input(GUARD | X, X, GUARD, False) == INPUT_GUARD_POKE
    assert call_read_input(GUARD | X, X, GUARD, True) == INPUT_TACKLE
    assert call_read_input(GUARD | X, GUARD | X, GUARD, False) == INPUT_GUARD_POKE
    assert call_read_input(GUARD, GUARD, GUARD, False) == INPUT_GUARD
    assert call_read_input(GUARD | A, A, GUARD, False) == INPUT_COUNTER
    assert call_read_input(X, X, GUARD, False) == INPUT_MID
    assert call_read_input(R, R, GUARD, False) == WAIT
    assert call_read_input(R | X, R | X, GUARD, True) == INPUT_MID
    # Menu toggles: off restores original GU guard dash / original charge.
    assert call_read_input(GUARD | X, X, GUARD, True, shield_tackle=False) == INPUT_STEP
    assert call_read_input(GUARD | X, X, GUARD, False, shield_tackle=False) == INPUT_GUARD_POKE
    assert call_read_input(GUARD | X | A, X | A, GUARD, False, shield_charge=False) == INPUT_DASH
    assert call_read_input(GUARD | X | A, X | A, GUARD, False) == INPUT_SHIELD_RUN
    assert call_read_input(GUARD | X, X, GUARD, True, active_book=1) == INPUT_TACKLE
    assert call_read_input(GUARD | X, X, GUARD, False, active_book=1) == INPUT_GUARD_POKE
    assert call_read_input(GUARD | X, X, GUARD, True, active_book=1, shield_tackle=False) == INPUT_STEP
    # Hook inactive: keep upstream P13 behavior (R guards, R+X is guard dash).
    upstream_guard = R | WEAPON_R
    assert call_read_input(R, R, upstream_guard, False, False) == INPUT_GUARD
    assert call_read_input(R | X, X, upstream_guard, True, False) == INPUT_STEP
    assert call_read_input(ZR | X, X, upstream_guard, True, False) == INPUT_TACKLE

    cases = [
        dict(name="drawn R, native type 1", sprint=R, held=R, pressed=R, drawn=True,
             expect_held=0, expect_pressed=0),
        dict(name="drawn ZR, native type 1", sprint=R, held=ZR, pressed=ZR, drawn=True,
             expect_held=R | ZR | WEAPON_R, expect_pressed=R | ZR | WEAPON_R),
        dict(name="drawn ZR held, then X (no chord hiding), native type 1", sprint=R,
             held=ZR | X, previous=ZR, pressed=X, drawn=True,
             expect_held=R | ZR | WEAPON_R | X, expect_pressed=X),
        dict(name="drawn ZR, native type 2", sprint=ZR, held=ZR, pressed=ZR, drawn=True,
             expect_held=ZR | WEAPON_R, expect_pressed=ZR | WEAPON_R),
        dict(name="drawn R, native type 2", sprint=ZR, held=R, pressed=R, drawn=True,
             expect_held=0, expect_pressed=0),
        dict(name="sheathed R, native type 1", sprint=R, held=R, pressed=R, drawn=False,
             state=1, action=1, expect_held=R | ZR, expect_pressed=R | ZR),
        dict(name="sheathed ZR -> native R+X+A entry, type 1", sprint=R, held=ZR,
             pressed=ZR, drawn=False, state=1, action=1,
             expect_held=R | ZR | WEAPON_R | X | A,
             expect_pressed=R | ZR | WEAPON_R | X | A),
        dict(name="sheathed R, native type 2", sprint=ZR, held=R, pressed=R, drawn=False,
             state=1, action=1, expect_held=R | ZR, expect_pressed=R | ZR),
        dict(name="sheathed ZR -> native R+X+A entry, type 2", sprint=ZR, held=ZR,
             pressed=ZR, drawn=False, state=1, action=1,
             expect_held=ZR | WEAPON_R | X | A,
             expect_pressed=ZR | WEAPON_R | X | A),
        dict(name="drawn ZR+X+A chord, native type 1", sprint=R,
             held=ZR | X | A, pressed=ZR | X | A, drawn=True,
             expect_held=R | ZR | WEAPON_R | X | A,
             expect_pressed=R | ZR | WEAPON_R | X | A),
        dict(name="drawn both shoulders, native type 1", sprint=R,
             held=R | ZR, pressed=R | ZR, drawn=True,
             expect_held=R | ZR | WEAPON_R, expect_pressed=R | ZR | WEAPON_R),
        dict(name="long sword actor untouched", sprint=R, held=R | ZR, pressed=R | ZR,
             drawn=True, lance=False, expect_held=R | ZR, expect_pressed=R | ZR),
        dict(name="remote lancer untouched", sprint=R, held=R | ZR, pressed=R | ZR,
             drawn=True, local=False, expect_held=R | ZR, expect_pressed=R | ZR),
        dict(name="ZL+X+A arms scroll swap to blue", sprint=R,
             held=ZL | X | A, pressed=X | A, drawn=True,
             expect_held=0, expect_pressed=0, expect_book=0,
             expect_pending=1, expect_target=1),
        dict(name="air ZR+X+A buffers BLUE Shield Charge human cart", sprint=R,
             held=ZR | X | A, pressed=ZR | X | A, drawn=True, state=4,
             action=0, physics=2, active_book=1, shield_charge=True,
             expect_held=R | ZR | WEAPON_R | X | A,
             expect_pressed=R | ZR | WEAPON_R | X | A,
             expect_book=1, expect_charge_cart_actor=0x20000000),
        dict(name="native Dash landing action41 buffers Shield Charge", sprint=R,
             held=ZR | X | A, pressed=ZR | X | A, drawn=True, state=16,
             action=41, physics=0, active_book=1, shield_charge=True,
             expect_held=R | ZR | WEAPON_R | X | A,
             expect_pressed=R | ZR | WEAPON_R | X | A,
             expect_book=1, expect_charge_cart_actor=0x20000000),
        dict(name="landed guard chord buffers Shield Charge for flat combo", sprint=R,
             held=ZR | X | A, pressed=ZR | X | A, drawn=True, state=32,
             action=6, physics=0, active_book=1, shield_charge=True,
             expect_held=R | ZR | WEAPON_R | X | A,
             expect_pressed=R | ZR | WEAPON_R | X | A,
             expect_book=1, expect_charge_cart_actor=0x20000000),
        dict(name="air ZR+X+A keeps Dash when BLUE book selects dash", sprint=R,
             held=ZR | X | A, pressed=ZR | X | A, drawn=True, state=4,
             action=0, physics=2, active_book=1, shield_charge=False,
             expect_held=R | ZR | WEAPON_R | X | A,
             expect_pressed=R | ZR | WEAPON_R | X | A,
             expect_book=1, expect_charge_cart_actor=0),
    ]
    for case in cases:
        _, captured, _ = run_quest_input(case)
        buttons = captured["buttons"]
        assert captured["active_book"] == case.get("expect_book", 0), (
            f"{case['name']}: active book {captured['active_book']}"
        )
        assert captured["book_pending"] == case.get("expect_pending", 0), (
            f"{case['name']}: pending {captured['book_pending']}"
        )
        if case.get("expect_pending"):
            assert captured["book_target"] == case.get("expect_target", 0), (
                f"{case['name']}: target {captured['book_target']}"
            )
        if "expect_charge_cart_actor" in case:
            expected_cart_actor = case["expect_charge_cart_actor"]
            assert captured["charge_cart_actor"] == expected_cart_actor, (
                f"{case['name']}: charge cart actor "
                f"{captured['charge_cart_actor']:#x}"
            )
            if expected_cart_actor:
                assert captured["charge_cart_ttl"] == 180, (
                    f"{case['name']}: charge cart ttl "
                    f"{captured['charge_cart_ttl']}"
                )
        assert buttons[1] == case["expect_held"], (
            f"{case['name']}: held {buttons[1]:#x}, want {case['expect_held']:#x}"
        )
        assert buttons[3] == case["expect_pressed"], (
            f"{case['name']}: pressed {buttons[3]:#x}, want {case['expect_pressed']:#x}"
        )
        expected_prev = expected_remap(
            case.get("previous", 0), case["sprint"], case["drawn"],
            (not case["drawn"]) and case.get("state", 1) in (1, 2)
            and case.get("action", 1) <= 5 and not (case.get("air", 0) & 0x400)
            and (case.get("held", 0) & (X | A)) != (X | A),
        )
        assert buttons[2] == expected_prev, f"{case['name']}: previous {buttons[2]:#x}"
        held = case.get("held", 0)
        previous = case.get("previous", 0)
        other = X | A | 0x80 | Y | 0x200 | ZR | 0x400
        sheath_mode = case["drawn"] and (held & R) and not (held & other)
        new_r_press = sheath_mode and not (previous & R)
        if new_r_press:
            assert captured["sheath_wait"] == 1, f"{case['name']}: sheathe was not armed"
            assert captured["sheath_actor"] == 0x20000000, f"{case['name']}: wrong sheathe actor"
        elif not sheath_mode:
            assert captured["sheath_wait"] == 0, f"{case['name']}: sheathe was not cleared"
        print(f"PASS {case['name']}: held={buttons[1]:#x} pressed={buttons[3]:#x}")

    print(f"PASS read_input and {len(cases)} quest_input remap cases")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
