LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE    := totalmods
LOCAL_SRC_FILES := main.cpp mod/config.cpp mod/logger.cpp
LOCAL_CPPFLAGS  := -O2
LOCAL_LDLIBS    := -llog -ldl -lOpenSLES
include $(BUILD_SHARED_LIBRARY)
