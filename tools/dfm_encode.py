#!/usr/bin/env python3
"""
dfm_encode.py - Borland textual DFM  ->  binary DFM (TPF0) encoder.

Pure Python 3, stdlib only.  The inverse of dfm_decode.py: it parses a
textual .dfm (Borland syntax) and emits the TWriter/TComponent.WriteState
component stream byte-for-byte, with NO canonicalization:

  * property order is preserved exactly as written (no sorting/dedup),
  * object nesting is preserved,
  * string bytes are the file's literal bytes (latin-1 codepoint == byte),
  * integer width is DERIVED, not stored: TWriter.WriteInteger's rule
        -128..127 -> vaInt8,  -32768..32767 -> vaInt16,  else vaInt32
    (verified: all 20 integers in res/TFORM1.bin and res/TFORM2.bin follow
    exactly this rule -- see test_all.py's INT_WIDTH check),
  * every other byte (signature, the two 0x00 terminators per object,
    the type bytes) is TPF0 format semantics.

Emitted stream (identical to what dfm_decode.py expects):

  "TPF0" root-object
  object  := shortstr(class) shortstr(name) props children 0x00
  props   := ( shortstr(propname) typedvalue )* 0x00
  children:= ( object )*                      -- no list-begin marker
  shortstr := u8 length + raw latin-1 bytes

Text grammar (the Borland subset that the two shipped forms need; anything
outside it is a hard error -- the encoder never guesses bytes):

  dfm    := object EOF
  object := 'object' name ':' class prop* child* 'end'
  prop   := name '=' value
  value  := integer | 'True' | 'False' | pascal-string | ident | set
  set    := '[' [ ident (',' ident)* ] ']'
  pascal-string := ('...' with '' escapes | #NNN)+   -- parts concatenated

Deliberately NOT supported (each would emit bytes no shipped file proves):
  'inherited'/'inline' root/child prefixes (ffInherited/ffInline),
  comments, hex ints ($XX), multiple roots.  Nothing in res/TFORM{1,2}.bin
  needs them.

USAGE
  python3 dfm_encode.py IN.dfm [OUT.bin] [--expect GOLDEN.bin]
      --expect  after encoding, byte-compare against GOLDEN.bin; on any
                difference print the first differing offset and exit 1.
                (Transition-period self-assert for the Makefile res stage.)
      -         reads stdin / writes stdout.
"""

import sys

# TValueType (Borland Classes.pas order)
(
    vaNull,
    vaList,
    vaInt8,
    vaInt16,
    vaInt32,
    vaExtended,
    vaString,
    vaIdent,
    vaFalse,
    vaTrue,
    vaBinary,
    vaSet,
    vaLString,
    vaNil,
    vaCollection,
    vaSingle,
    vaCurrency,
    vaDate,
    vaWString,
    vaInt64,
    vaUTF8String,
    vaDouble,
) = range(22)

SIGNATURE = b"TPF0"
MAX_SHORTSTR = 255


class DFMSyntaxError(Exception):
    def __init__(self, msg, line, col):
        super().__init__("line %d, col %d: %s" % (line, col, msg))


class IntVal:
    __slots__ = ("value",)

    def __init__(self, value):
        self.value = value

    def __eq__(self, other):
        return isinstance(other, IntVal) and self.value == other.value

    def __repr__(self):
        return "IntVal(%d)" % self.value


class StrVal:
    __slots__ = ("value",)

    def __init__(self, value):
        self.value = value

    def __eq__(self, other):
        return isinstance(other, StrVal) and self.value == other.value

    def __repr__(self):
        return "StrVal(%r)" % self.value


class IdentVal:
    __slots__ = ("value",)

    def __init__(self, value):
        self.value = value

    def __eq__(self, other):
        return isinstance(other, IdentVal) and self.value == other.value

    def __repr__(self):
        return "IdentVal(%r)" % self.value


class BoolVal:
    __slots__ = ("value",)

    def __init__(self, value):
        self.value = value

    def __eq__(self, other):
        return isinstance(other, BoolVal) and self.value == other.value


class SetVal:
    __slots__ = ("items",)

    def __init__(self, items):
        self.items = items

    def __eq__(self, other):
        return isinstance(other, SetVal) and self.items == other.items


class Prop:
    __slots__ = ("name", "value")

    def __init__(self, name, value):
        self.name, self.value = name, value


class Object:
    __slots__ = ("name", "cls", "props", "children")

    def __init__(self, name, cls):
        self.name, self.cls = name, cls
        self.props, self.children = [], []


# ---------------------------------------------------------------- tokenizer
KEYWORDS = {"object", "end", "inherited", "inline"}


class Token:
    __slots__ = ("kind", "text", "line", "col")

    def __init__(self, kind, text, line, col):
        self.kind, self.text, self.line, self.col = kind, text, line, col


def tokenize(src):
    """src: str (latin-1-decoded text). Yields Token objects.
    kinds: kw, ident, number, string, punct, eof."""
    i, n = 0, len(src)
    line, col = 1, 1

    def adv(k=1):
        nonlocal i, line, col
        for _ in range(k):
            if i < n and src[i] == "\n":
                line += 1
                col = 1
            else:
                col += 1
            i += 1

    while i < n:
        c = src[i]
        if c in " \t\r\n":
            adv()
            continue
        if c == "#":  # #NNN char code (decimal, Pascal)
            sl, sc = line, col
            adv()
            j = i
            while j < n and src[j].isdigit():
                j += 1
            if j == i:
                raise DFMSyntaxError("empty #NNN char code", sl, sc)
            num = int(src[i:j])
            adv(j - i)
            if not 0 <= num <= 255:
                raise DFMSyntaxError(
                    "char code #%d out of byte range 0..255" % num, sl, sc
                )
            yield Token("charcode", chr(num), sl, sc)
            continue
        if c == "'":  # quoted literal, '' escapes a quote
            sl, sc = line, col
            adv()
            buf = []
            while True:
                if i >= n:
                    raise DFMSyntaxError("unterminated string literal", sl, sc)
                ch = src[i]
                if ch == "'":
                    if i + 1 < n and src[i + 1] == "'":
                        buf.append("'")
                        adv(2)
                        continue
                    adv()
                    break
                buf.append(ch)
                adv()
            yield Token("string", "".join(buf), sl, sc)
            continue
        if c.isalpha() or c == "_":
            sl, sc = line, col
            j = i
            while j < n and (src[j].isalnum() or src[j] in "_."):
                j += 1
            word = src[i:j]
            adv(j - i)
            if word.lower() in KEYWORDS:
                yield Token("kw", word.lower(), sl, sc)
            else:
                yield Token("ident", word, sl, sc)
            continue
        if c.isdigit() or (c == "-" and i + 1 < n and src[i + 1].isdigit()):
            sl, sc = line, col
            j = i + 1
            while j < n and src[j].isdigit():
                j += 1
            word = src[i:j]
            adv(j - i)
            yield Token("number", word, sl, sc)
            continue
        if c in "=:,[]":
            yield Token("punct", c, line, col)
            adv()
            continue
        raise DFMSyntaxError("unexpected character %r" % c, line, col)

    yield Token("eof", "", line, col)


# -------------------------------------------------------------------- parser
class Parser:
    def __init__(self, tokens):
        self.toks = list(tokens)
        self.i = 0

    def peek(self):
        return self.toks[self.i]

    def next(self):
        t = self.toks[self.i]
        self.i += 1
        return t

    def err(self, msg, tok=None):
        t = tok or self.peek()
        raise DFMSyntaxError("%s (got %s %r)" % (msg, t.kind, t.text), t.line, t.col)

    def expect(self, kind, text=None):
        t = self.next()
        if t.kind != kind or (text is not None and t.text != text):
            self.err("expected %s %r" % (kind, text), t)
        return t

    def parse_object(self):
        t = self.next()
        if t.kind == "kw" and t.text in ("inherited", "inline"):
            self.err(
                "'%s' DFM prefixes (ffInherited/ffInline) are not "
                "exercised by any shipped byte stream; refusing to "
                "guess their encoding" % t.text,
                t,
            )
        if not (t.kind == "kw" and t.text == "object"):
            self.err("expected 'object'", t)
        name = self.expect("ident").text
        self.expect("punct", ":")
        cls = self.expect("ident").text
        obj = Object(name, cls)
        seen_child = False
        while True:
            t = self.peek()
            if t.kind == "kw" and t.text == "end":
                self.next()
                return obj
            if t.kind == "kw" and t.text == "object":
                if seen_child is False:
                    seen_child = True
                obj.children.append(self.parse_object())
                continue
            if t.kind == "ident":
                if seen_child:
                    self.err(
                        "property after child object (Borland textual "
                        "DFM requires all properties before children)"
                    )
                pname = self.next().text
                self.expect("punct", "=")
                obj.props.append(Prop(pname, self.parse_value()))
                continue
            self.err('expected property, "object" or "end"')

    def parse_value(self):
        t = self.peek()
        if t.kind == "number":
            self.next()
            return IntVal(int(t.text))
        if t.kind == "string" or t.kind == "charcode":
            parts = []
            while self.peek().kind in ("string", "charcode"):
                parts.append(self.next().text)
            return StrVal("".join(parts))
        if t.kind == "ident":
            self.next()
            if t.text == "True":
                return BoolVal(True)
            if t.text == "False":
                return BoolVal(False)
            return IdentVal(t.text)
        if t.kind == "punct" and t.text == "[":
            self.next()
            items = []
            while True:
                t = self.peek()
                if t.kind == "punct" and t.text == "]":
                    self.next()
                    return SetVal(items)
                if t.kind == "ident":
                    self.next()
                    items.append(t.text)
                    if self.peek().kind == "punct" and self.peek().text == ",":
                        self.next()
                    continue
                self.err("bad set syntax: expected ident or ]")
        self.err("expected a value")

    def parse_root(self):
        obj = self.parse_object()
        t = self.peek()
        if t.kind != "eof":
            self.err("trailing tokens after root object")
        return obj


def parse(text):
    """text: str (decode the file as latin-1 first). -> Object tree."""
    return Parser(tokenize(text)).parse_root()


# -------------------------------------------------------------------- writer
def w_shortstr(out, s):
    raw = s.encode("latin-1")  # every char must be one byte
    if len(raw) > MAX_SHORTSTR:
        raise ValueError("short string longer than 255 bytes: %r..." % s[:32])
    out.append(len(raw))
    out.extend(raw)


def w_int(out, v):
    """TWriter.WriteInteger: smallest of vaInt8/vaInt16/vaInt32 that fits."""
    if -128 <= v <= 127:
        out.append(vaInt8)
        out.append(v & 0xFF)
    elif -32768 <= v <= 32767:
        out.append(vaInt16)
        out.extend((v & 0xFFFF).to_bytes(2, "little"))
    elif -2147483648 <= v <= 2147483647:
        out.append(vaInt32)
        out.extend((v & 0xFFFFFFFF).to_bytes(4, "little"))
    else:
        raise ValueError("integer %d outside vaInt32 range" % v)


def w_value(out, v):
    if isinstance(v, IntVal):
        w_int(out, v.value)
    elif isinstance(v, BoolVal):
        out.append(vaTrue if v.value else vaFalse)
    elif isinstance(v, IdentVal):
        out.append(vaIdent)
        w_shortstr(out, v.value)
    elif isinstance(v, StrVal):
        out.append(vaString)
        w_shortstr(out, v.value)
    elif isinstance(v, SetVal):
        out.append(vaSet)
        for it in v.items:
            w_shortstr(out, it)
        out.append(0x00)  # set terminator
    else:
        raise TypeError("cannot encode %r" % (v,))


def w_object(out, o):
    w_shortstr(out, o.cls)
    w_shortstr(out, o.name)
    for p in o.props:
        w_shortstr(out, p.name)
        w_value(out, p.value)
    out.append(0x00)  # property-list end
    for c in o.children:
        w_object(out, c)
    out.append(0x00)  # children-list end


def encode(text):
    """textual DFM (latin-1 str) -> TPF0 bytes."""
    tree = parse(text)
    out = bytearray(SIGNATURE)
    w_object(out, tree)
    return bytes(out)


# ----------------------------------------------------------------------- CLI
def first_diff(a, b):
    n = min(len(a), len(b))
    for i in range(n):
        if a[i] != b[i]:
            return i
    return None if len(a) == len(b) else n


def main(argv):
    args = [a for a in argv[1:] if a != "--expect"]
    expect = None
    for i, a in enumerate(argv[1:], 1):
        if a == "--expect":
            expect = argv[i + 1]
            if expect in args:
                args.remove(expect)
    inp = args[0] if args else "-"
    outp = args[1] if len(args) > 1 else "-"

    text = (
        sys.stdin.read()
        if inp == "-"
        else open(inp, "r", encoding="latin-1", newline="").read()
    )
    try:
        blob = encode(text)
    except (DFMSyntaxError, ValueError, TypeError) as e:
        print("dfm_encode: %s: %s" % (inp, e), file=sys.stderr)
        return 2

    if expect is not None:
        want = open(expect, "rb").read()
        d = first_diff(want, blob)
        if d is not None:
            print(
                "dfm_encode: MISMATCH vs %s: first difference at offset "
                "%#06x (want %02x, got %02x)"
                % (expect, d, want[d], blob[d] if d < len(blob) else -1),
                file=sys.stderr,
            )
            lo = max(0, d - 8)
            print("  want: %s" % want[lo : d + 8].hex(" "), file=sys.stderr)
            print("  got : %s" % blob[lo : d + 8].hex(" "), file=sys.stderr)
            return 1
        print("dfm_encode: %d bytes, byte-identical to %s" % (len(blob), expect))
        if outp == "-" and inp != "-":
            return 0

    if outp == "-":
        sys.stdout.buffer.write(blob)
    else:
        open(outp, "wb").write(blob)
        if expect is None:
            print("dfm_encode: wrote %s (%d bytes)" % (outp, len(blob)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
