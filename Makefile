# Standalone 4-TU byte-exact build of ChickenInvaders.exe (2002)

.NOTPARALLEL:
.DELETE_ON_ERROR:

TOP      := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
WINE       ?= wine
CB3        ?= $(TOP)/cppbuilder3
DX7SDK     ?= $(TOP)/dx7sdk
SHIP_EXE   ?= $(TOP)/ChickenInvaders.exe

BCC32      := $(CB3)/BIN/BCC32.EXE
ILINK32    := $(CB3)/BIN/ILINK32.EXE
zw          = Z:$(subst /,\,$(1))

export WINEARCH         := win32
export WINEPREFIX       ?= $(BUILD)/wine32
export WINEDEBUG        := -all
export WINEDLLOVERRIDES := mscoree,mshtml=

SRC   := $(TOP)/src
RES   := $(TOP)/res
TOOLS := $(TOP)/tools
BUILD := $(TOP)/build

TUS   := ChickenInvaders Unit1 Unit2 Uve
OBJS  := $(addprefix $(BUILD)/,$(addsuffix .obj,$(TUS)))
ALLSRC := $(wildcard $(SRC)/*)

.PHONY: all exe res verify clean check-toolchain

all: exe verify

check-toolchain:
	@test -f "$(BCC32)" || { echo "Missing BCC32.EXE at $(BCC32) (set CB3=/path/to/cppbuilder3)"; exit 1; }
	@test -f "$(DX7SDK)/include/ddraw.h" || { echo "Missing DX7SDK at $(DX7SDK) (set DX7SDK=/path/to/dx7sdk)"; exit 1; }

$(BUILD)/TFORM1.bin: $(RES)/TFORM1.dfm $(TOOLS)/dfm_encode.py
	@mkdir -p $(BUILD)
	python3 $(TOOLS)/dfm_encode.py $(RES)/TFORM1.dfm $@

$(BUILD)/TFORM2.bin: $(RES)/TFORM2.dfm $(TOOLS)/dfm_encode.py
	@mkdir -p $(BUILD)
	python3 $(TOOLS)/dfm_encode.py $(RES)/TFORM2.dfm $@

$(BUILD)/resources.res: $(TOOLS)/reswriter.py $(RES)/MAINICON.ico $(BUILD)/TFORM1.bin $(BUILD)/TFORM2.bin
	python3 $(TOOLS)/reswriter.py $(RES)/MAINICON.ico $(BUILD)/TFORM1.bin $(BUILD)/TFORM2.bin $@

res: $(BUILD)/resources.res

$(BUILD)/%.obj: $(SRC)/%.cpp $(ALLSRC) | check-toolchain
	@mkdir -p $(BUILD)
	$(WINE) $(BCC32) -W -O2 -k- -c \
	  '-I$(call zw,$(SRC))' \
	  '-I$(call zw,$(DX7SDK)/include)' \
	  '-I$(call zw,$(CB3)/INCLUDE)' \
	  '-I$(call zw,$(CB3)/INCLUDE/VCL)' \
	  '-o$(call zw,$@)' \
	  '$(call zw,$(abspath $<))'

$(BUILD)/ChickenInvaders.exe: $(OBJS) $(BUILD)/resources.res | check-toolchain
	rm -f $(BUILD)/ChickenInvaders.exe $(BUILD)/ChickenInvaders.tds $(BUILD)/ChickenInvaders.map $(BUILD)/ChickenInvaders.il*
	cd $(BUILD) && $(WINE) $(ILINK32) -Tpe -Gn -aa -m -M -s \
	  '-L$(call zw,$(DX7SDK)/lib/borland)' \
	  '-L$(call zw,$(CB3)/LIB)' \
	  '-L$(call zw,$(CB3)/LIB/RELEASE)' \
	  '-L$(call zw,$(CB3)/LIB/OBJ)' \
	  C0W32.OBJ SYSINIT.OBJ \
	  ChickenInvaders.obj Unit1.obj Unit2.obj Uve.obj \
	  , ChickenInvaders.exe , ChickenInvaders.map , \
	  dxguid.lib dinput.lib ddraw.lib vcl35.lib cp32mt.lib import32.lib vcle35.lib \
	  , , resources.res
	printf '%s\n' \
	  'import struct' \
	  'p = "$(BUILD)/ChickenInvaders.exe"' \
	  'd = bytearray(open(p,"rb").read())' \
	  'e = struct.unpack_from("<I", d, 0x3c)[0]' \
	  'struct.pack_into("<I", d, e + 8, 0x3E0F71A2)' \
	  'n = struct.unpack_from("<H", d, e + 6)[0]' \
	  'oh = struct.unpack_from("<H", d, e + 20)[0]' \
	  'secs = [struct.unpack_from("<8sIIII", d, e + 24 + oh + 40 * i) for i in range(n)]' \
	  'raw = [s[4] for s in secs if s[0].rstrip(b"\0") == b".rsrc"][0]' \
	  'stack, seen = [0], set()' \
	  'while stack:' \
	  '    off = stack.pop()' \
	  '    if off in seen: continue' \
	  '    seen.add(off)' \
	  '    struct.pack_into("<I", d, raw + off + 4, 0x2D9D88AB)' \
	  '    nn, ni = struct.unpack_from("<HH", d, raw + off + 12)' \
	  '    for i in range(nn + ni):' \
	  '        t = struct.unpack_from("<I", d, raw + off + 16 + 8 * i + 4)[0]' \
	  '        if t & 0x80000000: stack.append(t & 0x7fffffff)' \
	  'open(p,"wb").write(bytes(d))' \
	  | python3

exe: $(BUILD)/ChickenInvaders.exe

verify: $(BUILD)/ChickenInvaders.exe
	python3 $(TOOLS)/verify.py $(BUILD)/ChickenInvaders.exe $(SHIP_EXE)

clean:
	rm -rf $(BUILD)
