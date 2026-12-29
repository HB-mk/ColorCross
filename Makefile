.SUFFIXES:

ifeq ($(strip $(DEVKITARM)),)
$(error Please set DEVKITARM)
endif

TOPDIR := $(CURDIR)

include $(DEVKITARM)/3ds_rules

TARGET := ColorCross
BUILD := build
SOURCES := source
INCLUDES := include

ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft

CFLAGS := -g -Wall -O2 -mword-relocations \
          -ffunction-sections $(ARCH)

CFLAGS += $(INCLUDE) -D__3DS__

LDFLAGS := -specs=3dsx.specs -g $(ARCH)

LIBS := -lctru -lm

APP_TITLE := Color Cross
APP_DESCRIPTION := A color direction puzzle
APP_AUTHOR := HB-mk
