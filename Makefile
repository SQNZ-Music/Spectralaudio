#!/usr/bin/make -f
# Kaskade – braucht DPF im Unterordner "dpf" (Submodul)
DPF_PATH ?= dpf
NAME = Kaskade
export CXXFLAGS += -I. -Isrc
FILES_DSP = src/Plugin.cpp src/Waves.cpp
FILES_UI  = src/UI.cpp
UI_TYPE = opengl
USE_FILE_BROWSER = true
DPF_BUILD_DIR = build
DPF_TARGET_DIR = bin
include $(DPF_PATH)/Makefile.plugins.mk
TARGETS = vst3
all: $(TARGETS)
-include $(ALL_OBJS:%.o=%.d)
