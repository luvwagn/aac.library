# ambaac.library: AAC (AAC-LC, HE-AAC v1 and v2) in MP4/M4A or ADTS
# decoded by the 680x0 itself to 16-bit PCM: ambaac.library through FAAD2
# 2.11.2's fixed point (third_party/faad2, GPL-2.0-or-later),
# ambaacfpu.library through libfaad3, FAAC's decoder (third_party/faac,
# LGPL-2.1-or-later). Both are git submodules, unchanged: clone with
# --recursive, or run git submodule update --init. GPL-3.0-or-later,
# (c) 2026 Brian King; the interface (include/, aac_lib.sfd) is MIT.
#
#   make            build/ambaac.library (68020 and up, no FPU: FAAD2's
#                   fixed point, each multiply one MULS.L 32 x 32 -> 64)
#                   and build/ambaacfpu.library (a 68040 or 68060 with its
#                   FPU, or an emulator's: libfaad3, floating point)
#   make lha        build/ambaac.lha: both libraries, the interface, this
#                   project's readme, LICENSE, FAAD2's and libfaad3's COPYING
#   make test       the fixtures decoded on this computer (libfaad3 within
#                   1 step of the faad program, 100 dB; FAAD2's fixed point
#                   within 2 steps, 75 dB or more) and
#                   through ambaac.library under vamos: the same samples
#                   (CRCs) as the host's fixed-point build
#
# The track reader (src/aac.c, mp4.c, io.c, io.h, mp4.h, track.h) is
# ambaudio's (github.com/luvwagn/aarambaudio, 7bc24c5), its AAR file calls
# answered by src/ambaac.c; aac.c's changes: the SBR-core switch, and
# track_decode hands back the PCM buffer after decode_frame (which may grow it).
#
# Needs AmigaPorts' m68k-amigaos-gcc 16.2 with libnix (-noixemul), a C
# compiler for this computer, and for the tests amitools' vamos, ffmpeg
# (tools/mkfixtures.sh, already run: tests/fixtures) and faad.

CC      = m68k-amigaos-gcc
STRIP   = m68k-amigaos-strip
HOSTCC ?= cc
PYTHON ?= python3
FAAD    = third_party/faad2
FAAD_SRC = $(sort $(wildcard $(FAAD)/libfaad/*.c))
# ambaacfpu.library decodes through libfaad3 (FAAC's decoder, LGPL-2.1,
# third_party/faac: AAC-LC, HE-AAC v1/v2; no USAC, DAB) behind
# src/faad3_neaac.c, FAAD2's interface for aac.c; ambaac.library keeps
# FAAD2's fixed point (libfaad3 has none)
FAAD3   = third_party/faac
FAAD3_SRC = $(addprefix $(FAAD3)/libfaad/,decoder.c bits.c asc.c huffman.c syntax.c dequant.c \
	stereo.c tns.c imdct.c coupling.c sbr.c ps.c sbr_dec_tables.c) \
	$(addprefix $(FAAD3)/common/,fft.c sfb_tables.c sbr_tables.c)
FAAD3_DEFS = -std=gnu11 -DCOMMON_PREFIX=faad_ -DFAAD_DISABLE_USAC -DFAAD_DISABLE_UNIDRC -DFAAD_DISABLE_DAB
FAAD3_INC = -I$(FAAD3) -I$(FAAD3)/include -I$(FAAD3)/common -I$(FAAD3)/libfaad
SRC3    = src/ambaac.c src/aac.c src/mp4.c src/io.c src/faad3_neaac.c $(FAAD3_SRC)
HDR     = $(wildcard src/*.h src/port/*.h src/port/aar/*.h include/*/*.h $(FAAD)/libfaad/*.h $(FAAD)/libfaad/codebook/*.h $(FAAD)/include/*.h \
	$(FAAD3)/libfaad/*.h $(FAAD3)/common/*.h $(FAAD3)/include/*.h)
LIBDATE = 1.0 (30.12.2026)
ifeq ($(filter clean,$(MAKECMDGOALS)),)
ifeq ($(wildcard $(FAAD)/libfaad/decoder.c $(FAAD3)/libfaad/decoder.c),)
$(error third_party/faad2 and third_party/faac are empty: run git submodule update --init)
endif
endif
# FAAD2's own build defines these (its CMakeLists.txt)
FAAD_DEFS = -DHAVE_INTTYPES_H=1 -DHAVE_MEMCPY=1 -DHAVE_STRING_H=1 -DHAVE_STRINGS_H=1 \
	-DHAVE_SYS_TYPES_H=1 -DHAVE_LRINTF=1 -DAPPLY_DRC '-DPACKAGE_VERSION="2.11.2"'
ifeq ($(VARIANT),fpu)
SRC     = $(SRC3)
FLAGS   = $(FAAD3_DEFS) -Isrc -Isrc/port -Iinclude -I$(FAAD)/include $(FAAD3_INC)
LIBNAME = ambaacfpu.library
LIBID   = $(LIBNAME) $(LIBDATE) libfaad3 (FAAC 3.2), 68040/68060 with an FPU
OBJ     = build/fpu
# (-mtune=68060: still 68040 code, but no FScc, which the 68060 does not
# have and emulates in 68060.library: GCC's -m68040 clipped every output
# sample with one, 45% of the decode on a 68060 at 100 MHz)
CPU     = -m68040 -mtune=68060 -m68881
NUM     =
else
SRC     = src/ambaac.c src/aac.c src/mp4.c src/io.c $(FAAD_SRC)
FLAGS   = $(FAAD_DEFS) -Isrc -Isrc/port -Iinclude -I$(FAAD)/include -I$(FAAD)/libfaad
LIBNAME = ambaac.library
LIBID   = $(LIBNAME) $(LIBDATE) FAAD2 2.11.2, 68020+
OBJ     = build/68k
CPU     = -m68020
NUM     = -DFIXED_POINT
endif
AS      = m68k-amigaos-as $(filter-out -m68881 -mtune=%,$(CPU))
LIB     = build/$(LIBNAME)
LIBCC   = $(CC) -O2 $(CPU) -noixemul -nostartfiles -fomit-frame-pointer -fno-strict-aliasing

.PHONY: all test lha aminet-check clean FORCE

ifeq ($(VARIANT),fpu)
all: $(LIB)
else
all: $(LIB) build/ambaacfpu.library
build/ambaacfpu.library: FORCE
	@$(MAKE) --no-print-directory VARIANT=fpu $@
endif

# FAAD2's own quietly, its asserts out (NDEBUG), and ps_dec.c's one
# fprintf to stderr (a should-not-happen note) a stub: no stdio in the
# library (libnix's would want a C start-up)
$(OBJ)/third_party/%.o: UPSTREAM = -w -DNDEBUG
$(OBJ)/$(FAAD)/libfaad/ps_dec.o: UPSTREAM = -w -DNDEBUG -Dfprintf=aac_nofprintf -Dstderr=0
$(OBJ)/%.o: %.c $(HDR) Makefile
	@mkdir -p $(dir $@)
	@echo "  CC    $<"
	@$(LIBCC) -Wall $(NUM) $(FLAGS) '-DAAC_LIBNAME="$(LIBNAME)"' '-DAAC_LIBID="$(LIBID)"' $(UPSTREAM) -c -o $@ $<
$(OBJ)/stack.o: src/stack.s
	@mkdir -p $(OBJ)
	@echo "  AS    $<"
	@$(AS) -o $@ $<

# Its Resident's version from src/ambaac.c's LibVersion, so the two cannot
# differ (ramlib turns a library away whose Resident is older than asked)
LIBVER = $(shell sed -n 's/^const UWORD LibVersion = \([0-9]*\);.*/\1/p' src/ambaac.c)
$(OBJ)/libinit.o: src/libinit.c src/libinit.h src/ambaac.c Makefile
	@mkdir -p $(OBJ)
	@echo "  CC    $<"
	@$(CC) -O2 $(CPU) -noixemul -nostartfiles -fomit-frame-pointer -Wall -Wno-array-bounds \
		-Isrc -DLIB_RT_VERSION=$(LIBVER) -c -o $@ $<

$(LIB): $(OBJ)/libinit.o $(patsubst %.c,$(OBJ)/%.o,$(SRC)) $(OBJ)/stack.o
	@echo "  LD    $@"
	@$(LIBCC) -o $@.dbg $^ -lm -lamiga
	@$(STRIP) -o $@ $@.dbg

# ---- the tests
FIX     = $(sort $(wildcard tests/fixtures/*.m4a tests/fixtures/*.aac))
HOSTSRC = tests/aac_test.c $(SRC)
# the floating-point library's decoder (libfaad3) on this computer
build/host/aac_test: tests/aac_test.c $(SRC3) $(HDR)
	@mkdir -p build/host
	@echo "  CC    $@"
	@$(HOSTCC) -O2 -w $(FAAD3_DEFS) -Isrc -Isrc/port -Iinclude -I$(FAAD)/include $(FAAD3_INC) -Itests/host -o $@ tests/aac_test.c $(SRC3) -lm
build/hostfix/aac_test: $(HOSTSRC) $(HDR)
	@mkdir -p build/hostfix
	@echo "  CC    $@"
	@$(HOSTCC) -O2 -w -DFIXED_POINT $(FLAGS) -Itests/host -o $@ $(HOSTSRC) -lm
$(OBJ)/aac_test: tests/aac_test.c include/libraries/ambaac.h include/inline/ambaac.h $(LIB)
	@mkdir -p $(OBJ)/prog/Libs
	@echo "  CC    $@"
	@$(CC) -O2 $(CPU) -noixemul -Wall -Iinclude '-DAAC_TEST_LIB="$(LIBNAME)"' -o $@ tests/aac_test.c
	@cp $(LIB) $(OBJ)/prog/Libs/
	@cp $@ $(OBJ)/prog/

ifneq ($(VARIANT),fpu)
test: build/host/aac_test build/hostfix/aac_test $(OBJ)/aac_test $(LIB) $(FIX)
	@$(PYTHON) -c "import sys; d=open('$(LIB)','rb').read(); i=d.find(bytes([0x4a,0xfc])); \
		sys.exit(0 if i >= 0 and d[i+11] == $(LIBVER) else 'its Resident says version %d, not $(LIBVER)' % d[i+11])" \
		&& echo "  CHECK the library's Resident: version $(LIBVER), as LibVersion"
	@mkdir -p build/cmp
	@cd tests/fixtures && for f in $(notdir $(FIX)); do \
		faad -q -d -o ../../build/cmp/$$f.wav $$f > /dev/null 2>&1; \
		../../build/host/aac_test -w ../../build/cmp/$$f.flt $$f > /dev/null; \
		../../build/hostfix/aac_test -w ../../build/cmp/$$f.fix $$f > /dev/null; \
		case $$f in *.aac) off=1024 ;; *) off=0 ;; esac; \
		lim="1 100 $$off"; [ $$f = lc44s.aac ] && lim="32767 30 $$off"; \
		if [ $$f != mc51.m4a ]; then $(PYTHON) ../../tools/cmpraw.py ../../build/cmp/$$f.flt ../../build/cmp/$$f.wav $$lim > /dev/null \
		|| { echo "$$f: libfaad3 is further from faad: \
		$$($(PYTHON) ../../tools/cmpraw.py ../../build/cmp/$$f.flt ../../build/cmp/$$f.wav $$lim)"; exit 1; }; fi; \
		fl="2 75 $$off"; [ $$f = lc44s.aac ] && fl="1000 25 $$off"; \
		$(PYTHON) ../../tools/cmpraw.py ../../build/cmp/$$f.fix ../../build/cmp/$$f.wav $$fl > /dev/null \
		|| { echo "$$f: the fixed-point build is further off: \
		$$($(PYTHON) ../../tools/cmpraw.py ../../build/cmp/$$f.fix ../../build/cmp/$$f.wav $$fl)"; exit 1; }; done
	@echo "  CHECK AAC in MP4 and ADTS (host): libfaad3 within 1 step of faad (100 dB; ADTS 1024 frames behind it, as FAAD2 was; with PNS 30 dB; 5.1's downmix is its own), FAAD2's fixed point within 2"
	@cd tests/fixtures && ../../build/hostfix/aac_test $(notdir $(FIX)) > ../../build/hostfix/crc.txt \
		&& ../../build/hostfix/aac_test -m -k -s 2000 lc44s.m4a lc48s.aac mc51.m4a >> ../../build/hostfix/crc.txt
	@cp $(FIX) $(OBJ)/prog/
	@rm -rf $(OBJ)/vols; cd $(OBJ)/prog && vamos -C 68020 -m 8192 -s 8 --vols-base-dir $(abspath $(OBJ)/vols) \
		-V prog:$(abspath $(OBJ)/prog) -- prog:aac_test $(notdir $(FIX)) > ../out.txt 2> ../err.txt \
		&& vamos -C 68020 -m 8192 -s 8 --vols-base-dir $(abspath $(OBJ)/vols) \
		-V prog:$(abspath $(OBJ)/prog) -- prog:aac_test -m -k -s 2000 lc44s.m4a lc48s.aac mc51.m4a >> ../out.txt 2>> ../err.txt; \
		cmp -s ../out.txt ../../hostfix/crc.txt \
		&& echo "  CHECK the same through $(LIBNAME) on a 68020 (vamos, an 8 KB stack): mono, a hook, a seek" \
		|| { diff ../out.txt ../../hostfix/crc.txt | head; tail -5 ../err.txt; exit 1; }
endif

# ---- the archive (its source: github.com/luvwagn/aac.library)
LHA_DIR = build/lha/ambaac
lha: build/ambaac.lha
build/ambaac.lha: $(LIB) build/ambaacfpu.library include/libraries/ambaac.h include/clib/ambaac_protos.h \
                  include/inline/ambaac.h include/proto/ambaac.h aac_lib.sfd ambaac.readme CHANGES LICENSE
	@echo "  LHA   $@"
	@rm -rf build/lha $@
	@mkdir -p $(LHA_DIR)/Libs $(LHA_DIR)/Include/libraries $(LHA_DIR)/Include/clib \
		$(LHA_DIR)/Include/inline $(LHA_DIR)/Include/proto
	@cp $(LIB) build/ambaacfpu.library $(LHA_DIR)/Libs/
	@cp include/libraries/ambaac.h $(LHA_DIR)/Include/libraries/
	@cp include/clib/ambaac_protos.h $(LHA_DIR)/Include/clib/
	@cp include/inline/ambaac.h $(LHA_DIR)/Include/inline/
	@cp include/proto/ambaac.h $(LHA_DIR)/Include/proto/
	@cp aac_lib.sfd $(LHA_DIR)/Include/
	@cp ambaac.readme CHANGES LICENSE $(LHA_DIR)/
	@cp $(FAAD)/COPYING $(LHA_DIR)/COPYING-FAAD2
	@cp $(FAAD3)/COPYING $(LHA_DIR)/COPYING-libfaad3
	@cd build/lha && lha aqo5 ../ambaac.lha ambaac

# ---- Aminet's readme checked as the upload will check it (the release
# workflows run it): plain ASCII, lines of 78 or fewer, its Version: and
# the library's VERSION's, through sidick/aminet-release-action's own
# readme validator (cloned at the workflow's version)
VERSION ?= $(shell sed -n 's/^Version: *//p' ambaac.readme)
AMINET_ACTION_REF  = v1
AMINET_ACTION      = build/aminet-release-action
$(AMINET_ACTION)/action/readme_validator.py:
	@rm -rf $(AMINET_ACTION)
	@git -c advice.detachedHead=false clone -q --depth 1 --branch $(AMINET_ACTION_REF) \
		https://github.com/sidick/aminet-release-action.git $(AMINET_ACTION)
aminet-check: $(LIB) build/ambaacfpu.library ambaac.readme tools/aminet_readme.py tools/aminet_check.py \
              $(AMINET_ACTION)/action/readme_validator.py
	@grep -q "ambaac.library $(VERSION) " $(LIB) \
		|| { echo "::error::$(LIB)'s version string is not $(VERSION)"; exit 1; }
	@grep -q "ambaacfpu.library $(VERSION) " build/ambaacfpu.library \
		|| { echo "::error::build/ambaacfpu.library's version string is not $(VERSION)"; exit 1; }
	@mkdir -p build/aminet
	@$(PYTHON) tools/aminet_readme.py $(VERSION) ambaac.readme build/aminet/ambaac.readme
	@$(PYTHON) tools/aminet_check.py $(AMINET_ACTION) build/aminet/ambaac.readme util/libs ambaac.lha

clean:
	rm -rf build
