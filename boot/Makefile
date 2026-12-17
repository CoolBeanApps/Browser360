OXDK_DIR ?= ../../oxdk
OXDK_TARGET := xbox360
SRCS := main.c payload.S
XEX_TITLE := Browser360Boot
XENON_ABI := 1
XDK_LIBS := xapilib,xboxkrnl,libcMT
CFLAGS := -O2 -Wall -Wno-ignored-attributes
include $(OXDK_DIR)/oxdk.mk
main.o: package.h
