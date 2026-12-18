OXDK_DIR ?= ../../oxdk
OXDK_TARGET := xbox360
SRCS := main.c core.c ../menu/vendor/mbedtls/library/sha256.c \
        ../menu/vendor/mbedtls/library/platform_util.c
XEX_TITLE := Browser360Updater
XENON_ABI := 1
XDK_LIBS := xapilib,d3d9,xboxkrnl,libcMT
CFLAGS := -O2 -Wall -Wno-ignored-attributes -I../menu/vendor/mbedtls/include \
          -I../menu/vendor/x360https -DMBEDTLS_CONFIG_FILE=\"mbedtls_config_xbox.h\"
include $(OXDK_DIR)/oxdk.mk
main.o: ../menu/update_paths.h
