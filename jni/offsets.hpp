#pragma once
#include <cstdint>

// Standoff 2 v1.2.0 — Android arm64-v8a (Metadata v31)
// Источник: IL2CPP dump auron-001/so2-dump
// Все адреса в памяти: base(libunity.so) + RVA

namespace so2 {
namespace rva {
    // UnityEngine.Camera
    constexpr uintptr_t Camera_get_main          = 0x7361AD0; // static Camera* get_main()
    constexpr uintptr_t Camera_WorldToScreen     = 0x73658AC; // Vector3 WorldToScreenPoint(Vector3) — вызывать по соглашению IL2CPP

    // Игрок cxw (namespace Axlebolt.Standoff.Gameplay.Player)
    constexpr uintptr_t Player_get_pos          = 0xA12BC54; // Vector3 wxad()  (возвращает Vector3 в x0/x1/x2 или через sret — проверять!)
    constexpr uintptr_t Player_get_rot          = 0xA12FF08; // Quaternion kwts()

    // PlayerBindings (MonoBehaviour) геттеры
    constexpr uintptr_t Bindings_get_CharCtrl   = 0xA123214;
    constexpr uintptr_t Bindings_get_CamPlace   = 0xA11EFC0; // Transform* CameraPlaceholder

    // Геттеры ushort внутри компонента характеристик ydk (по порядку полей)
    constexpr uintptr_t Ydk_get_0               = 0xA12EB00; // lwse (+0x10)
    constexpr uintptr_t Ydk_get_1               = 0xA12B3D8; // rudp (+0x12)
    constexpr uintptr_t Ydk_get_2               = 0xA13882C; // xrpa (+0x14)
    constexpr uintptr_t Ydk_get_3               = 0xA11D940; // dpal (+0x16)
    constexpr uintptr_t Ydk_get_4               = 0xA11C644; // jmlw (+0x18)
    constexpr uintptr_t Ydk_get_5               = 0xA13653C; // xxoa / pjxh (+0x1A)
}

namespace off {
    // Il2CppClass / IL2CPP runtime
    constexpr uintptr_t Il2CppClass_static_fields = 0x118;
    constexpr uintptr_t Il2CppClass_name          = 0x60;

    // Базовый класс игрока wjm
    constexpr uintptr_t wjm_net_object_id       = 0x10; // NetObjectId
    constexpr uintptr_t wjm_components_registry= 0x50; // orj plum — реестр компонентов игрока

    // Класс игрока cxw
    constexpr uintptr_t cxw_bindings_or_state   = 0x68; // bpf nqzt
    constexpr uintptr_t cxw_stats_ydk           = 0x70; // ydk tole — указатель на компонент здоровья/брони
    constexpr uintptr_t cxw_comp_78             = 0x78; // fvn zlwp
    constexpr uintptr_t cxw_comp_80             = 0x80; // syr fjia
    constexpr uintptr_t cxw_byte_id             = 0x90; // byte reew

    // Компонент здоровья/брони ydk (6 x ushort подряд)
    constexpr uintptr_t ydk_ushort_0            = 0x10; // lwse
    constexpr uintptr_t ydk_ushort_1            = 0x12; // rudp
    constexpr uintptr_t ydk_ushort_2            = 0x14; // xrpa
    constexpr uintptr_t ydk_ushort_3            = 0x16; // dpal
    constexpr uintptr_t ydk_ushort_4            = 0x18; // jmlw
    constexpr uintptr_t ydk_ushort_5            = 0x1A; // pjxh
    constexpr uintptr_t ydk_bool_flag           = 0x1C; // vhis (bool)
    constexpr uintptr_t ydk_float               = 0x20; // beud (float)

    // Компонент оружия bvo
    constexpr uintptr_t bvo_state_value         = 0x10; // State<WeaponState>: текущий байт статуса (Idle=0, Attack=2, Reload=4)
    constexpr uintptr_t bvo_prev_state_value    = 0x12; // предыдущий статус
    constexpr uintptr_t bvo_recoil              = 0x28; // RecoilState upzy — структура inline!
    constexpr uintptr_t bvo_recoil_progress     = 0x28; // float Progress
    constexpr uintptr_t bvo_recoil_prev_prog    = 0x2C; // float PreviousProgress
    constexpr uintptr_t bvo_recoil_prev_point   = 0x30; // Vector2 PreviousActualPoint
    constexpr uintptr_t bvo_recoil_point        = 0x38; // Vector2 ActualPoint (X=+0x38, Y=+0x3C)
    constexpr uintptr_t bvo_recoil_last_shot    = 0x44; // float LastShotTime
    constexpr uintptr_t bvo_accuracy_ctx        = 0x4C; // AccuracyContext gkwu

    // Сетевое состояние позиции vkq (Vector3 = 3 float)
    constexpr uintptr_t vkq_pos                 = 0x10; // Vector3 xouy
    constexpr uintptr_t vkq_vec2                = 0x1C; // Vector3 dmgj
    constexpr uintptr_t vkq_vec3                = 0x28; // Vector3 jjru

    // PlayerBindings (MonoBehaviour)
    constexpr uintptr_t bind_char_controller    = 0x20; // CharacterController*
    constexpr uintptr_t bind_capsule            = 0x28; // CapsuleCollider*
    constexpr uintptr_t bind_camera_transform   = 0x30; // Transform* CameraPlaceholder

    // ID оружия (тип WeaponId = 1 байт!)
    constexpr uintptr_t azp_weapon_id           = 0x18; // azp -> <adjy> (byte)
    constexpr uintptr_t vmc_weapon_id           = 0x2B; // vmc -> jdum (byte)
}
}
