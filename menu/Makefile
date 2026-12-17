OXDK_DIR ?= ../../oxdk
OXDK_TARGET := xbox360
MBEDTLS_SRCS := $(wildcard vendor/mbedtls/library/*.c)
SRCS := main.c report.c updates.c json.c qrcodegen.c https_xbox.c $(MBEDTLS_SRCS)
XEX_TITLE := Browser360Menu
XENON_ABI := 1
XDK_LIBS := xapilib,d3d9,xboxkrnl,xnet,libcMT
CFLAGS := -O2 -Wall -Wno-ignored-attributes -Ivendor/mbedtls/include \
          -Ivendor/x360https -DMBEDTLS_CONFIG_FILE=\"mbedtls_config_xbox.h\"
include $(OXDK_DIR)/oxdk.mk
main.o report.o updates.o: report.h
main.o: update_paths.h
