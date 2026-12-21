# If RACK_DIR is not defined when calling the Makefile, default to two directories above
RACK_DIR ?= ../..

FLAGS +=
CFLAGS +=
CXXFLAGS +=

SOURCES += $(wildcard src/*.cpp)

DISTRIBUTABLES += res
DISTRIBUTABLES += $(wildcard LICENSE*)
DISTRIBUTABLES += README.md CHANGELOG.md
DISTRIBUTABLES += examples

include $(RACK_DIR)/arch.mk

# The visualizer bridge uses sockets: Winsock on Windows.
ifdef ARCH_WIN
	LDFLAGS += -lws2_32
endif

include $(RACK_DIR)/plugin.mk
