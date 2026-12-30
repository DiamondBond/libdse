# All reference builds keep operation order and separate multiply and add.
CC ?= cc
CLANG ?= clang
AR ?= ar
PYTHON ?= python3
NODE ?= node
BUILD ?= build
VERSION = $(shell sed -n 's/^.define DSE_VERSION "\(.*\)"/\1/p' include/dse.h)
CFLAGS ?= -O3
COMMON = -std=c11 -Wall -Wextra -Werror -Iinclude -Isrc -Iexamples
FP = -ffp-contract=off -fno-fast-math -fno-math-errno -fno-strict-aliasing
SOURCES = src/dse.c src/assets.c src/peq.c src/stereo.c src/surround.c src/crossfeed.c
HEADERS = include/dse.h src/peq.h src/width.h src/spatial.inc src/contrast.inc src/studio.inc
OBJ = $(SOURCES:src/%.c=$(BUILD)/%.o)
COMPILE = $(CC) $(COMMON) $(CFLAGS) $(FP)

.PHONY: all native check conformance
all: native
native: $(BUILD)/libdse.a $(BUILD)/render

$(BUILD):
	mkdir -p $@
$(BUILD)/%.o: src/%.c $(HEADERS) | $(BUILD)
	$(COMPILE) -fPIC -c $< -o $@
$(BUILD)/libdse.a: $(OBJ)
	$(AR) rcs $@ $^
$(BUILD)/render: examples/render.c examples/rooms.h $(BUILD)/libdse.a
	$(COMPILE) $< $(BUILD)/libdse.a -lm -o $@
$(BUILD)/adapter: conformance/adapter.c examples/rooms.h $(BUILD)/libdse.a
	$(COMPILE) $< $(BUILD)/libdse.a -lm -o $@
conformance: $(BUILD)/adapter
	$(PYTHON) conformance/run.py --version 'libdse $(VERSION) native ($(CC))' --artifact $< --report $(BUILD)/native.json $<
check: native conformance
.PHONY: profiles
profiles: $(BUILD)/adapter
	$(PYTHON) conformance/run.py --profile spatial --version 'libdse $(VERSION) native ($(CC))' --report $(BUILD)/spatial.json --artifact $< $<
	$(PYTHON) conformance/run.py --profile studio --version 'libdse $(VERSION) native ($(CC))' --report $(BUILD)/studio.json --artifact $< $<

# A freestanding Wasm module. rust-std's wasm32-wasip1 bundle supplies
# a static wasi-libc, or set WASI_LIBC to the wasi-sdk's libc.a.
WASI_LIBC ?= $(firstword $(wildcard /usr/lib/wasm32-wasi/libc.a /usr/lib/rustlib/wasm32-wasip1/lib/self-contained/libc.a $(shell rustc --print target-libdir --target wasm32-wasip1 2>/dev/null)/self-contained/libc.a))
WASM_SRC = wasm/bridge.c examples/comparison.c $(SOURCES)
WASM_FLAGS = --target=wasm32-unknown-unknown -nostdlib -mbulk-memory -O3 $(COMMON) $(FP) \
	-Wl,--no-entry,--export=__wasm_call_ctors,--strip-all,--export-memory,--initial-memory=8388608,--max-memory=8388608,-z,stack-size=262144
.PHONY: wasm
wasm: $(BUILD)/dse.wasm
$(BUILD)/dse.wasm $(BUILD)/scalar.wasm: $(WASM_SRC) $(HEADERS) examples/comparison.h | $(BUILD)
	@test -f "$(WASI_LIBC)" || { echo "Set WASI_LIBC to the path of the wasm32-wasi libc.a"; exit 1; }
	$(CLANG) $(WASM_FLAGS) $(if $(findstring scalar,$@),,-msimd128) $(WASM_SRC) $(WASI_LIBC) -o $@
.PHONY: check-wasm check-scalar
check-wasm: $(BUILD)/dse.wasm
	$(PYTHON) conformance/run.py --version 'libdse $(VERSION) Wasm SIMD' --report $(BUILD)/wasm.json --artifact $< $(NODE) conformance/wasm.mjs $<
check-scalar: $(BUILD)/scalar.wasm
	$(PYTHON) conformance/run.py --version 'libdse $(VERSION) Wasm scalar' --report $(BUILD)/scalar.json --artifact $< $(NODE) conformance/wasm.mjs $<

.PHONY: test asan tsan
$(BUILD)/lifecycle: tests/lifecycle.c examples/comparison.c examples/comparison.h examples/rooms.h $(BUILD)/libdse.a
	$(COMPILE) $< examples/comparison.c $(BUILD)/libdse.a -lm -pthread -o $@
test: $(BUILD)/lifecycle
	$<
check: test
asan:
	$(MAKE) BUILD=build/asan CC=$(CLANG) CFLAGS="-g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all" test
tsan:
	$(MAKE) BUILD=build/tsan CC=$(CLANG) CFLAGS="-g -O1 -fsanitize=thread" test

.PHONY: bench site pdf package
bench: $(BUILD)/dse.wasm $(BUILD)/scalar.wasm
	$(NODE) tools/bench.mjs
site:
	$(PYTHON) tools/site.py
pdf: site
	$(PYTHON) tools/spec_pdf.py
package:
	$(PYTHON) tools/package.py
