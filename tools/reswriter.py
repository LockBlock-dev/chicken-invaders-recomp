#!/usr/bin/env python3
r"""
reswriter.py — a byte-exact reconstruction of the Delphi 3 / C++Builder 3 IDE's
project-.res writer (the code that wrote <project>.res with the MAINICON pair).

Replaces the BRC32 + one-dword-patch pipeline: no resource compiler, no patch.
Everything below is derived from the measured inputs plus format semantics that
were corroborated against (1) the IDE binaries themselves, (2) Microsoft's
RESOURCEHEADER documentation, and (3) era/OSS implementations (windres).

WHY THE IDE'S WRITER, NOT BRC32
-------------------------------
BRC32 5.30 recomputes BITMAPINFOHEADER.biSizeImage of every RT_ICON payload
from DIB geometry (32x32x24bpp XOR+AND -> 0xC80).  The target .res carries
0xC00 — the .ico's own value — embedded verbatim.  Static analysis of
BCB.EXE / DELPHI32.EXE (both 1997-03-21) located the IDE's writer:

  * Classes TResFile / TResEntry (parents = System.TObject from VCL35.bpl),
    implementing the ToolsAPI TIResourceFile / TIResourceEntry interfaces
    (documented in SOURCE/VCL/EDITINTF.PAS: "NOTE: The 'MAINICON' entry and
    related entries should not be modified as these are maintained by
    Delphi").
  * TResEntry.Create (BCB.EXE VA 0x411b4c / DELPHI32.EXE 0x42dc80):
        Self.Flags      := $1010;                    // default memory flags
        Self.LanguageId := GetUserDefaultLangID;      // kernel32 import
  * TResFile.WriteIcon (VA 0x412574): parses the TIcon.SaveToStream buffer
    (= .ico file format), seeks to each ICONDIRENTRY.dwImageOffset, reads
    dwBytesInRes bytes and stores them VERBATIM as RT_ICON record number
    NextID (TResFile.Create sets NextID := 1); builds the RT_GROUP_ICON
    payload (GRPICONDIR) from the ICONDIR + ICONDIRENTRYs, taking
    wPlanes/wBitCount from the payload DIB header (biPlanes/biBitCount) and
    nID from the icon's assigned ID; creates the group entry named MAINICON.
  * TResFile save loop (VA 0x412d64): writes a static 32-byte preamble
    (measured in both binaries: BCB DATA@0x5c34cc, DELPHI32 DATA@0x51b580,
    = 00 00 00 00 20 00 00 00 ff ff 00 00 ff ff 00 00 + 16 zero bytes),
    then each TResEntry via WriteToStream (VA 0x411f84).
  * The calling code lives in MODULES.PAS ("D:\Presto\app\UI\MODULES.PAS"):
    ResName := ChangeFileExt(ProjectName, '.res'); load it if present; if
    FindEntry(14,'MAINICON') = nil then build the group from the IDE's own
    PROJECTICON resource.  Project Options' icon page goes through
    DeleteIconGroup('MAINICON') + WriteIcon('MAINICON', stream).

RECORD FRAMING (TResEntry.WriteToStream, corroborated by Microsoft's
RESOURCEHEADER doc: https://learn.microsoft.com/en-us/windows/win32/menurc/resourceheader)

    DWORD DataSize        size of the payload that follows the header
    DWORD HeaderSize      = 8 + len(type field) + len(name field) + pad + 16
    TYPE  ordinal: WORD 0xFFFF + WORD ordinal    (any value < 0x10000)
          string : UTF-16LE chars + terminating 0 WORD (no padding inside)
    NAME  same encoding
    <zero padding to DWORD boundary>              (WORD of padding allowed
                                                   after NAME per MS doc)
    DWORD DataVersion     0
    WORD  MemoryFlags     MOVEABLE 0x0010 | PURE 0x0020 | PRELOAD 0x0040 |
                          DISCARDABLE 0x1000   (MS RESOURCEHEADER doc)
    WORD  LanguageId
    DWORD Version         0
    DWORD Characteristics 0
    <payload bytes>
    <zero padding to DWORD boundary>

THE FOUR RECORDS (order = TResFile creation order = BRC32 .rc order):

  1. RT_ICON        ordinal name 1   flags $1010  lang $0809  payload=ico[22:]
  2. RT_GROUP_ICON  name "MAINICON"  flags $1030  lang $0809  payload=GRPICONDIR
  3. RT_RCDATA      name "TFORM1"    flags $0030  lang $0000  payload=TFORM1.bin
  4. RT_RCDATA      name "TFORM2"    flags $0030  lang $0000  payload=TFORM2.bin

Flag provenance, honestly:
  $1010 (MOVEABLE|DISCARDABLE)  — measured TResEntry.Create default in both
      IDE binaries; also the windres manual's default for ICON, and BRC32's
      measured output for RT_ICON.
  $1030 (MOVEABLE|PURE|DISCARDABLE) — the era rc-compiler framing for
      RT_GROUP_ICON (BRC32 measured; binutils' windres generic default is
      MOVEABLE|PURE|DISCARDABLE too).  NOTE: a *fresh* TResEntry would carry
      the $1010 default — the D3/BCB3 IDE only emits $1030 for a group icon
      that it loaded from a .res already framed that way (TResEntry's load
      path preserves MemoryFlags/LanguageId verbatim), which is exactly the
      round-trip this file reconstructs.
  $0030 (MOVEABLE|PURE) — the era rc-compiler framing for RCDATA (BRC32
      measured with no attributes; these records came from the compiler's
      `#pragma resource "*.dfm"` embedding in the original build, language 0).
  lang $0809 — the IDE stamps GetUserDefaultLangID at TResEntry.Create; the
      original build machine's default language was LANG_ENGLISH/
      SUBLANG_ENGLISH_UK (0x0809).  This is an environment input, so it is
      a named parameter below (ICON_LANGID), not a magic number.

Documented divergence, IDE algorithm vs this writer (both flagged, both
with input-derived replacements):
  * GRPICONDIRENTRY.bReserved (byte 3): the IDE's WriteIcon never writes it
    (the group buffer comes from plain GetMem — uninitialized), so the IDE
    would emit heap garbage there.  Every rc compiler derives it from the
    input: BRC32 copies the .ico's ICONDIRENTRY.bReserved (its output
    differs from the target in exactly one byte, the RT_ICON biSizeImage —
    so BRC32's group byte 3 provably equals the .ico's).  We copy it from
    the .ico too; our MAINICON.ico carries 0x41 there (a non-standard
    .ico, but it is the real input the target was built from).
  * wPlanes/wBitCount: the IDE reads them from the payload DIB header; BRC32
    copies the ICONDIRENTRY fields.  For this .ico both agree (1/24), and the
    writer asserts the agreement.

USAGE
    python3 reswriter.py <MAINICON.ico> <TFORM1.bin> <TFORM2.bin> <out.res>
    (paths default to the copies in this directory, out defaults to out.res)
"""

import struct
import sys

# ---------------------------------------------------------------- constants
# 32-byte .res preamble: a null resource record (DataSize=0, HeaderSize=0x20,
# type/name = ordinal 0, all remaining header fields 0).  Byte-for-byte the
# static constant compiled into both IDEs (BCB.EXE DATA@0x5c34cc,
# DELPHI32.EXE DATA@0x51b580) and the first 32 bytes BRC32 emits.
PREAMBLE = bytes.fromhex(
    "00000000"  # DataSize       = 0
    "20000000"  # HeaderSize     = 0x20
    "ffff0000"  # TYPE           = ordinal 0
    "ffff0000"  # NAME           = ordinal 0
    "00000000"  # DataVersion    = 0
    "0000"  # MemoryFlags    = 0
    "0000"  # LanguageId     = 0
    "00000000"  # Version        = 0
    "00000000"  # Characteristics = 0
)

# Resource type numbers (Win32, < 256 => ordinal-encoded in the record).
RT_ICON = 3  # Borland/MS predefined type number
RT_GROUP_ICON = 14
RT_RCDATA = 10

# MemoryFlags — bit values per Microsoft RESOURCEHEADER documentation:
#   MOVEABLE 0x0010, PURE 0x0020, PRELOAD 0x0040, DISCARDABLE 0x1000
# Per-record values: see the docstring above for the provenance of each.
MEMFLAGS_ICON = 0x1010  # MOVEABLE | DISCARDABLE          (TResEntry default)
MEMFLAGS_GROUP_ICON = 0x1030  # MOVEABLE | PURE | DISCARDABLE   (era rc framing)
MEMFLAGS_RCDATA = 0x0030  # MOVEABLE | PURE                (era rc framing)

# The IDE stamps every freshly created TResEntry with
# GetUserDefaultLangID(); the original build machine reported
# LANG_ENGLISH/SUBLANG_ENGLISH_UK = 0x0809.  Environment input, not format.
ICON_LANGID = 0x0809
RCDATA_LANGID = 0x0000  # the form RCDATA records carry language 0

GROUP_ICON_NAME = "MAINICON"  # the Delphi IDE's project icon-group name
# (ToolsAPI doc: "the 'MAINICON' entry ... is
# maintained by Delphi")


# ------------------------------------------------------------ .ico handling
def parse_ico(data: bytes) -> dict:
    """Parse the .ico container the way TResFile.WriteIcon does."""
    if len(data) < 22:
        raise ValueError("ico too small")
    reserved, ico_type, count = struct.unpack_from("<HHH", data, 0)
    if reserved != 0 or ico_type != 1:
        raise ValueError(
            "not an icon file (reserved=%#x type=%#x)" % (reserved, ico_type)
        )
    if count != 1:
        raise ValueError("expected exactly 1 image in the .ico, got %d" % count)
    (width, height, colors, bres, planes, bitcount, bytes_in_res, image_offset) = (
        struct.unpack_from("<BBBBHHII", data, 6)
    )
    payload = data[image_offset : image_offset + bytes_in_res]
    if len(payload) != bytes_in_res:
        raise ValueError(
            "ico claims %d payload bytes at %d, only %d present"
            % (bytes_in_res, image_offset, len(payload))
        )
    # BITMAPINFOHEADER of the image (DIB payload starts with it)
    bi_size, bi_width, bi_height, bi_planes, bi_bitcount = struct.unpack_from(
        "<IiiHH", payload, 0
    )
    if bi_size != 40:
        raise ValueError("payload is not a BITMAPINFOHEADER DIB (biSize=%d)" % bi_size)
    return {
        "dir": data[0:6],  # ICONDIR, copied verbatim into the group
        "width": width,
        "height": height,
        "colors": colors,
        "breserved": bres,  # .ico ICONDIRENTRY byte 3
        "planes": planes,
        "bitcount": bitcount,
        "bytes_in_res": bytes_in_res,
        "image_offset": image_offset,
        "payload": payload,
        "dib_planes": bi_planes,
        "dib_bitcount": bi_bitcount,
    }


def build_grpicondir(ico: dict, icon_id: int) -> bytes:
    """GRPICONDIR exactly as TResFile.WriteIcon builds it:
    6-byte ICONDIR verbatim + one 14-byte GRPICONDIRENTRY:
      +0..2  bWidth/bHeight/bColorCount  <- ICONDIRENTRY
      +3     bReserved                   <- IDE leaves this uninitialized
              (GetMem); rc compilers copy the .ico's byte — we do the
              latter (input-derived, matches the target and BRC32)
      +4/+6  wPlanes/wBitCount            <- payload DIB biPlanes/biBitCount
              (IDE behaviour; asserted equal to the ICONDIRENTRY fields)
      +8     dwBytesInRes                 <- ICONDIRENTRY
      +12    nID                         <- the assigned RT_ICON id
    """
    assert (
        ico["planes"] == ico["dib_planes"] and ico["bitcount"] == ico["dib_bitcount"]
    ), (
        "ICONDIRENTRY planes/bits (%d/%d) != DIB (%d/%d); the IDE-vs-rc "
        "derivation differs here and the output would not be byte-exact"
        % (ico["planes"], ico["bitcount"], ico["dib_planes"], ico["dib_bitcount"])
    )
    entry = struct.pack(
        "<BBBBHHIH",
        ico["width"],
        ico["height"],
        ico["colors"],
        ico["breserved"],
        ico["dib_planes"],
        ico["dib_bitcount"],
        ico["bytes_in_res"],
        icon_id,
    )
    return ico["dir"] + entry  # 6 + 14 = 20 bytes


# ------------------------------------------------------------ record writer
def type_or_name_field(value) -> bytes:
    """TYPE/NAME field: ordinal -> WORD 0xFFFF + WORD; string -> UTF-16LE
    including the terminating NUL WORD.  (TResEntry.WriteTypeOrName @0x411ee8,
    identical to MS's Name-or-Ordinal rule.)"""
    if isinstance(value, int):
        assert 0 <= value < 0x10000
        return struct.pack("<HH", 0xFFFF, value)
    raw = value.encode("utf-16-le") + b"\x00\x00"
    assert len(raw) % 4 == 2 or len(raw) % 2 == 0  # always WORD-aligned data
    return raw


def align4(buf: bytearray) -> None:
    """TResFile.Align4 @0x411f50: append (pos % 4) ZERO bytes."""
    buf.extend(b"\x00" * ((-len(buf)) % 4))


def write_record(
    buf: bytearray,
    rtype,
    rname,
    memflags: int,
    langid: int,
    payload: bytes,
    dataversion: int = 0,
    version: int = 0,
    characteristics: int = 0,
) -> None:
    """One .res record, byte-identical to TResEntry.WriteToStream @0x411f84."""
    start = len(buf)
    buf.extend(struct.pack("<I", len(payload)))  # DataSize
    hsize_pos = len(buf)
    buf.extend(struct.pack("<I", 0))  # HeaderSize placeholder
    buf.extend(type_or_name_field(rtype))  # TYPE
    buf.extend(type_or_name_field(rname))  # NAME
    align4(buf)  # DWORD-align the tail
    header_start = start + 8  # HeaderSize counts from
    buf.extend(
        struct.pack(
            "<IHHII",  # the record start, i.e.
            dataversion,
            memflags,
            langid,
            version,  # includes DataSize+
            characteristics,
        )
    )  # HeaderSize themselves
    header_size = len(buf) - header_start + 8
    struct.pack_into("<I", buf, hsize_pos, header_size)
    buf.extend(payload)  # payload VERBATIM
    align4(buf)  # inter-record padding


# ------------------------------------------------------------------- driver
def build_res(
    ico_path: str, rcdata_paths, out_path: str, icon_langid: int = ICON_LANGID
) -> bytes:
    ico = parse_ico(open(ico_path, "rb").read())

    out = bytearray()
    out.extend(PREAMBLE)  # TResFile save-loop
    # writes this first
    # record 1: RT_ICON ordinal 1 — payload VERBATIM (biSizeImage preserved)
    icon_id = 1  # TResFile.NextID init
    write_record(out, RT_ICON, icon_id, MEMFLAGS_ICON, icon_langid, ico["payload"])

    # record 2: RT_GROUP_ICON "MAINICON" — GRPICONDIR derived above
    write_record(
        out,
        RT_GROUP_ICON,
        GROUP_ICON_NAME,
        MEMFLAGS_GROUP_ICON,
        icon_langid,
        build_grpicondir(ico, icon_id),
    )

    # records 3..: RCDATA, one per form file, verbatim payloads
    for p in rcdata_paths:
        data = open(p, "rb").read()
        name = p.rsplit("/", 1)[-1].rsplit(".", 1)[0].upper()  # TFORM1 / TFORM2
        write_record(out, RT_RCDATA, name, MEMFLAGS_RCDATA, RCDATA_LANGID, data)

    blob = bytes(out)
    verify_structure(blob, ico, [open(p, "rb").read() for p in rcdata_paths])
    if out_path:
        open(out_path, "wb").write(blob)
    return blob


def verify_structure(blob: bytes, ico: dict, rcdata_payloads) -> None:
    """Walk the produced file exactly like a consumer (cvtres/ILINK32) and
    assert the expected structure: 32-byte preamble + 4 records with the
    expected types, names, flags, languages and payload identity."""
    assert blob[:32] == PREAMBLE
    expected = [
        (RT_ICON, 1, MEMFLAGS_ICON, 0x0809, ico["payload"]),
        (RT_GROUP_ICON, "MAINICON", MEMFLAGS_GROUP_ICON, 0x0809, None),
        (RT_RCDATA, "TFORM1", MEMFLAGS_RCDATA, 0x0000, rcdata_payloads[0]),
        (RT_RCDATA, "TFORM2", MEMFLAGS_RCDATA, 0x0000, rcdata_payloads[1]),
    ]
    off, seen = 32, 0
    while off < len(blob):
        dsize, hsize = struct.unpack_from("<II", blob, off)
        assert hsize >= 0x20 and hsize % 4 == 0, "bad HeaderSize"

        def read_id(o):
            w = struct.unpack_from("<H", blob, o)[0]
            if w == 0xFFFF:
                return struct.unpack_from("<H", blob, o + 2)[0], o + 4
            e = o
            while struct.unpack_from("<H", blob, e)[0] != 0:  # walk in WCHAR steps
                e += 2
            return blob[o:e].decode("utf-16-le"), e + 2

        rtype, o = read_id(off + 8)
        rname, o = read_id(o)
        o = (o + 3) & ~3
        dver, flags, lang, ver, chars = struct.unpack_from("<IHHII", blob, o)
        assert dver == 0 and ver == 0 and chars == 0
        data_off = off + hsize
        payload = blob[data_off : data_off + dsize]
        et, en, ef, el, ep = expected[seen]
        assert rtype == et and rname == en, (rtype, rname)
        assert flags == ef and lang == el, (hex(flags), hex(lang))
        if ep is not None:
            assert payload == ep
        if et == RT_ICON:
            got = struct.unpack_from("<I", payload, 20)[0]  # biSizeImage
            want = struct.unpack_from("<I", ico["payload"], 20)[0]
            assert got == want, (
                "RT_ICON biSizeImage not embedded verbatim "
                "(%#x != %#x) — did someone add a recompute?" % (got, want)
            )
        off = (data_off + dsize + 3) & ~3
        seen += 1
    assert seen == 4, "expected exactly 4 records, saw %d" % seen
    assert off == len(blob)


def main(argv):
    here = "/".join(argv[0].replace(chr(92), "/").rsplit("/")[:-1]) or "."
    ico = argv[1] if len(argv) > 1 else here + "/MAINICON.ico"
    f1 = argv[2] if len(argv) > 2 else here + "/TFORM1.bin"
    f2 = argv[3] if len(argv) > 3 else here + "/TFORM2.bin"
    outp = argv[4] if len(argv) > 4 else here + "/out.res"
    blob = build_res(ico, [f1, f2], outp)
    print(
        "%s: %d bytes, 4 records (RT_ICON 1, RT_GROUP_ICON MAINICON, "
        "RT_RCDATA TFORM1, RT_RCDATA TFORM2)" % (outp, len(blob))
    )


if __name__ == "__main__":
    main(sys.argv)
