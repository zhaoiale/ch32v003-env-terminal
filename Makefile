# CH32V003 环境监测终端
# 编译:      make build
# 清理:      make clean
# 烧录:      用 WCH-LinkE + MounRiver/OpenOCD，见 README

TARGET := main
TARGET_MCU ?= CH32V003

ADDITIONAL_C_FILES := $(wildcard src/*.c)
EXTRA_CFLAGS += -Isrc

include third_party/ch32fun/ch32fun.mk

flash: cv_flash
clean: cv_clean
