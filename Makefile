# packzero build, verification and benchmark rules
CC ?= gcc
CXX ?= g++
ARM_CC ?= arm-none-eabi-gcc
PYTHON ?= python3
AR ?= ar
PREFIX ?= /usr/local

BUILD := build
RESULTS := results
# Comparison baselines (mpack, CMP, CWPack, msgpack-c) are not bundled with this
# repository. Point PACKZERO_BASELINES at a directory that contains them.
PACKZERO_BASELINES ?= ../third_party
TP := $(PACKZERO_BASELINES)
WARN := -Wall -Wextra -Werror
BENCH_CFLAGS := -O2 -DNDEBUG -fno-stack-protector
WRAP := -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc -Wl,--wrap=free

# Library build (host): static and shared.
LIB := libpackzero.a
SHLIB := libpackzero.so
LIB_CFLAGS := -std=c89 -pedantic -O2 $(WARN) -Iinclude -fPIC

.PHONY: all test test-asan matrix stress bench size audit demo mt brute brute-deep reproduce clean lib shared install

all: test test-asan matrix stress brute audit demo

dirs:
	@mkdir -p $(BUILD) $(BUILD)/bench $(RESULTS)

test: dirs
	$(CC) -std=c99 -O2 -DNDEBUG $(WARN) -Iinclude src/packzero.c tests/test_packzero.c -o $(BUILD)/test_packzero
	$(BUILD)/test_packzero > $(RESULTS)/test_output.txt
	@cat $(RESULTS)/test_output.txt

test-asan: dirs
	$(CC) -std=gnu99 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer $(WARN) -Iinclude src/packzero.c tests/test_packzero.c -o $(BUILD)/test_asan
	ASAN_OPTIONS=detect_leaks=0 $(BUILD)/test_asan > $(RESULTS)/test_asan_output.txt
	@tail -n 3 $(RESULTS)/test_asan_output.txt

matrix: dirs
	@set -e; \
	FLAGS="-O2 -DNDEBUG $(WARN) -Iinclude"; \
	$(CC) $$FLAGS src/packzero.c tests/test_config_matrix.c -o $(BUILD)/matrix_full; \
	$(CC) $$FLAGS -DPACKZERO_ENABLE_FLOAT=0 -DPACKZERO_ENABLE_FLOAT64=0 -DPACKZERO_ENABLE_INT64=0 -DPACKZERO_ENABLE_EXT=0 -DPACKZERO_ENABLE_TIMESTAMP=0 -DPACKZERO_ENABLE_ERROR_STRING=0 src/packzero.c tests/test_config_matrix.c -o $(BUILD)/matrix_min; \
	$(CC) $$FLAGS -DPACKZERO_SIZE_TYPE=packzero_u16 -DEXPECT_SIZE16=1 src/packzero.c tests/test_config_matrix.c -o $(BUILD)/matrix_size16; \
	$(CC) $$FLAGS -DPACKZERO_ENABLE_EXT=0 -DPACKZERO_ENABLE_TIMESTAMP=1 src/packzero.c tests/test_config_matrix.c -o $(BUILD)/matrix_timestamp; \
	$(CC) -std=c89 -pedantic-errors -O2 $(WARN) -Wdeclaration-after-statement -Iinclude -c src/packzero.c -o $(BUILD)/strict_memcpy.o; \
	$(CC) -std=c89 -pedantic-errors -O2 $(WARN) -Wdeclaration-after-statement -DPACKZERO_USE_LIBC_MEMCPY=0 -Iinclude -c src/packzero.c -o $(BUILD)/strict_nolibc.o; \
	printf '#include "packzero.h"\nint main(void){packzero_writer w;unsigned char b[8];packzero_writer_init(&w,b,8);packzero_write_nil(&w);return packzero_writer_error(&w);}\n' > $(BUILD)/cpp_check.cpp; \
	$(CXX) -std=c++11 -Wall -Wextra -Werror -Iinclude $(BUILD)/cpp_check.cpp $(BUILD)/strict_memcpy.o -o $(BUILD)/cpp_check; \
	printf '#include "packzero.h"\nint main(void){packzero_writer w;packzero_reader r;unsigned char b[64];packzero_u32 u=0;packzero_i32 i=0;packzero_size_t n=0;const packzero_u8 *p=(const packzero_u8 *)0;int x=0;packzero_writer_init(&w,b,64);packzero_write_nil(&w);packzero_write_bool(&w,1);packzero_write_uint(&w,300u);packzero_write_int(&w,-40);packzero_write_array_header(&w,3);packzero_write_map_header(&w,2);packzero_write_str(&w,"abc",3);packzero_write_bin(&w,"xy",2);packzero_reader_init(&r,b,packzero_writer_size(&w));packzero_peek_type(&r);packzero_read_array_header(&r,&n);packzero_read_map_header(&r,&n);packzero_read_uint(&r,&u);packzero_read_int(&r,&i);packzero_read_bool(&r,&x);packzero_read_str(&r,&p,&n);packzero_read_bin(&r,&p,&n);return (int)(u+i+n+(packzero_size_t)x);}\n' > $(BUILD)/header_c89.c; \
	$(CC) -std=c89 -pedantic-errors -O2 $(WARN) -Wdeclaration-after-statement -Iinclude $(BUILD)/header_c89.c $(BUILD)/strict_memcpy.o -o $(BUILD)/header_c89; \
	{ ./$(BUILD)/matrix_full; ./$(BUILD)/matrix_min; ./$(BUILD)/matrix_size16; ./$(BUILD)/matrix_timestamp; ./$(BUILD)/cpp_check && echo "cpp_header_ok"; ./$(BUILD)/header_c89 && echo "strict_c89_header_ok"; echo "strict_c89_memcpy_ok"; echo "strict_c89_nolibc_ok"; } > $(RESULTS)/config_matrix.txt; \
	cat $(RESULTS)/config_matrix.txt

stress: dirs
	$(CC) -std=gnu99 -O2 -DNDEBUG $(WARN) -Iinclude -c src/packzero.c -o $(BUILD)/stress_lib.o
	$(CC) -std=gnu99 -O2 -DNDEBUG $(WARN) -Iinclude -c tests/stress_test.c -o $(BUILD)/stress_test.o
	$(CC) $(BUILD)/stress_test.o $(BUILD)/stress_lib.o $(WRAP) -o $(BUILD)/stress_test
	$(BUILD)/stress_test > $(RESULTS)/stress_output.txt
	@cat $(RESULTS)/stress_output.txt
	@if command -v $(ARM_CC) >/dev/null 2>&1; then \
		$(ARM_CC) -mcpu=cortex-m0plus -mthumb -Os -std=c89 -pedantic-errors -Wall -Wextra -Werror -ffreestanding -fno-stack-protector -DNDEBUG -Iinclude -c src/packzero.c -o $(BUILD)/packzero_cm0p.o; \
	fi

# Adversarial brute-force suite: exhaustive prefix enumeration, exhaustive truncation,
# exhaustive single-bit corruption, hostile length prefixes, writer capacity boundaries,
# unaligned buffers, deep nesting and randomized round-trips, under ASan + UBSan + LSan
# across five size-domain and feature configurations.
BRUTE_SAN := -std=gnu99 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer $(WARN)
BRUTE_MIN := -DPACKZERO_ENABLE_FLOAT=0 -DPACKZERO_ENABLE_FLOAT64=0 -DPACKZERO_ENABLE_INT64=0 -DPACKZERO_ENABLE_EXT=0 -DPACKZERO_ENABLE_TIMESTAMP=0
BRUTE_RUN := ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=print_stacktrace=1

brute: dirs
	@set -e; \
	: > $(RESULTS)/brute_output.txt; \
	$(CC) $(BRUTE_SAN) -Iinclude src/packzero.c tests/brute_test.c -o $(BUILD)/brute_default -lm; \
	$(CC) $(BRUTE_SAN) -Iinclude -DPACKZERO_SIZE_TYPE=packzero_u16 src/packzero.c tests/brute_test.c -o $(BUILD)/brute_size16 -lm; \
	$(CC) $(BRUTE_SAN) -Iinclude -include stdint.h -DPACKZERO_SIZE_TYPE=uint64_t src/packzero.c tests/brute_test.c -o $(BUILD)/brute_size64 -lm; \
	$(CC) $(BRUTE_SAN) -Iinclude $(BRUTE_MIN) src/packzero.c tests/brute_test.c -o $(BUILD)/brute_min -lm; \
	$(CC) $(BRUTE_SAN) -Iinclude -DPACKZERO_USE_LIBC_MEMCPY=0 src/packzero.c tests/brute_test.c -o $(BUILD)/brute_nolibc -lm; \
	for c in default size16 size64 min nolibc; do \
		echo "== config $$c" >> $(RESULTS)/brute_output.txt; \
		env $(BRUTE_RUN) $(BUILD)/brute_$$c >> $(RESULTS)/brute_output.txt 2>&1; \
	done; \
	$(CC) -std=c99 -O2 -DNDEBUG $(WARN) -Iinclude src/packzero.c tests/brute_test.c -o $(BUILD)/brute_fast -lm; \
	echo "== config release_o2" >> $(RESULTS)/brute_output.txt; \
	$(BUILD)/brute_fast --deep >> $(RESULTS)/brute_output.txt 2>&1; \
	grep -E "BRUTE_RESULT|total_checks|BRUTE_FAIL" $(RESULTS)/brute_output.txt; \
	if grep -q "BRUTE_RESULT,FAIL" $(RESULTS)/brute_output.txt; then exit 1; fi

brute-deep: dirs
	@set -e; \
	$(CC) -std=gnu99 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer $(WARN) -Iinclude \
		src/packzero.c tests/brute_test.c -o $(BUILD)/brute_deep -lm; \
	env $(BRUTE_RUN) $(BUILD)/brute_deep --deep > $(RESULTS)/brute_deep_output.txt 2>&1; \
	tail -n 4 $(RESULTS)/brute_deep_output.txt

bench: dirs
	@if [ ! -f "$(TP)/mpack/src/mpack.h" ] || [ ! -f "$(TP)/cmp/cmp.h" ] || [ ! -f "$(TP)/CWPack/src/cwpack.h" ] || [ ! -f "$(TP)/msgpack-c/include/msgpack.h" ]; then \
		echo "bench: comparison baselines not found in $(TP)." >&2; \
		echo "Place mpack 1.1, CMP 20, CWPack 1.4 and msgpack-c 8.0 there, or set PACKZERO_BASELINES=<dir>." >&2; \
		exit 1; \
	fi
	@set -e; \
	CFLAGS="$(BENCH_CFLAGS)"; \
	$(CC) $$CFLAGS -Iinclude -c src/packzero.c -o $(BUILD)/bench/packzero.o; \
	for f in mpack-common mpack-platform mpack-reader mpack-writer mpack-expect mpack-node; do $(CC) $$CFLAGS -I$(TP)/mpack/src -c $(TP)/mpack/src/$$f.c -o $(BUILD)/bench/$$f.o; done; \
	$(CC) $$CFLAGS -I$(TP)/cmp -c $(TP)/cmp/cmp.c -o $(BUILD)/bench/cmp.o; \
	$(CC) $$CFLAGS -I$(TP)/CWPack/src -c $(TP)/CWPack/src/cwpack.c -o $(BUILD)/bench/cwpack.o; \
	for f in objectc unpack version vrefbuffer zone; do $(CC) $$CFLAGS -I$(TP)/msgpack-c/include -c $(TP)/msgpack-c/src/$$f.c -o $(BUILD)/bench/mp_$$f.o; done; \
	$(CC) $$CFLAGS -std=gnu99 -Iinclude -I$(TP)/mpack/src -I$(TP)/cmp -I$(TP)/CWPack/src -I$(TP)/msgpack-c/include -c bench/bench_compare.c -o $(BUILD)/bench/bench_compare.o; \
	$(CC) $(BUILD)/bench/bench_compare.o $(BUILD)/bench/packzero.o $(BUILD)/bench/mpack-*.o $(BUILD)/bench/cmp.o $(BUILD)/bench/cwpack.o $(BUILD)/bench/mp_*.o $(WRAP) -o $(BUILD)/bench/bench_compare; \
	$(BUILD)/bench/bench_compare > $(RESULTS)/bench_raw.csv; \
	cat $(RESULTS)/bench_raw.csv

size:
	ARM_CC="$(ARM_CC)" CC="$(CC)" PACKZERO_BASELINES="$(TP)" bash scripts/size_report.sh
	@for f in $(RESULTS)/size_host.csv $(RESULTS)/size_arm.csv $(RESULTS)/stack_arm.csv $(RESULTS)/context_arm.csv; do if [ -f $$f ]; then echo "--- $$f"; cat $$f; fi; done

audit: dirs
	$(PYTHON) scripts/audit.py > $(RESULTS)/audit.txt
	@cat $(RESULTS)/audit.txt

demo: dirs
	$(CC) -std=c99 -O2 $(WARN) -DPACKZERO_ENABLE_ERROR_STRING=1 -Iinclude src/packzero.c examples/telemetry_demo.c -o $(BUILD)/telemetry_demo
	$(CC) -std=c99 -O2 $(WARN) -Iinclude src/packzero.c examples/simple.c -o $(BUILD)/simple
	$(BUILD)/simple > $(RESULTS)/simple_output.txt
	$(BUILD)/telemetry_demo > $(RESULTS)/demo_output.txt
	@cat $(RESULTS)/simple_output.txt $(RESULTS)/demo_output.txt

# High-concurrency (server) throughput benchmark: pthreads, lock-free.
mt: dirs
	$(CC) -O2 -pthread $(WARN) -Iinclude src/packzero.c bench/mt_throughput.c -o $(BUILD)/mt_throughput
	@> $(RESULTS)/mt_throughput.txt; \
	for t in 1 2 4 8 16; do $(BUILD)/mt_throughput $$t 400000 >> $(RESULTS)/mt_throughput.txt; done
	@cat $(RESULTS)/mt_throughput.txt

reproduce:
	bash scripts/reproduce.sh

# --- Library build (static / shared) ---
$(BUILD)/packzero_lib.o: src/packzero.c include/packzero.h | dirs
	$(CC) $(LIB_CFLAGS) -c src/packzero.c -o $@

lib: $(BUILD)/$(LIB)

$(BUILD)/$(LIB): $(BUILD)/packzero_lib.o
	$(AR) rcs $@ $^

shared: $(BUILD)/$(SHLIB)

$(BUILD)/$(SHLIB): $(BUILD)/packzero_lib.o
	$(CC) -shared -o $@ $^

install: $(BUILD)/$(LIB) $(BUILD)/$(SHLIB)
	install -d $(DESTDIR)$(PREFIX)/lib $(DESTDIR)$(PREFIX)/include
	install -m 644 $(BUILD)/$(LIB) $(BUILD)/$(SHLIB) $(DESTDIR)$(PREFIX)/lib/
	install -m 644 include/packzero.h $(DESTDIR)$(PREFIX)/include/

clean:
	rm -rf $(BUILD)