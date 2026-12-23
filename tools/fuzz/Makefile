# libFuzzer harnesses for MesenCE's file loaders (tools/fuzz/README.md).
#
# Run from the repo root:  make -f tools/fuzz/Makefile -j8 [SAN=address,undefined]
#
# The emulation core, Utilities and SevenZip are compiled with coverage instrumentation
# (-fsanitize=fuzzer-no-link) and the chosen sanitizers into their own object folder, so this
# build never touches the in-tree objects the normal build uses. Lua is linked but not
# instrumented (the harnesses never run scripts).
#
# SAN defaults to undefined: ASan hangs at startup with the Nix clang on recent macOS (an empty
# main() never returns; tools/fuzz/README.md). CI on Linux uses SAN=address,undefined.

SAN ?= undefined
CXX ?= clang++
CC ?= clang
comma := ,
OBJDIR := bin/fuzz/obj-$(subst $(comma),-,$(SAN))
OUTDIR := bin/fuzz

SANFLAGS := -fsanitize=$(SAN) -fno-sanitize-recover=all -fsanitize-ignorelist=$(CURDIR)/.github/sanitizers/ubsan-ignorelist.txt
# Standard-library bounds checks (vector/string operator[] etc.): libc++'s hardening mode and
# libstdc++'s assertions. They catch out-of-bounds container indexing that UBSan does not, which
# matters most where ASan is unavailable.
HARDEN := -D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_FAST -D_GLIBCXX_ASSERTIONS
COMMON := -g -O1 -fno-omit-frame-pointer -ffp-contract=off -fPIC $(HARDEN)
INCLUDES := -I$(CURDIR) -I$(CURDIR)/Core -I$(CURDIR)/Utilities
INSTR := -fsanitize=fuzzer-no-link $(SANFLAGS)
CXXFLAGS_F := $(COMMON) -std=c++17 -Wall -Wno-unused-variable -Wno-deprecated-declarations -Wno-undefined-inline $(INCLUDES) $(INSTR)
CFLAGS_F := $(COMMON) -Wall $(INSTR)

CORESRC := $(shell find Core -name '*.cpp')
UTILSRC := $(shell find Utilities -name '*.cpp' -o -name '*.c')
SEVENZIPSRC := $(shell find SevenZip -name '*.c')
LUASRC := $(shell find Lua -name '*.c')

OBJS := $(addprefix $(OBJDIR)/,$(addsuffix .o,$(basename $(CORESRC) $(UTILSRC) $(SEVENZIPSRC))))
LUAOBJS := $(addprefix $(OBJDIR)/,$(LUASRC:.c=.o))

ifeq ($(shell uname -s),Darwin)
	LINKLIBS := -pthread
else
	LINKLIBS := -pthread -lstdc++fs
endif

ROM_TARGETS := nes snes gb pce sms ws md 32x
STATE_TARGETS := nes snes gb md
TARGETS := $(addprefix $(OUTDIR)/fuzz_rom_,$(ROM_TARGETS)) \
	$(addprefix $(OUTDIR)/fuzz_state_,$(STATE_TARGETS)) \
	$(OUTDIR)/fuzz_patch $(OUTDIR)/fuzz_cue $(OUTDIR)/fuzz_archive

all: $(TARGETS)

$(OBJDIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS_F) -c $< -o $@

$(OBJDIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS_F) -c $< -o $@

# Lua: sanitizers on, no coverage
$(OBJDIR)/Lua/%.o: Lua/%.c
	@mkdir -p $(dir $@)
	$(CC) $(COMMON) -Wall $(SANFLAGS) -c $< -o $@

$(OBJDIR)/libcore.a: $(OBJS) $(LUAOBJS)
	rm -f $@
	ar rcs $@ $^

HARNESS_DEPS := tools/fuzz/fuzz_common.h $(OBJDIR)/libcore.a
LINK = $(CXX) $(CXXFLAGS_F) -fsanitize=fuzzer $(1) $< $(OBJDIR)/libcore.a $(LINKLIBS) -o $@

$(OUTDIR)/fuzz_rom_%: tools/fuzz/fuzz_rom.cpp $(HARNESS_DEPS)
	$(call LINK,-DFUZZ_SYSTEM=\"$*\")

$(OUTDIR)/fuzz_state_%: tools/fuzz/fuzz_state.cpp $(HARNESS_DEPS)
	$(call LINK,-DFUZZ_SYSTEM=\"$*\")

$(OUTDIR)/fuzz_%: tools/fuzz/fuzz_%.cpp $(HARNESS_DEPS)
	$(call LINK,)

.PHONY: all
