# SPDX-License-Identifier: GPL-3.0-or-later
# ELIZA 6617 — build system (see docs/03-architecture.md §6).
#
# Common targets:
#   make            build ./eliza (core + ext + cli)
#   make test       build and run the unit tests
#   make core-only  prove libeliza_core.a links without ext (separation gate)
#   make debug      -O0 build + tests with assertions
#   make asan       AddressSanitizer + UndefinedBehaviorSanitizer build + tests
#                   (in sandboxes without ptrace, prefix runs with
#                    ASAN_OPTIONS=detect_leaks=0; CI keeps full leak detection)
#   make valgrind   run the tests under Valgrind
#   make embed      regenerate the embedded DOCTOR script
#   make clean      remove build artifacts
#
# Useful overrides: CC=clang, OPT=-O0, WERROR=-Werror

CC      ?= cc
AR      ?= ar
OPT     ?= -O2
SAN     ?=
COV     ?=
WERROR  ?=
EXTRA   ?=

CSTD     := -std=c17
WARN     := -Wall -Wextra -Wpedantic
CPPFLAGS := -Iinclude -Isrc
CFLAGS   := $(CSTD) $(WARN) $(OPT) $(SAN) $(COV) $(WERROR) $(EXTRA) -g
LDFLAGS  := $(SAN) $(COV)

BUILD := build
OBJ   := $(BUILD)/obj
LIB   := $(BUILD)/lib
BIN   := $(BUILD)/bin
GEN   := $(BUILD)/gen
TBIN  := $(BUILD)/test

# ---- Sources -------------------------------------------------------------

CORE_SRC := $(wildcard src/core/*.c)
EXT_SRC  := $(wildcard src/ext/*.c)
CLI_SRC  := $(wildcard src/cli/*.c)

EMBED_SRC := $(GEN)/scripts_embedded.c
EMBED_OBJ := $(OBJ)/gen/scripts_embedded.o

# Extra scripts embedded for the web demo's script switcher (wasm/tests only):
# enriched English, French, and Russian scripts.
EMBED_EXT_SRC    := $(GEN)/scripts_extended_embedded.c
EMBED_FR_SRC     := $(GEN)/scripts_fr_embedded.c
EMBED_EXT_FR_SRC := $(GEN)/scripts_extended_fr_embedded.c
EMBED_RU_SRC     := $(GEN)/scripts_ru_embedded.c
EMBED_EXT_RU_SRC := $(GEN)/scripts_extended_ru_embedded.c

# All scripts embedded for the web demo (two versions x three languages).
EMBED_WEB := $(EMBED_EXT_SRC) $(EMBED_FR_SRC) $(EMBED_EXT_FR_SRC) \
             $(EMBED_RU_SRC) $(EMBED_EXT_RU_SRC)

CORE_OBJ := $(CORE_SRC:src/%.c=$(OBJ)/%.o) $(EMBED_OBJ)
EXT_OBJ  := $(EXT_SRC:src/%.c=$(OBJ)/%.o)
CLI_OBJ  := $(CLI_SRC:src/%.c=$(OBJ)/%.o)

CORE_LIB := $(LIB)/libeliza_core.a
EXT_LIB  := $(LIB)/libeliza_ext.a

TEST_SRC := $(wildcard tests/unit/test_*.c)
TEST_BIN := $(TEST_SRC:tests/unit/test_%.c=$(TBIN)/test_%)

ALL_OBJ := $(CORE_OBJ) $(EXT_OBJ) $(CLI_OBJ)

# ---- Default -------------------------------------------------------------

.PHONY: all
all: $(BIN)/eliza
	@cp -f $(BIN)/eliza ./eliza
	@echo "built ./eliza"

# ---- Code generation: embed the DOCTOR script ----------------------------

$(BIN)/bin2c: tools/bin2c.c
	@mkdir -p $(@D)
	$(CC) $(CSTD) $(WARN) $(OPT) -o $@ $<

$(EMBED_SRC): scripts/doctor.eliza $(BIN)/bin2c
	@mkdir -p $(@D)
	$(BIN)/bin2c elz_core_doctor_script $< > $@

$(EMBED_EXT_SRC): scripts/doctor-extended.eliza $(BIN)/bin2c
	@mkdir -p $(@D)
	$(BIN)/bin2c elz_wasm_extended_script $< > $@

$(EMBED_FR_SRC): scripts/doctor-fr.eliza $(BIN)/bin2c
	@mkdir -p $(@D)
	$(BIN)/bin2c elz_wasm_french_script $< > $@

$(EMBED_EXT_FR_SRC): scripts/doctor-extended-fr.eliza $(BIN)/bin2c
	@mkdir -p $(@D)
	$(BIN)/bin2c elz_wasm_extended_fr_script $< > $@

$(EMBED_RU_SRC): scripts/doctor-ru.eliza $(BIN)/bin2c
	@mkdir -p $(@D)
	$(BIN)/bin2c elz_wasm_russian_script $< > $@

$(EMBED_EXT_RU_SRC): scripts/doctor-extended-ru.eliza $(BIN)/bin2c
	@mkdir -p $(@D)
	$(BIN)/bin2c elz_wasm_extended_ru_script $< > $@

.PHONY: embed
embed: $(EMBED_SRC) $(EMBED_WEB)
	@echo "generated $(EMBED_SRC) $(EMBED_WEB)"

# ---- Compilation ---------------------------------------------------------

$(OBJ)/%.o: src/%.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(EMBED_OBJ): $(EMBED_SRC)
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

# ---- Libraries -----------------------------------------------------------

$(CORE_LIB): $(CORE_OBJ)
	@mkdir -p $(@D)
	$(AR) rcs $@ $^

$(EXT_LIB): $(EXT_OBJ)
	@mkdir -p $(@D)
	$(AR) rcs $@ $^

# ---- Executable ----------------------------------------------------------

# Link order matters: ext depends on core, so core comes last.
$(BIN)/eliza: $(CLI_OBJ) $(EXT_LIB) $(CORE_LIB)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(CLI_OBJ) -L$(LIB) -leliza_ext -leliza_core

# ---- Tests ---------------------------------------------------------------

$(TBIN)/test_%: tests/unit/test_%.c $(CORE_LIB)
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -Itests/harness $(CFLAGS) $(LDFLAGS) -o $@ $< -L$(LIB) -leliza_core

# The wasm binding is also validated natively (its export attributes are
# wasm-only), so this test compiles src/wasm/wasm_api.c into the test binary.
$(TBIN)/test_wasm_api: tests/unit/test_wasm_api.c src/wasm/wasm_api.c $(EMBED_WEB) $(CORE_LIB)
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -Itests/harness $(CFLAGS) $(LDFLAGS) -o $@ \
	    tests/unit/test_wasm_api.c src/wasm/wasm_api.c $(EMBED_WEB) -L$(LIB) -leliza_core

# The command dispatcher lives in src/cli; compile it into its test binary.
$(TBIN)/test_commands: tests/unit/test_commands.c src/cli/commands.c $(CORE_LIB)
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -Itests/harness $(CFLAGS) $(LDFLAGS) -o $@ \
	    tests/unit/test_commands.c src/cli/commands.c -L$(LIB) -leliza_core

# The ext test links the extended library (and core).
$(TBIN)/test_ext: tests/unit/test_ext.c $(EXT_LIB) $(CORE_LIB)
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -Itests/harness $(CFLAGS) $(LDFLAGS) -o $@ \
	    tests/unit/test_ext.c -L$(LIB) -leliza_ext -leliza_core

# Fault injection: the core sources are compiled directly with the allocation
# seam enabled (-DELZ_ENABLE_ALLOC_HOOK) so individual allocations can be made
# to fail. Self-contained (does not link the library) so it works even when the
# shipped core is built with its zero-overhead allocator (the default). In the
# coverage build the library is also hook-enabled (see the coverage target), so
# these objects share the library's instrumentation and their OOM-branch
# coverage merges with the behavioural coverage. See docs/05-testing.md §8.
FAULT_CORE := src/core/arena.c src/core/sexpr.c src/core/parser.c \
              src/core/engine.c src/core/embedded.c src/core/alloc.c
$(TBIN)/test_faults: tests/unit/test_faults.c $(FAULT_CORE) $(EMBED_SRC)
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) -Itests/harness -DELZ_ENABLE_ALLOC_HOOK $(CFLAGS) $(LDFLAGS) -o $@ \
	    tests/unit/test_faults.c $(FAULT_CORE) $(EMBED_SRC)

.PHONY: test
test: $(TEST_BIN)
	@echo "== unit tests =="
	@fail=0; for t in $(TEST_BIN); do $$t || fail=1; done; \
	 if [ $$fail -ne 0 ]; then echo "SOME TESTS FAILED"; exit 1; fi; \
	 echo "ALL TESTS PASSED"

# ---- WebAssembly build (freestanding wasm32, no runtime) ------------------
# Needs clang + wasm-ld (lld). See docs/08-webassembly.md. Built in CI on every
# push and deployed to GitHub Pages; `wasm-opt` (binaryen) is used if present.

WASM_CC   ?= clang
WASM_OUT  := web/eliza.wasm
WASM_SRC  := $(CORE_SRC) $(wildcard src/wasm/*.c) $(EMBED_SRC) $(EMBED_WEB)
WASM_CFLAGS  := --target=wasm32 -Oz -flto -ffreestanding -fno-builtin \
                -fvisibility=hidden -ffunction-sections -fdata-sections \
                -DNDEBUG -Iinclude -Isrc -Isrc/wasm/shim
WASM_LDFLAGS := -nostdlib -Wl,--no-entry -Wl,--export-memory \
                -Wl,--strip-all -Wl,--gc-sections

.PHONY: wasm
wasm: $(EMBED_SRC) $(EMBED_WEB)
	@command -v $(WASM_CC) >/dev/null 2>&1 || \
	  { echo "error: '$(WASM_CC)' not found (need clang + lld for the wasm build)"; exit 1; }
	@mkdir -p web
	$(WASM_CC) $(WASM_CFLAGS) $(WASM_LDFLAGS) -o $(WASM_OUT) $(WASM_SRC)
	@command -v wasm-opt >/dev/null 2>&1 \
	  && wasm-opt -Oz --strip-debug $(WASM_OUT) -o $(WASM_OUT) \
	  && echo "wasm-opt: optimised" || echo "wasm-opt: not found (skipped)"
	@ls -l $(WASM_OUT)

.PHONY: serve
serve: wasm
	@echo "serving ./web at http://localhost:8000 (Ctrl-C to stop)"
	@cd web && python3 -m http.server 8000

# ---- Separation gate: core must link without ext -------------------------

.PHONY: core-only
core-only: $(CORE_LIB)
	@mkdir -p $(BIN)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $(BIN)/core_probe \
	    tests/core_only_probe.c -L$(LIB) -leliza_core
	@$(BIN)/core_probe
	@echo "core links without ext: OK"

# ---- Variant builds ------------------------------------------------------

.PHONY: debug
debug:
	$(MAKE) clean
	$(MAKE) OPT=-O0 EXTRA="-g3 -DELZ_DEBUG" all test

.PHONY: asan
asan:
	$(MAKE) clean
	$(MAKE) SAN="-fsanitize=address,undefined -fno-omit-frame-pointer" test core-only

.PHONY: coverage
# The allocation hook is enabled library-wide here (not in production) so that a
# single, consistently-instrumented arena/engine collects both the behavioural
# coverage (every test) and the out-of-memory coverage (test_faults), letting
# their branch data merge in the report. See docs/05-testing.md §8.
coverage:
	$(MAKE) clean
	$(MAKE) OPT=-O0 COV=--coverage EXTRA=-DELZ_ENABLE_ALLOC_HOOK test

.PHONY: valgrind
valgrind: test
	@for t in $(TEST_BIN); do \
	   echo "== valgrind $$t =="; \
	   valgrind --quiet --error-exitcode=1 --leak-check=full \
	            --errors-for-leak-kinds=definite,possible $$t || exit 1; \
	 done
	@echo "valgrind: clean"

# ---- Fuzzing (libFuzzer; needs clang) ------------------------------------
# Drivers for the two untrusted-input surfaces: the script parser and
# elz_session_respond. Built with the fuzzer + ASan/UBSan so any crash, leak,
# or UB aborts with a reproducer. See docs/05-testing.md §4 and tests/fuzz/.

FUZZ_CC    ?= clang
FUZZ_FLAGS := $(CSTD) -g -O1 -fsanitize=fuzzer,address,undefined $(CPPFLAGS)
FUZZ_BIN   := $(BIN)/fuzz_parser $(BIN)/fuzz_respond

$(BIN)/fuzz_parser: tests/fuzz/fuzz_parser.c $(CORE_SRC) $(EMBED_SRC)
	@mkdir -p $(@D)
	$(FUZZ_CC) $(FUZZ_FLAGS) -o $@ $^

$(BIN)/fuzz_respond: tests/fuzz/fuzz_respond.c $(CORE_SRC) $(EMBED_SRC)
	@mkdir -p $(@D)
	$(FUZZ_CC) $(FUZZ_FLAGS) -o $@ $^

.PHONY: fuzz
fuzz: $(FUZZ_BIN)
	@echo "built fuzz drivers: $(FUZZ_BIN)"
	@echo "run e.g.: $(BIN)/fuzz_parser -max_total_time=30 tests/fuzz/corpus-parser"

# ---- Install -------------------------------------------------------------
# Installs the self-contained `eliza` binary (the 1966 DOCTOR is embedded, so it
# needs no data files). External scripts are loaded by path: `eliza --script …`.
# Override PREFIX/DESTDIR as usual, e.g. `make install PREFIX=$HOME/.local`.

PREFIX ?= /usr/local
BINDIR := $(PREFIX)/bin

.PHONY: install
install: $(BIN)/eliza
	install -d $(DESTDIR)$(BINDIR)
	install -m 0755 $(BIN)/eliza $(DESTDIR)$(BINDIR)/eliza
	@echo "installed $(DESTDIR)$(BINDIR)/eliza"

.PHONY: uninstall
uninstall:
	$(RM) $(DESTDIR)$(BINDIR)/eliza
	@echo "removed $(DESTDIR)$(BINDIR)/eliza"

# ---- Housekeeping --------------------------------------------------------

.PHONY: run
run: all
	@./eliza

.PHONY: clean
clean:
	$(RM) -r $(BUILD) ./eliza
	$(RM) -f *.gcno *.gcda *.gcov tests/unit/*.gcno tests/unit/*.gcda

-include $(ALL_OBJ:.o=.d)
