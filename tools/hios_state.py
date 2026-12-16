#!/usr/bin/env python3
"""Extract the pinned ClassPad profile or decode relocated/original HIOS RAM.

No ROM required for CI. A user-supplied 7002 dump is required for a real
ROM comparison; never distribute the reference firmware or RAM captures.
"""
import argparse
import hashlib
import json
import struct
from pathlib import Path

PROFILE = Path(__file__).resolve().parents[1] / "uitron/classpad-7002-profile.json"
KEYS = ("task", "static_task", "priority", "flag", "sem", "mbx", "mbf",
        "mpl", "mpf", "cyc", "alm")
PTRS = {"syscb": 0x3c, "ready_priority": 0x40, "ready_queue": 0x44,
        "tcb": 0x48, "flag": 0x64, "flagattr": 0x68, "sem": 0x6c,
        "semattr": 0x70, "timer": 0x9c}
RELOCATED_CONFIG = 0x11a8
INVALID = 0xffffffff

class Memory:
    def __init__(self, data, base):
        self.data, self.base = data, base

    def get(self, a, fmt):
        off = a - self.base
        fmt = ">" + fmt
        if not 0 <= off <= len(self.data) - struct.calcsize(fmt):
            raise ValueError(f"address {a:#x} outside dump")
        result = struct.unpack_from(fmt, self.data, off)
        return result[0] if len(result) == 1 else result

def extract(mem, sysmt):
    return {"limits": dict(zip(KEYS, mem.get(sysmt + 8, "11h"))),
            "addresses": {k: mem.get(sysmt + off, "I") for k, off in PTRS.items()},
            "kernel_mask": mem.get(sysmt, "I"),
            "tick_numerator": mem.get(sysmt + 0x1c0, "I"),
            "tick_denominator": mem.get(sysmt + 0x1c4, "I")}

def rom_profile(path):
    data = path.read_bytes()
    expected = json.loads(PROFILE.read_text())
    digest = hashlib.sha256(data).hexdigest()
    if digest != expected["firmware_sha256"]:
        raise ValueError("firmware hash differs from pinned 7002 reference")
    out = extract(Memory(data, 0), expected["sysmt_file_offset"])
    for k in out:
        if out[k] != expected[k]:
            raise ValueError(f"SYSMT {k} differs from profile")
    return expected

def decode(mem, profile):
    """Normalize absolute addresses to task IDs; fail on corrupted lists."""
    a, lim = profile["addresses"], profile["limits"]
    if not 0 < lim["task"] <= 4096 or not 0 < lim["priority"] <= 255:
        raise ValueError("implausible SYSMT limits")
    if any(not 0 <= lim[k] <= 4096 for k in ("sem", "flag")):
        raise ValueError("implausible object limits")

    def task_id(ptr, offset=0):
        index, rem = divmod(ptr - a["tcb"] - offset, 64)
        if rem or not 1 <= index <= lim["task"]:
            raise ValueError(f"invalid TCB link {ptr:#x}")
        return index

    def queue(head, offset=0, union_tail=False):
        result, visited = [], set()
        ptr = mem.get(head, "I")
        prev = head
        while ptr != head:
            i = task_id(ptr, offset)
            if i in visited:
                raise ValueError(f"cycle without sentinel at {head:#x}")
            visited.add(i)
            if mem.get(ptr + 4, "I") != prev:
                raise ValueError(f"broken prev link in task {i}")
            result.append(i)
            prev, ptr = ptr, mem.get(ptr, "I")
        if (result or not union_tail) and mem.get(head + 4, "I") != prev:
            raise ValueError(f"broken tail at {head:#x}")
        return result

    # Only the configured priority range is meaningful. ROM has overlapping
    # unused bitmap words, ready queue zero and slot-zero TCB storage.
    ready = {}
    for p in range(1, lim["priority"] + 1):
        ids = queue(a["ready_queue"] + 8 * p)
        bit = mem.get(a["ready_priority"] + 4 * (p // 32), "I") & (0x80000000 >> (p % 32))
        if bool(ids) != bool(bit):
            raise ValueError(f"ready bitmap mismatch for priority {p}")
        if ids:
            ready[str(p)] = ids
    objects = {}
    for k in ("sem", "flag"):
        objs = {}
        for i in range(1, lim[k] + 1):
            attr = mem.get(a[k + "attr"] + i, "B")
            if attr & 0x80:
                continue
            h = a[k] + 16 * i
            ids = queue(h, union_tail=k == "sem")
            obj = {"attr": attr, "waiters": ids}
            if k == "sem":
                obj.update(count=0 if ids else mem.get(h + 4, "I"),
                           maximum=mem.get(h + 8, "I"))
            else:
                obj["pattern"] = mem.get(h + 8, "I")
            objs[str(i)] = obj
        objects[k] = objs
    timer = queue(a["timer"], offset=32)
    timeout = []
    total = 0
    for i in timer:
        total += mem.get(a["tcb"] + 64 * i + 40, "I")
        timeout.append({"task": i, "remaining": total})
    tasks = {}
    for i in range(1, lim["task"] + 1):
        h = a["tcb"] + 64 * i
        status = mem.get(h + 12, "I")
        if not status:
            continue
        tasks[str(i)] = {"status": status, "initial_priority": mem.get(h + 9, "B"),
                         "priority": mem.get(h + 10, "H"),
                         "base_priority": mem.get(h + 50, "B"),
                         "activation_count": mem.get(h + 49, "B"),
                         "wake_count": status & 15, "suspend_count": (status >> 4) & 15}
    running = mem.get(a["syscb"], "I")
    return {"tasks": tasks, "ready": ready, **objects, "timeouts": timeout,
            "current": 0 if running in (0, INVALID) else task_id(running)}

def number(s):
    return int(s, 0)

def main():
    p = argparse.ArgumentParser(description=__doc__)
    sub = p.add_subparsers(dest="action", required=True)
    ref = sub.add_parser("profile")
    ref.add_argument("rom", type=Path)
    snap = sub.add_parser("snapshot")
    snap.add_argument("ram", type=Path)
    snap.add_argument("--base", type=number, required=True,
                      help="guest virtual address corresponding to dump byte zero")
    mode = snap.add_mutually_exclusive_group(required=True)
    mode.add_argument("--original", action="store_true")
    mode.add_argument("--table-base", type=number,
                      help="address of relocated ui_hios (nm kernel.elf)")
    compare = sub.add_parser("compare")
    compare.add_argument("reference", type=Path)
    compare.add_argument("replacement", type=Path)
    a = p.parse_args()
    if a.action == "profile":
        result = rom_profile(a.rom)
    elif a.action == "snapshot":
        mem = Memory(a.ram.read_bytes(), a.base)
        profile = (json.loads(PROFILE.read_text()) if a.original else
                   extract(mem, a.table_base + RELOCATED_CONFIG))
        result = decode(mem, profile)
    else:
        ref, new = (json.loads(x.read_text()) for x in (a.reference, a.replacement))
        different = {k: {"reference": ref.get(k), "replacement": new.get(k)}
                     for k in sorted(ref.keys() | new.keys()) if ref.get(k) != new.get(k)}
        print(json.dumps({"equal": not different, "differences": different}, indent=2))
        return 1 if different else 0
    print(json.dumps(result, indent=2, sort_keys=True))
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
