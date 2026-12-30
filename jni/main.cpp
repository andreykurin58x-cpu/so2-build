#include <jni.h>
#include <android/log.h>
#include <android/native_window.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <dlfcn.h>
#include <link.h>
#include <sys/mman.h>
#include <unistd.h>
#include <atomic>
#include <mutex>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <cfloat>
#include <vector>

#include "offsets.hpp"
#include "imgui.h"
#include "imgui_impl_android.h"
#include "imgui_impl_opengl3.h"

#define LOG_TAG "SO2Menu"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

// ============================================================================
// Настройки
// ============================================================================
struct Config {
    bool  esp_enabled  = true;
    bool  esp_box      = true;
    bool  esp_health   = true;
    bool  esp_name     = true;
    bool  esp_snapline = false;
    float box_color[4] = {1.0f, 0.2f, 0.25f, 1.0f};
    float box_thick    = 1.6f;
    int   hp_off       = 0x10;
    int   armor_off    = 0x14;
} cfg;

static uintptr_t g_unity_base = 0;
static std::atomic<bool> g_running{false};

template <typename T>
static bool rmem(uintptr_t addr, T& out) {
    if (addr < 0x10000000ULL || addr > 0x800000000000ULL) return false;
    memcpy(&out, (void*)addr, sizeof(T));
    return true;
}

struct Vec3 { float x, y, z; };

static uintptr_t find_libunity() {
    uintptr_t found = 0;
    dl_iterate_phdr([](struct dl_phdr_info* info, size_t, void* data) -> int {
        if (info->dlpi_name && strstr(info->dlpi_name, "libunity.so")) {
            *(uintptr_t*)data = info->dlpi_addr;
            return 1;
        }
        return 0;
    }, &found);
    return found;
}

// ============================================================================
// IL2CPP C API (wrapper-адреса из api-il2cpp.txt дампа 1.2.0)
// Вызывать ТОЛЬКО из потока игры (рендер-поток внутри eglSwapBuffers — уже подключён к IL2CPP)
// ============================================================================
using DomainGet_t          = void* (*)();
using DomainAssemblyOpen_t = void* (*)(void* domain, const char* name);
using AssemblyGetImage_t   = void* (*)(void* asm_ptr);
using ClassFromName_t      = void* (*)(void* image, const char* ns, const char* name);
using ClassGetType_t       = void* (*)(void* klass);
using TypeGetObject_t      = void* (*)(void* type_ptr);
using ArrayLength_t        = uint32_t (*)(void* arr);
using ClassGetField_t      = void* (*)(void* klass, const char* name);
using FieldGetOffset_t     = int32_t (*)(void* field);
using GetPlayerPos_t       = Vec3 (*)(void* self, const void* method_info);
using FindObjectsOfType_t  = void* (*)(void* type_obj, const void* method_info);

static void* find_il2cpp_class(const char* image_name, const char* ns, const char* cls_name) {
    auto domain_get = (DomainGet_t)(g_unity_base + 0x68E104C);
    auto asm_open   = (DomainAssemblyOpen_t)(g_unity_base + 0x68E1050);
    auto asm_image  = (AssemblyGetImage_t)(g_unity_base + 0x68E0EF0);
    auto class_from = (ClassFromName_t)(g_unity_base + 0x68E0F14);
    void* domain = domain_get();
    if (!domain) return nullptr;
    void* assembly = asm_open(domain, image_name);
    if (!assembly) return nullptr;
    void* image = asm_image(assembly);
    if (!image) return nullptr;
    return class_from(image, ns, cls_name);
}

// ============================================================================
// ESP: получение списка игроков и координат (вызывается из рендер-потока раз в 150 мс)
// ============================================================================
struct PlayerSnap { ImVec2 screen; float depth; uint16_t hp, armor; bool has_hp; };
static std::vector<PlayerSnap> g_esp_players;

using GetMainCamera_t  = uintptr_t (*)(const void* method_info);
using WorldToScreen_t  = Vec3 (*)(uintptr_t cam, Vec3 pos, const void* method_info);

static void update_esp() {
    static int64_t last_ms = 0;
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    int64_t now_ms = ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
    if (now_ms - last_ms < 150) return;
    last_ms = now_ms;

    static void* player_class = nullptr;
    static void* cached_type_obj = nullptr;
    if (!player_class) {
        player_class = find_il2cpp_class("Axlebolt.Standoff.Gameplay.Player.dll",
                                         "Axlebolt.Standoff.Gameplay.Player", "cxw");
        if (player_class) {
            // Точные смещения обфусцированных полей ydk берём через сам IL2CPP (FieldInfo::offset)
            void* ydk_class = find_il2cpp_class("Axlebolt.Standoff.Gameplay.Player.dll",
                                                "Axlebolt.Standoff.Gameplay.Player", "ydk");
            auto class_get_field = (ClassGetField_t)(g_unity_base + 0x68E0FA8);
            auto field_get_off   = (FieldGetOffset_t)(g_unity_base + 0x68E1120);
            if (ydk_class) {
                void* f_hp = class_get_field(ydk_class, "lwse");
                void* f_ar = class_get_field(ydk_class, "xrpa");
                if (f_hp) cfg.hp_off   = field_get_off(f_hp);
                if (f_ar) cfg.armor_off= field_get_off(f_ar);
            }
            LOGI("cxw class found, hp_off=0x%x", cfg.hp_off);
        } else return;
    }
    if (!cached_type_obj) {
        auto class_get_type  = (ClassGetType_t)(g_unity_base + 0x68E1024);
        auto type_get_object = (TypeGetObject_t)(g_unity_base + 0x68E1254);
        cached_type_obj = type_get_object(class_get_type(player_class));
        if (!cached_type_obj) return;
    }

    uintptr_t cam = ((GetMainCamera_t)(g_unity_base + so2::rva::Camera_get_main))(nullptr);
    if (!cam) return;
    auto w2s = (WorldToScreen_t)(g_unity_base + so2::rva::Camera_WorldToScreen);
    auto get_pos = (GetPlayerPos_t)(g_unity_base + so2::rva::Player_get_pos);
    auto find_objs = (FindObjectsOfType_t)(g_unity_base + 0x70AD0B8); // Object.FindObjectsOfType(Type)
    auto arr_len = (ArrayLength_t)(g_unity_base + 0x68E0ED0);

    uintptr_t arr = (uintptr_t)find_objs(cached_type_obj, nullptr);
    std::vector<PlayerSnap> out;
    if (arr) {
        uint32_t len = arr_len((void*)arr);
        if (len < 256) {
            float screen_h = ImGui::GetIO().DisplaySize.y;
            for (uint32_t i = 0; i < len && i < 64; i++) {
                uintptr_t p_obj = 0;
                if (!rmem(arr + 0x20 + i * 8, p_obj) || !p_obj) continue;
                Vec3 p = get_pos((void*)p_obj, nullptr);
                Vec3 s = w2s(cam, p, nullptr);
                if (s.z <= 0.5f || s.z > 400.0f) continue; // за камерой или слишком далеко

                PlayerSnap ps{{s.x, screen_h - s.y}, s.z, 100, 0, false};
                uintptr_t ydk = 0;
                if (rmem(p_obj + so2::off::cxw_stats_ydk, ydk) && ydk) {
                    uint16_t hp = 0, ar = 0;
                    if (rmem(ydk + cfg.hp_off, hp) && rmem(ydk + cfg.armor_off, ar) && hp <= 200) {
                        ps.hp = hp; ps.armor = ar; ps.has_hp = true;
                    }
                }
                out.push_back(ps);
            }
        }
    }
    g_esp_players.swap(out);
}

static void draw_esp() {
    if (!cfg.esp_enabled) return;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImU32 col = ImGui::ColorConvertFloat4ToU32(ImVec4(cfg.box_color[0], cfg.box_color[1], cfg.box_color[2], cfg.box_color[3]));
    ImVec2 center(ImGui::GetIO().DisplaySize.x * 0.5f, ImGui::GetIO().DisplaySize.y);

    for (const auto& p : g_esp_players) {
        float h = (14000.0f / (p.depth + 1.0f)); // примерная высота бокса по дистанции
        if (h < 14) h = 14;
        if (h > 700) h = 700;
        float w = h * 0.48f;
        ImVec2 tl(p.screen.x - w * 0.5f, p.screen.y - h * 0.5f);
        ImVec2 br(p.screen.x + w * 0.5f, p.screen.y + h * 0.5f);

        if (cfg.esp_box) dl->AddRect(tl, br, col, 0.0f, 0, cfg.box_thick);
        if (cfg.esp_snapline) dl->AddLine(center, ImVec2(p.screen.x, br.y), col, 1.0f);
        if (cfg.esp_health) {
            float ratio = p.has_hp ? (p.hp / 100.0f) : 1.0f;
            if (ratio > 1.f) ratio = 1.f;
            ImVec2 bar_bg(tl.x - 6, tl.y);
            dl->AddRectFilled(ImVec2(bar_bg.x, bar_bg.y + h*(1.0f-ratio)), ImVec2(bar_bg.x+4, br.y), IM_COL32(40,230,90,255));
            dl->AddRect(ImVec2(bar_bg.x, bar_bg.y), ImVec2(bar_bg.x+4, br.y), IM_COL32(0,0,0,200), 0, 0, 1.0f);
        }
        if (cfg.esp_name) {
            char buf[64];
            snprintf(buf, sizeof(buf), "%dm", (int)p.depth);
            dl->AddText(ImVec2(tl.x, tl.y - 16), IM_COL32_WHITE, buf);
        }
    }
}

// ============================================================================
// Меню ImGui
// ============================================================================
static bool g_menu_open = true;

static void render_menu() {
    if (ImGui::Button(g_menu_open ? "SO2 [X]" : "SO2 Menu", ImVec2(150, 55))) g_menu_open = !g_menu_open;
    if (!g_menu_open) return;

    ImGui::SetNextWindowSize(ImVec2(660, 440), ImGuiCond_FirstUseEver);
    ImGui::Begin("STANDOFF 2 | 1.2.0 [no-root]", &g_menu_open, ImGuiWindowFlags_NoCollapse);
    if (ImGui::BeginTabBar("tabs")) {
        if (ImGui::BeginTabItem("ESP")) {
            ImGui::Checkbox("ESP enabled", &cfg.esp_enabled);
            ImGui::Checkbox("Box", &cfg.esp_box); ImGui::SameLine();
            ImGui::Checkbox("HP bar", &cfg.esp_health); ImGui::SameLine();
            ImGui::Checkbox("Name/Dist", &cfg.esp_name); ImGui::SameLine();
            ImGui::Checkbox("Snapline", &cfg.esp_snapline);
            ImGui::ColorEdit4("Color", cfg.box_color);
            ImGui::SliderFloat("Thickness", &cfg.box_thick, 1.0f, 4.0f);
            ImGui::Text("Players drawn: %zu", g_esp_players.size());
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Fix")) {
            ImGui::Text("ydk HP offset: +0x%X", cfg.hp_off);
            ImGui::Text("ydk AR offset: +0x%X", cfg.armor_off);
            ImGui::TextWrapped("Оффсеты определяются автоматически через IL2CPP FieldInfo.");
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

// ============================================================================
// Хук eglSwapBuffers через правку PLT/GOT-таблицы (без сторонних библиотек!)
// ============================================================================
static bool g_imgui_init = false;
static ANativeWindow* g_window = nullptr;

using SwapBuffers_t = int (*)(EGLDisplay, EGLSurface);
static SwapBuffers_t g_orig_swap = nullptr;

static int my_eglSwapBuffers(EGLDisplay dpy, EGLSurface surf) {
    if (!g_imgui_init) {
        EGLint native_win = 0;
        eglQuerySurface(dpy, surf, 0x305B /* EGL_NATIVE_WINDOW на Android */, &native_win);
        g_window = (ANativeWindow*)native_win;
        if (g_window) {
            IMGUI_CHECKVERSION();
            ImGui::CreateContext();
            ImGui::GetStyle().ScaleAllSizes(1.6f);
            ImGui::GetIO().FontGlobalScale = 1.6f;
            ImGui_ImplAndroid_Init(g_window);
            ImGui_ImplOpenGL3_Init("#version 300 es");
            g_imgui_init = true;
            LOGI("ImGui initialized");
        }
    }
    if (g_imgui_init) {
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplAndroid_NewFrame();
        ImGui::NewFrame();

        if (cfg.esp_enabled && g_unity_base) update_esp();
        draw_esp();
        render_menu();

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }
    return g_orig_swap(dpy, surf);
}

// Перезапись GOT-записи для eglSwapBuffers у всех загруженных библиотек
static int hook_got_egl() {
    struct HookCtx { uintptr_t found_orig = 0; int patched = 0; };
    HookCtx hc;
    dl_iterate_phdr([](struct dl_phdr_info* info, size_t, void* data) -> int {
        HookCtx* ctx = (HookCtx*)data;
        if (!info->dlpi_name || !strstr(info->dlpi_name, ".so")) return 0;

        const Elf64_Dyn* dyn = nullptr;
        for (int i = 0; i < info->dlpi_phnum; i++) {
            if (info->dlpi_phdr[i].p_type == PT_DYNAMIC) {
                dyn = (const Elf64_Dyn*)(info->dlpi_addr + info->dlpi_phdr[i].p_vaddr);
                break;
            }
        }
        if (!dyn) return 0;

        uintptr_t jmprel = 0, pltrelsz = 0, strtab = 0, symtab = 0;
        for (const Elf64_Dyn* d = dyn; d->d_tag != DT_NULL; d++) {
            if (d->d_tag == DT_JMPREL)  jmprel  = info->dlpi_addr + d->d_un.d_ptr;
            if (d->d_tag == DT_PLTRELSZ) pltrelsz= d->d_un.d_val;
            if (d->d_tag == DT_STRTAB)  strtab  = info->dlpi_addr + d->d_un.d_ptr;
            if (d->d_tag == DT_SYMTAB)  symtab  = info->dlpi_addr + d->d_un.d_ptr;
        }
        if (!jmprel || !pltrelsz || !strtab || !symtab) return 0;

        size_t count = pltrelsz / sizeof(Elf64_Rela);
        for (size_t i = 0; i < count; i++) {
            const Elf64_Rela* rel = (const Elf64_Rela*)(jmprel + i * sizeof(Elf64_Rela));
            uint32_t sym_idx = ELF64_R_SYM(rel->r_info);
            const Elf64_Sym* sym = (const Elf64_Sym*)(symtab + sym_idx * sizeof(Elf64_Sym));
            const char* sname = (const char*)(strtab + sym->st_name);
            if (strcmp(sname, "eglSwapBuffers") == 0) {
                uintptr_t* got_entry = (uintptr_t*)(info->dlpi_addr + rel->r_offset);
                if (!ctx->found_orig) ctx->found_orig = *got_entry;
                uintptr_t page = (uintptr_t)got_entry & ~(uintptr_t)4095;
                mprotect((void*)page, 4096, PROT_READ | PROT_WRITE);
                *got_entry = (uintptr_t)&my_eglSwapBuffers;
                ctx->patched++;
            }
        }
        return 0;
    }, &hc);

    if (hc.found_orig && hc.patched > 0) {
        g_orig_swap = (SwapBuffers_t)hc.found_orig;
        LOGI("eglSwapBuffers hooked in %d modules, orig=%p", hc.patched, (void*)g_orig_swap);
        return 1;
    }
    LOGI("eglSwapBuffers PLT entry not found yet");
    return 0;
}

// ============================================================================
// Точка входа и приём тач-событий от Java-модуля
// ============================================================================
static void* init_thread(void*) {
    for (int i = 0; i < 60; i++) {
        g_unity_base = find_libunity();
        if (g_unity_base && hook_got_egl()) { g_running = true; return nullptr; }
        usleep(500000);
    }
    // Продолжаем пытаться хукнуть (на случай поздней загрузки EGL в эмуляторе/обёртке)
    while (g_running == false) {
        if (hook_got_egl()) { g_running = true; break; }
        usleep(1000000);
    }
    return nullptr;
}

__attribute__((constructor))
static void on_load() {
    LOGI("libso2_menu.so loaded, starting init thread");
    pthread_t t;
    pthread_create(&t, nullptr, init_thread, nullptr);
    pthread_detach(t);
}

// JNI-методы для Java-класса com.so2.loader.Loader
extern "C" JNIEXPORT void JNICALL
Java_com_so2_loader_Loader_nativeTouch(JNIEnv*, jclass, jint action, jfloat x, jfloat y) {
    if (!g_imgui_init) return;
    ImGuiIO& io = ImGui::GetIO();
    io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
    io.AddMousePosEvent(x, y);
    // action: 0=DOWN, 1=UP, 2=MOVE
    if (action == 0) io.AddMouseButtonEvent(0, true);
    else if (action == 1) { io.AddMouseButtonEvent(0, false); io.AddMousePosEvent(-FLT_MAX, -FLT_MAX); }
}
