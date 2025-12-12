.PHONY: all clean run cppcheck

prog=cli

# Support switch to shell mode  (need link readline library)
support_shell_mode ?= 0

# In Windows, env variable $OS is "Windows_NT"
ifeq ($(OS)_, _)
OS := $(shell uname -s)
endif


# In my windows I use mingw-gcc, OS is "MINGW64_NT-10.0-22631"
ifeq ($(OS),Linux)

cflags += -DWIN=0
cflags += -fsanitize=address

ifeq ($(support_shell_mode),1)
cflags += -DSHELL_MODE
ldflags += -lreadline -ltermcap
endif

else ifeq ($(OS),Windows_NT)
cflags += -DWIN=1
else

$(error Unsupported platform: $(OS))

endif


srcs = $(wildcard *.c)
bins = $(srcs:%.c=%.out)

use_musl_gcc ?= 0
release ?= 0


ifeq ($(use_musl_gcc),1)

CC = musl-gcc
cflags += -O2 -Wall -Werror -std=gnu11 -static

else # use gcc

CC = gcc
cflags += -Wall -Werror -std=gnu11 -Wno-unused-result

ifeq ($(release),1)
cflags += -O2
else
cflags += -g3
endif


# to build with the Undefined Behaviour sanitiser
# cflags += -pedantic

endif

default: $(prog)

$(prog): cli.c
	$(CC) $^ -o $@ $(cflags) $(ldflags)

all: $(bins)

%.out:%.c
	$(CC) $^ -o $@ $(cflags) $(ldflags)

clean:
	rm -f ./*.out

run:
	# @echo "`date +'%F %T'` ASan: AddressSanitizer detection is enabled."
	# ASAN_OPTIONS=quarantine_size=67108864;sleep_before_dying=60;abort_on_error=1;print_stats=1;log_path=./;unmap_shadow_on_exit=1;disable_core=0 \SAN_OPTIONS=quarantine_size=67108864;sleep_before_dying=60;abort_on_error=1;print_stats=1;log_path=./;unmap_shadow_on_exit=1;disable_core=0 \
		./$(bin)
	./$(bin)

cppcheck:
	cppcheck cli.c
