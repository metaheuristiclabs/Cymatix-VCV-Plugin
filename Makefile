# If RACK_DIR is not defined when calling the Makefile, default to two directories above
RACK_DIR ?= ../..

FLAGS +=
CFLAGS +=
CXXFLAGS +=

SOURCES += $(wildcard src/*.cpp)
# In-module renderer: the engine, and QuickJS (MIT) to run the patch
SOURCES += $(wildcard src/native/*.cpp)
QUICKJS_SOURCES := src/quickjs/quickjs.c src/quickjs/libregexp.c src/quickjs/libunicode.c src/quickjs/cutils.c src/quickjs/xsum.c
SOURCES += $(QUICKJS_SOURCES)

DISTRIBUTABLES += res
DISTRIBUTABLES += $(wildcard LICENSE*)
DISTRIBUTABLES += README.md CHANGELOG.md
DISTRIBUTABLES += examples

include $(RACK_DIR)/arch.mk

# The browser bridge uses sockets: Winsock on Windows.
# The in-module renderer finds OpenGL through Rack (glfwGetProcAddress).
ifdef ARCH_WIN
	LDFLAGS += -lws2_32
endif

# On Linux, calls inside the plugin go to the plugin's own functions. Rack
# exports C functions with the same names as some of QuickJS's (jansson's
# utf8_encode, for one), and without this the plugin's QuickJS called Rack's
# copy and crashed on the first non-ASCII text it handled.
ifdef ARCH_LIN
	LDFLAGS += -Wl,-Bsymbolic-functions
endif

# QuickJS needs exact floating point (JavaScript numbers), so it is built
# without Rack's fast-math flag, and its own warnings are left to upstream.
QUICKJS_OBJECTS := $(patsubst %, build/%.o, $(QUICKJS_SOURCES))
$(QUICKJS_OBJECTS): CFLAGS += -fno-unsafe-math-optimizations -fno-fast-math -std=gnu11 -w

include $(RACK_DIR)/plugin.mk
