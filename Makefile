CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic -Wshadow -Wmissing-prototypes \
	-Wstrict-prototypes -Wvla -Wimplicit-fallthrough
CPPFLAGS += -Isrc/sim -Isrc/audio -Isrc/client
RAYLIB_CFLAGS = $(shell pkg-config --cflags raylib)
RAYLIB_LIBS = $(shell pkg-config --libs raylib)
CLANG_FORMAT ?= $(shell command -v clang-format || xcrun --find clang-format)

CORE := $(wildcard src/sim/*.c src/audio/*.c) src/client/selection.c src/client/telemetry.c
CLIENT := $(filter-out $(CORE),$(wildcard src/client/*.c))
TESTS := $(wildcard test/*.c)
HEADERS := $(wildcard src/*/*.h test/*.h)
OBJECTS := $(patsubst %.c,build/%.o,$(CORE) $(CLIENT) $(TESTS))

.PHONY: all run test smoke format check-format clean
all: brinefall

brinefall: $(filter build/src/%,$(OBJECTS))
	$(CC) $(CFLAGS) $(LDFLAGS) $^ $(RAYLIB_LIBS) -lm -o $@

build/tests: $(patsubst %.c,build/%.o,$(CORE) $(TESTS))
	$(CC) $(CFLAGS) $(LDFLAGS) $^ -lm -o $@

$(patsubst %.c,build/%.o,$(CLIENT)): CPPFLAGS += $(RAYLIB_CFLAGS)
build/%.o: %.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

-include $(OBJECTS:.o=.d)

# Pass game flags through ARGS, for example: make run ARGS=--telemetry
run: brinefall
	./brinefall $(ARGS)

test: build/tests
	./build/tests

smoke: brinefall
	./brinefall --smoke

format check-format:
	$(CLANG_FORMAT) $(if $(filter format,$@),-i,--dry-run --Werror) $(CORE) $(CLIENT) $(TESTS) $(HEADERS)

clean:
	$(RM) brinefall build/tests build/tests-sanitized $(OBJECTS) $(OBJECTS:.o=.d)

.PHONY: sanitize
sanitize:
	@mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) -O1 -g -fsanitize=address,undefined $(CORE) $(TESTS) -lm -o build/tests-sanitized
	./build/tests-sanitized

# Clang Static Analyzer: traces paths through each file and prints any findings.
ANALYZER ?= clang
.PHONY: analyze
analyze:
	@for file in $(CORE) $(CLIENT) $(TESTS); do \
		$(ANALYZER) -std=c11 $(CPPFLAGS) $(RAYLIB_CFLAGS) --analyze \
			-Xclang -analyzer-output=text -o /dev/null $$file || exit 1; \
	done
