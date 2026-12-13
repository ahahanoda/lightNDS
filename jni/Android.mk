LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := ndscore
LOCAL_SRC_FILES := native_bridge.cpp \
    $(patsubst $(LOCAL_PATH)/%,%,$(wildcard $(LOCAL_PATH)/core/*.cpp))
LOCAL_C_INCLUDES := $(LOCAL_PATH)/core
LOCAL_ARM_MODE := arm
LOCAL_ARM_NEON := true
LOCAL_CFLAGS := -O3 -march=armv7-a -mtune=cortex-a8 -mfpu=neon -mfloat-abi=softfp \
    -ffast-math -fomit-frame-pointer
LOCAL_LDLIBS := -llog -landroid
include $(BUILD_SHARED_LIBRARY)
