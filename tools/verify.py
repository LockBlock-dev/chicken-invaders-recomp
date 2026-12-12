#!/usr/bin/env python3
"""Verify the 4-TU natural-library linked ChickenInvaders.exe against shipped."""

import csv
import hashlib
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
BUILT = (
    sys.argv[1]
    if len(sys.argv) > 1
    else os.path.abspath(os.path.join(HERE, "..", "build", "ChickenInvaders.exe"))
)
SHIP = (
    sys.argv[2]
    if len(sys.argv) > 2
    else os.environ.get(
        "SHIP_EXE",
        os.path.abspath(os.path.join(HERE, "..", "ChickenInvaders.exe")),
    )
)
MANIFEST = os.path.join(HERE, "manifest.csv")


def parse_pe(buf):
    pe = struct.unpack_from("<I", buf, 0x3C)[0]
    nsec = struct.unpack_from("<H", buf, pe + 6)[0]
    opt = struct.unpack_from("<H", buf, pe + 20)[0]
    so = pe + 24 + opt
    secs = []
    for i in range(nsec):
        off = so + i * 40
        name = buf[off : off + 8].rstrip(b"\0").decode("ascii")
        vsz, rva, rsz, raw = struct.unpack_from("<IIII", buf, off + 8)
        secs.append((name, vsz, rva, rsz, raw, off))
    return pe, so, secs


def main():
    ship = open(SHIP, "rb").read()
    built = open(BUILT, "rb").read()
    ok = True

    print(
        f"Built : {BUILT} ({len(built)} B, sha256={hashlib.sha256(built).hexdigest()})"
    )
    print(f"Ship  : {SHIP} ({len(ship)} B, sha256={hashlib.sha256(ship).hexdigest()})")

    if len(built) != len(ship):
        print(f"FAIL: size {len(built)} != {len(ship)}")
        sys.exit(1)

    spe, sso, ssecs = parse_pe(ship)
    bpe, bso, bsecs = parse_pe(built)
    if [(s[:5]) for s in ssecs] != [(b[:5]) for b in bsecs]:
        print("FAIL: PE section table layout mismatch")
        sys.exit(1)

    # 1. Per-section byte diffs
    zero_sections = {".text", ".data", ".tls", ".rdata", ".edata", ".rsrc", ".reloc"}
    print("\nSection byte diffs:")
    for name, vsz, rva, rsz, raw, _ in ssecs:
        nd = sum(a != b for a, b in zip(ship[raw : raw + rsz], built[raw : raw + rsz]))
        tag = "EXACT" if nd == 0 else ("VOLATILE" if name == ".idata" else "DIFF")
        print(
            f"  {name:8s} raw=0x{raw:06x} size={rsz:7d} vsz={vsz:7d} diff={nd:5d}  [{tag}]"
        )
        if name in zero_sections and nd != 0:
            ok = False

    # 2. Check header diffs are strictly inside unused section-header reloc/linenum fields (+24..+35)
    hdr_allowed = set()
    for _, _, _, _, _, soff in ssecs:
        for k in range(24, 36):
            hdr_allowed.add(soff + k)
    hdr_diffs = [i for i in range(0x600) if ship[i] != built[i]]
    hdr_bad = [i for i in hdr_diffs if i not in hdr_allowed]
    print(
        f"  {'HDR':8s} raw=0x000000 size=   1536             diff={len(hdr_diffs):5d}  "
        f"[{'VOLATILE-SLACK' if not hdr_bad else 'FAIL:SEMANTIC'}]"
    )
    if hdr_bad:
        print(f"FAIL: semantic PE header diffs at {[hex(x) for x in hdr_bad[:16]]}")
        ok = False

    # 3. Compute exact semantic byte coverage and explicit volatile slack slots of .idata:
    #    - Semantic: IDT OFT/Name/FT + null terminator + DLL names + thunk tables + Hint/Name+NUL
    #    - Volatile ILINK32 uninitialized heap slack: IDT TimeDateStamp/ForwarderChain (+4..+11)
    #      and 1-byte alignment pad between a Hint/Name NUL terminator and the next Hint/Name entry.
    id_sec = [s for s in ssecs if s[0] == ".idata"][0]
    _, _, id_rva, id_rsz, id_raw, _ = id_sec
    id_semantic = set()
    id_volatile = set()
    hn_entries = []
    for idx in range(0, 64):
        doff = id_raw + idx * 20
        oft, ts, fwd, nm, ft = struct.unpack_from("<IIIII", ship, doff)
        # Null terminator descriptor is fully semantic (20 zero bytes)
        if oft == 0 and nm == 0 and ft == 0:
            for k in range(20):
                id_semantic.add(doff + k)
            break
        # OFT (+0..+3), Name (+12..+15), FT (+16..+19) are semantic; TS (+4..+7), Fwd (+8..+11) are volatile
        for k in (0, 1, 2, 3, 12, 13, 14, 15, 16, 17, 18, 19):
            id_semantic.add(doff + k)
        for k in range(4, 12):
            id_volatile.add(doff + k)
        # DLL name string + NUL
        nm_off = id_raw + (nm - id_rva)
        nm_end = ship.index(b"\0", nm_off)
        for k in range(nm_off, nm_end + 1):
            id_semantic.add(k)
        # Both OFT and FT thunk tables + Hint/Name entries (2-B hint + ASCII name + NUL)
        for tbl_rva in (oft, ft):
            if not tbl_rva:
                continue
            t_off = id_raw + (tbl_rva - id_rva)
            while True:
                ent = struct.unpack_from("<I", ship, t_off)[0]
                for k in range(4):
                    id_semantic.add(t_off + k)
                t_off += 4
                if ent == 0:
                    break
                if ent & 0x80000000:
                    continue
                hn_off = id_raw + (ent - id_rva)
                end = ship.index(b"\0", hn_off + 2)
                hn_entries.append((hn_off, end + 1))
                for k in range(hn_off, end + 1):
                    id_semantic.add(k)
    # 1-byte alignment pad immediately after a Hint/Name entry when followed 1 B later by next entry
    # (or 1-byte alignment pad on the final Hint/Name entry if odd length)
    hn_entries = sorted(set(hn_entries))
    for i, (start, end) in enumerate(hn_entries):
        if i + 1 < len(hn_entries):
            if hn_entries[i + 1][0] == end + 1:
                id_volatile.add(end)
        elif (end - start) & 1:
            id_volatile.add(end)
    id_diffs = [
        id_raw + i for i in range(id_rsz) if ship[id_raw + i] != built[id_raw + i]
    ]
    id_bad = [off for off in id_diffs if off in id_semantic or off not in id_volatile]
    if id_bad:
        print(f"FAIL: unexpected .idata diffs at {[hex(x) for x in id_bad[:16]]}")
        ok = False

    # 4. Normalized SHA-256 (zeroing ONLY the documented ILINK32 uninitialized heap slack
    #    slots in memory on BOTH shipped and built; does not modify files on disk)
    volatile_mask = hdr_allowed | id_volatile
    ship_norm = bytearray(ship)
    built_norm = bytearray(built)
    for off in volatile_mask:
        ship_norm[off] = 0
        built_norm[off] = 0
    sha_ship_norm = hashlib.sha256(ship_norm).hexdigest()
    sha_built_norm = hashlib.sha256(built_norm).hexdigest()

    # 5. Verify all 175 code_manifest.csv rows raw byte-exact at exact shipped VA
    text_sec = [s for s in ssecs if s[0] == ".text"][0]
    text_rva, text_raw = text_sec[2], text_sec[4]
    rows = list(csv.DictReader(open(MANIFEST)))
    exact_rows = 0
    bad_rows = []
    for r in rows:
        va = int(r["address"], 16)
        sz = int(r["size"], 0)
        off = text_raw + (va - (0x400000 + text_rva))
        if ship[off : off + sz] == built[off : off + sz]:
            exact_rows += 1
        else:
            bad_rows.append(r["function"])
    print(
        f"\nManifest rows (unmasked raw bytes at exact shipped VA): {exact_rows} / {len(rows)}"
    )
    if bad_rows:
        print(f"FAIL: non-exact rows: {bad_rows[:10]}")
        ok = False

    total_diff = sum(a != b for a, b in zip(ship, built))
    pct = 100.0 * (len(ship) - total_diff) / len(ship)
    print(
        f"Whole-file diff: {total_diff} / {len(ship)} B ({pct:.4f}% identical; "
        f"all {total_diff} B within {len(volatile_mask)} B ILINK32 volatile slack mask)"
    )
    print(f"Normalized SHA-256 (built): {sha_built_norm}")
    print(f"Normalized SHA-256 (ship ): {sha_ship_norm}")
    if sha_built_norm != sha_ship_norm:
        print("FAIL: normalized SHA-256 mismatch")
        ok = False
    if not ok:
        sys.exit(1)
    print(
        "EXE 4-TU VERIFICATION PASSED (0 semantic diffs, 175/175 raw byte-exact rows, normalized SHA-256 IDENTICAL)"
    )


if __name__ == "__main__":
    main()
