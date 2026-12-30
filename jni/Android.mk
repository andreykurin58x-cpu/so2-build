LOCAL_PATH := $(call my-dir)

# ImGui будет скачан в jni/third_party/imgui скриптом сборки
IMGUI_PATH := third_party/imgui

include $(CLEAR_VARS)
LOCAL_MODULE    := so2_menu
LOCAL_CFLAGS    := -Wall -Wno-unused-parameter -O2 -fvisibility=hidden
LOCAL_CPPFLAGS  := -std=c++17 -frtti -fexceptions

LOCAL_SRC_FILES := \
    main.cpp \
    $(IMGUI_PATH)/imgui.cpp \
    $(IMGUI_PATH)/imgui_draw.cpp \
    $(IMGUI_PATH)/imgui_tables.cpp \
    $(IMGUI_PATH)/imgui_widgets.cpp \
    $(IMGUI_PATH)/backends/imgui_impl_opengl3.cpp \
    $(IMGUI_PATH)/backends/imgui_impl_android.cpp

LOCAL_C_INCLUDES := $(LOCAL_PATH) $(LOCAL_PATH)/third_party/imgui $(LOCAL_PATH)/third_party/imgui/backends
LOCAL_LDLIBS    := -llog -landroid -lEGL -lGLESv3

include $(BUILD_SHARED_LIBRARY)
