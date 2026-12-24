# Tests (included by the top-level Makefile).
#   toolkit/   native toolkit and shell-model tests: build/tests/<name> (no win32 shim)
#   w32/       shim-level tests and demos: build/tests/w32/<name>; linked with
#              unresolved symbols ignored so a partial shim can be exercised
#   headless/  scripts driving the programs under Xvfb with xdotool
#   check.sh   make check: what runs without Microsoft files
#   demo.sh    run a demo on the current display

TOOLKIT_TESTS = $(patsubst tests/toolkit/%.cpp,build/tests/%,$(wildcard tests/toolkit/*.cpp))
W32_TESTS     = $(patsubst tests/w32/%.cpp,build/tests/w32/%,$(wildcard tests/w32/*.cpp))
NATIVE_OBJS   = $(patsubst %.cpp,$(O)/%.o,$(WUX_NATIVE) wux/w32/utf.cpp) $(SHELLOBJS)

$(O)/tests/toolkit/lhdatatest.o $(O)/tests/toolkit/keyicontest.o $(O)/tests/toolkit/starticontest.o: CXXFLAGS += -Iliblhde
$(O)/tests/toolkit/cattest.o: CXXFLAGS += -Iliblhcat $(SQLITE_CFLAGS)
$(O)/tests/toolkit/%.o: tests/toolkit/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@
build/tests/%: $(O)/tests/toolkit/%.o $(NATIVE_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) -o $@ $^ $(LDLIBS)
build/tests/luxviewtest: $(O)/apps/luxview/model_native.o   # luxview's view model, no win32
build/tests/mupftest: $(O)/apps/mupf/layout_native.o     # mupf's layout and render cache, no win32, no mupdf
build/tests/mdtest: $(O)/apps/mupf/markdown_native.o $(patsubst %,$(O)/apps/mupf/vendor/md4c/%.o,md4c md4c-html entity)   # mupf's Markdown, md4c
build/tests/starticontest: LDLIBS += -Lbuild/lib -Wl,--no-as-needed -lwuxtheme '-Wl,-rpath,$$ORIGIN/../lib'   # the style flags
build/tests/starticontest: | $(UTSO)

$(O)/tests/w32/%.o: tests/w32/%.cpp
	@mkdir -p $(dir $@)
	$(W32CXX) -c $< -o $@
build/tests/w32/%: $(O)/tests/w32/%.o $(W32DEPS)
	@mkdir -p $(dir $@)
	$(CXX) -o $@ $< $(W32LINK) $(LDLIBS) -no-pie -Wl,--unresolved-symbols=ignore-all
build/tests/w32/filedlgtest: $(O)/tests/w32/filedlgtest.o $(FILEDLGLIB) $(EXPLSHARED) $(W32DEPS)
	@mkdir -p $(dir $@)
	$(CXX) -o $@ $< $(FILEDLGLIB) $(EXPLSHARED) $(W32LINK) $(LDLIBS) -no-pie
build/tests/w32/fileopuitest: $(O)/tests/w32/fileopuitest.o $(FILEDLGLIB) $(EXPLSHARED) $(W32DEPS)
	@mkdir -p $(dir $@)
	$(CXX) -o $@ $< $(FILEDLGLIB) $(EXPLSHARED) $(W32LINK) $(LDLIBS) -no-pie
build/tests/w32/folderpictest: $(O)/tests/w32/folderpictest.o $(FILEDLGLIB) $(EXPLSHARED) $(W32DEPS)
	@mkdir -p $(dir $@)
	$(CXX) -o $@ $< $(FILEDLGLIB) $(EXPLSHARED) $(W32LINK) $(LDLIBS) -no-pie

# kerneltest's resources beside it: test.res and comdlg32.res. tests/w32/test.res is checked in like every .res in the tree
# (windres only when test.rc or pal.bmp changes)
tests/w32/test.res: tests/w32/test.rc tests/w32/pal.bmp
	$(call run_windres,-I tests/w32)
build/tests/w32/test.res: tests/w32/test.res
	@mkdir -p $(dir $@)
	cp $< $@
build/tests/w32/comdlg32.res: wux/rc/comdlg32.res
	@mkdir -p $(dir $@)
	cp $< $@
TEST_DATA = build/tests/w32/test.res build/tests/w32/comdlg32.res

# slowfs.so: the LD_PRELOAD shim that makes a tree as slow as a network mount (tests/headless/slowfs.c, slowpath.sh)
SLOWFS = build/tests/slowfs.so
$(SLOWFS): tests/headless/slowfs.c
	@mkdir -p $(dir $@)
	$(CC) -g -O1 -Wall -Wno-nonnull-compare -fPIC -shared -o $@ $< -pthread $(if $(filter Linux,$(shell uname -s)),-ldl,-lexecinfo)

# xcalls.so: the LD_PRELOAD shim that logs a program's X round trips and presents (tests/headless/xcalls.c, timerbusy.sh)
XCALLS = build/tests/xcalls.so
$(XCALLS): tests/headless/xcalls.c
	@mkdir -p $(dir $@)
	$(CC) -g -O1 -Wall -fPIC -shared $(shell pkg-config --cflags x11 2>/dev/null) -o $@ $< $(if $(filter Linux,$(shell uname -s)),-ldl,-lexecinfo)

# activewatch: the pixels a focus change paints, read in a tight loop (tests/headless/activewatch.c, activation.sh)
ACTIVEWATCH = build/tests/activewatch
$(ACTIVEWATCH): tests/headless/activewatch.c
	@mkdir -p $(dir $@)
	$(CC) -O2 -Wall -Wextra $(shell pkg-config --cflags --libs x11 2>/dev/null || echo -lX11) -o $@ $<

tests: $(TOOLKIT_TESTS) $(W32_TESTS) $(TEST_DATA) $(SLOWFS) $(XCALLS) $(ACTIVEWATCH)
w32test: $(W32_TESTS) $(TEST_DATA)
check: all check-poison
	tests/check.sh
# win32 C++ cannot call glibc's wide functions (wchar_t is 16 bits there; flxp_crt.h poisons the names): a probe calling
# wcslen must fail to compile where the same probe calling flxp_wcslen compiles; and a loop counting 16-bit units, built
# at -O2, must not become a call of the libc's wcslen (clang's loop idioms; W32FLAGS' -fno-builtin-wcslen)
POISON_PROBE = printf '\043include <string>\nunsigned long f(const wchar_t* p) { return %s((const unsigned short*)p); }\n'
check-poison:
	@$(POISON_PROBE) flxp_wcslen | $(CXX) -std=c++17 $(W32FLAGS) -x c++ -fsyntax-only - || { echo "FAIL  check-poison: the probe does not compile with flxp_wcslen"; exit 1; }
	@if $(POISON_PROBE) wcslen | $(CXX) -std=c++17 $(W32FLAGS) -x c++ -fsyntax-only - 2>/dev/null; then \
	    echo "FAIL  check-poison: glibc's wcslen compiles in win32 C++"; exit 1; \
	else echo "ok    check-poison: glibc's wide functions do not compile in win32 C++"; fi
	@printf 'unsigned long f(const unsigned short* s) { unsigned long n = 0; while (s[n]) n++; return n; }\n' \
	    | $(CXX) -std=c++17 -O2 $(W32FLAGS) -x c++ -c -o build/check-wcslen.o - \
	    && if nm -u build/check-wcslen.o | grep -q wcslen; then echo "FAIL  check-poison: a 16-bit length loop compiles to the libc's wcslen"; rm -f build/check-wcslen.o; exit 1; \
	    else echo "ok    check-poison: a 16-bit length loop stays a loop (no libc wcslen)"; rm -f build/check-wcslen.o; fi

-include $(patsubst build/tests/%,$(O)/tests/toolkit/%.d,$(TOOLKIT_TESTS)) $(patsubst build/tests/w32/%,$(O)/tests/w32/%.d,$(W32_TESTS))
.PHONY: tests w32test check check-poison
.PRECIOUS: $(O)/tests/toolkit/%.o $(O)/tests/w32/%.o
