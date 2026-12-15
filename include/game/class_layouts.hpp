// Field layouts recovered from `this`-relative accesses in each class's methods
// (tools/cpp/gen_layouts.py). Names are offsets: f_dc is the field at this+0xdc.
// Where two sizes were seen at one offset, the wider one is declared and the
// others are listed in the comment. vtable* are vtable pointers (primary at +4).
#pragma once
#include "game/ghidra_compat.hpp"

namespace game::layout {

// EngineObject, size unknown
struct EngineObject {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u8 _pad1[0x5];
    s8 f_d;  // +0xd
} __attribute__((packed));

// EngineListObject : EngineObject, size unknown
struct EngineListObject {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
} __attribute__((packed));

// Entity : EngineListObject, size unknown
struct Entity {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
} __attribute__((packed));

// Accumulator : Entity, size 0x38
struct Accumulator {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    s32 f_30;  // +0x30
    u8 f_34;  // +0x34
    u8 _pad4[0x3];
} __attribute__((packed));

// CutSceneEvent : Entity, size 0x3c
struct CutSceneEvent {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    u8 _pad4[0x4];
    const void* vtable_30;  // +0x30
    s32 f_34;  // +0x34
    u8 f_38;  // +0x38
    u8 _pad5[0x3];
} __attribute__((packed));

// FadeAction : Entity, size 0x38
struct FadeAction {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 f_30;  // +0x30
    u8 f_31;  // +0x31
    u8 _pad4[0x2];
    s32 f_34;  // +0x34
} __attribute__((packed));

// FadeToColourAction : Entity, size 0x30
struct FadeToColourAction {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
} __attribute__((packed));

// FadeToNormalAction : Entity, size unknown
struct FadeToNormalAction {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
} __attribute__((packed));

// GameVariableAccessor : Entity, size 0x3c
struct GameVariableAccessor {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u32 f_30;  // +0x30
    u32 f_34;  // +0x34
    u32 f_38;  // +0x38
} __attribute__((packed));

// HUDGauge : Entity, size unknown
struct HUDGauge {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    u32 f_2c;  // +0x2c
    u32 f_30;  // +0x30
    u32 f_34;  // +0x34
    u32 f_38;  // +0x38
    u32 f_3c;  // +0x3c
    u32 f_40;  // +0x40
    s32 f_44;  // +0x44
} __attribute__((packed));

// HUDNumericDisplay : Entity, size 0x9c
struct HUDNumericDisplay {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    u8 _pad4[0x14];
    const void* vtable_40;  // +0x40
    u8 _pad5[0x4];
    const void* vtable_48;  // +0x48
    u8 f_4c;  // +0x4c
    u8 _pad6[0x3];
    s32 f_50;  // +0x50
    u32 f_54;  // +0x54
    s32 f_58;  // +0x58
    u8 f_5c;  // +0x5c
    u8 _pad7[0x1];
    u16 f_5e;  // +0x5e
    u8 f_60;  // +0x60
    u8 f_61;  // +0x61
    u8 f_62;  // +0x62
    s8 f_63;  // +0x63
    u32 f_64;  // +0x64
    u8 _pad8[0xc];
    u32 f_74;  // +0x74
    u8 _pad9[0x10];
    u32 f_88;  // +0x88
    u32 f_8c;  // +0x8c
    u32 f_90;  // +0x90
    s8 f_94;  // +0x94
    u8 _pad10[0x3];
    u32 f_98;  // +0x98
} __attribute__((packed));

// Hint : Entity, size 0x30
struct Hint {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
} __attribute__((packed));

// LevelCompleteAction : Entity, size 0x30
struct LevelCompleteAction {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
} __attribute__((packed));

// LogicSwitch : Entity, size 0x34
struct LogicSwitch {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    u32 f_2c;  // +0x2c
    s32 f_30;  // +0x30
} __attribute__((packed));

// MultilayerMatrixAnim : Entity, size unknown
struct MultilayerMatrixAnim {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    u32 f_2c;  // +0x2c
    u32 f_30;  // +0x30
    u32 f_34;  // +0x34
} __attribute__((packed));

// POG_GenerateBox : Entity, size 0x30
struct POG_GenerateBox {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
} __attribute__((packed));

// PalCycleAction : Entity, size 0x34
struct PalCycleAction {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    u32 f_2c;  // +0x2c
    s32 f_30;  // +0x30
} __attribute__((packed));

// PlacedAmbientSound : Entity, size 0x80
struct PlacedAmbientSound {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    u32 f_2c;  // +0x2c
    u32 f_30;  // +0x30
    u32 f_34;  // +0x34
    u32 f_38;  // +0x38
    u8 f_3c;  // +0x3c
    u8 f_3d;  // +0x3d
    u8 f_3e;  // +0x3e
    u8 _pad4[0x1];
    s32 f_40;  // +0x40
    u32 f_44;  // +0x44
    u32 f_48;  // +0x48
    u32 f_4c;  // +0x4c
    u32 f_50;  // +0x50
    u32 f_54;  // +0x54
    u32 f_58;  // +0x58
    u32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    s32 f_64;  // +0x64
    u32 f_68;  // +0x68
    u32 f_6c;  // +0x6c
    u8 _pad5[0x8];
    s32 f_78;  // +0x78
    s32 f_7c;  // +0x7c
} __attribute__((packed));

// PlacedAnimation : Entity, size 0x7c
struct PlacedAnimation {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    u32 f_2c;  // +0x2c
    u32 f_30;  // +0x30
    u32 f_34;  // +0x34
    u32 f_38;  // +0x38
    u8 f_3c;  // +0x3c
    u8 f_3d;  // +0x3d
    u8 f_3e;  // +0x3e
    u8 _pad4[0x1];
    s32 f_40;  // +0x40
    u32 f_44;  // +0x44
    u32 f_48;  // +0x48
    u32 f_4c;  // +0x4c
    u32 f_50;  // +0x50
    u32 f_54;  // +0x54
    u32 f_58;  // +0x58
    u32 f_5c;  // +0x5c
    s32 f_60;  // +0x60
    s32 f_64;  // +0x64
    s32 f_68;  // +0x68
    u32 f_6c;  // +0x6c
    s8 f_70;  // +0x70
    u8 _pad5[0x3];
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
} __attribute__((packed));

// PlacedAreaFade : Entity, size 0x34
struct PlacedAreaFade {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    u8 f_2c;  // +0x2c
    u8 f_2d;  // +0x2d
    u8 f_2e;  // +0x2e
    u8 f_2f;  // +0x2f
    s32 f_30;  // +0x30
} __attribute__((packed));

// PlacedMessageBox : Entity, size 0x80
struct PlacedMessageBox {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s16 f_2c;  // +0x2c
    s16 f_2e;  // +0x2e
    u32 f_30;  // +0x30
    s16 f_34;  // +0x34
    s16 f_36;  // +0x36
    u32 f_38;  // +0x38
    u8 f_3c;  // +0x3c
    u8 f_3d;  // +0x3d
    u8 f_3e;  // +0x3e
    u8 _pad4[0x1];
    u32 f_40;  // +0x40
    u32 f_44;  // +0x44
    u32 f_48;  // +0x48
    u32 f_4c;  // +0x4c
    u32 f_50;  // +0x50
    u32 f_54;  // +0x54
    u32 f_58;  // +0x58
    u32 f_5c;  // +0x5c
    s32 f_60;  // +0x60
    s32 f_64;  // +0x64
    s32 f_68;  // +0x68
    s8 f_6c;  // +0x6c
    u8 _pad5[0x3];
    s32 f_70;  // +0x70
    s32 f_74;  // +0x74
    u32 f_78;  // +0x78
    u32 f_7c;  // +0x7c
} __attribute__((packed));

// PlacedSong : Entity, size 0x34
struct PlacedSong {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    u32 f_2c;  // +0x2c
    s32 f_30;  // +0x30
} __attribute__((packed));

// PlacedSpeechBubble : Entity, size 0x88
struct PlacedSpeechBubble {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s16 f_2c;  // +0x2c
    s16 f_2e;  // +0x2e
    u32 f_30;  // +0x30
    s16 f_34;  // +0x34
    s16 f_36;  // +0x36
    u32 f_38;  // +0x38
    u8 f_3c;  // +0x3c
    u8 f_3d;  // +0x3d
    s8 f_3e;  // +0x3e
    u8 _pad4[0x1];
    u32 f_40;  // +0x40
    u32 f_44;  // +0x44
    u32 f_48;  // +0x48
    u32 f_4c;  // +0x4c
    u32 f_50;  // +0x50
    u32 f_54;  // +0x54
    u32 f_58;  // +0x58
    u32 f_5c;  // +0x5c
    u8 _pad5[0x1c];
    s32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    u8 f_84;  // +0x84
    u8 _pad6[0x3];
} __attribute__((packed));

// PlacedTextBanner : Entity, size 0x144
struct PlacedTextBanner {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 _pad4[0xc0];
    s32 f_f0;  // +0xf0
    u32 f_f4;  // +0xf4
    u32 f_f8;  // +0xf8
    u32 f_fc;  // +0xfc
    u32 f_100;  // +0x100
    s32 f_104;  // +0x104
    u32 f_108;  // +0x108
    u8 f_10c;  // +0x10c
    u8 _pad5[0x3];
    u32 f_110;  // +0x110
    u32 f_114;  // +0x114
    u32 f_118;  // +0x118
    u32 f_11c;  // +0x11c
    u8 f_120;  // +0x120
    u8 f_121;  // +0x121
    u8 f_122;  // +0x122
    u8 _pad6[0x1];
    s32 f_124;  // +0x124
    u32 f_128;  // +0x128
    u32 f_12c;  // +0x12c
    u32 f_130;  // +0x130
    u32 f_134;  // +0x134
    u32 f_138;  // +0x138
    u32 f_13c;  // +0x13c
    u32 f_140;  // +0x140
} __attribute__((packed));

// PlacedTimer : Entity, size 0x6c
struct PlacedTimer {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s16 f_2c;  // +0x2c
    s16 f_2e;  // +0x2e
    u32 f_30;  // +0x30
    s16 f_34;  // +0x34
    s16 f_36;  // +0x36
    u32 f_38;  // +0x38
    u8 f_3c;  // +0x3c
    u8 f_3d;  // +0x3d
    u8 f_3e;  // +0x3e
    u8 _pad4[0x1];
    u32 f_40;  // +0x40
    u32 f_44;  // +0x44
    u32 f_48;  // +0x48
    u32 f_4c;  // +0x4c
    u32 f_50;  // +0x50
    u32 f_54;  // +0x54
    u32 f_58;  // +0x58
    u32 f_5c;  // +0x5c
    s32 f_60;  // +0x60
    s16 f_64;  // +0x64
    s8 f_66;  // +0x66
    s8 f_67;  // +0x67
    u8 _pad5[0x4];
} __attribute__((packed));

// PlayerCutsceneAction : Entity, size 0x34
struct PlayerCutsceneAction {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    s8 f_30;  // +0x30
    u8 _pad4[0x3];
} __attribute__((packed));

// PushAction : Entity, size 0x30
struct PushAction {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
} __attribute__((packed));

// RandomTargetNotifier : Entity, size 0x30
struct RandomTargetNotifier {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    u32 f_2c;  // +0x2c
} __attribute__((packed));

// RespawnPosition : Entity, size 0x30
struct RespawnPosition {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
} __attribute__((packed));

// SideScrollingObject : Entity, size unknown
struct SideScrollingObject {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
} __attribute__((packed));

// Spawner : Entity, size 0x88
struct Spawner {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s16 f_2c;  // +0x2c
    s16 f_2e;  // +0x2e
    u32 f_30;  // +0x30
    s16 f_34;  // +0x34
    s16 f_36;  // +0x36
    u32 f_38;  // +0x38
    u8 f_3c;  // +0x3c
    u8 f_3d;  // +0x3d
    u8 f_3e;  // +0x3e
    u8 _pad4[0x1];
    u32 f_40;  // +0x40
    u32 f_44;  // +0x44
    u32 f_48;  // +0x48
    u32 f_4c;  // +0x4c
    u32 f_50;  // +0x50
    u32 f_54;  // +0x54
    u32 f_58;  // +0x58
    u32 f_5c;  // +0x5c
    s32 f_60;  // +0x60
    u16 f_64;  // +0x64
    u8 f_66;  // +0x66
    u8 f_67;  // +0x67
    u8 _pad5[0x6];
    s8 f_6e;  // +0x6e
    s8 f_6f;  // +0x6f
    u8 _pad6[0x4];
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
    u32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    s8 f_84;  // +0x84
    u8 _pad7[0x3];
} __attribute__((packed));

// StructureEvent : Entity, size 0x34
struct StructureEvent {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    u8 f_2c;  // +0x2c
    u8 _pad4[0x3];
    s32 f_30;  // +0x30
} __attribute__((packed));

// Toggle : Entity, size 0x34
struct Toggle {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 f_30;  // +0x30
    u8 _pad4[0x3];
} __attribute__((packed));

// TransformPlayerAction : Entity, size 0x30
struct TransformPlayerAction {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
} __attribute__((packed));

// TriggerBox : Entity, size 0x4c
struct TriggerBox {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s8 f_2c;  // +0x2c
    u8 _pad4[0x3];
    u32 f_30;  // +0x30
    u32 f_34;  // +0x34
    u32 f_38;  // +0x38
    u32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 f_41;  // +0x41
    u8 f_42;  // +0x42
    u8 _pad5[0x1];
    s32 f_44;  // +0x44
    u32 f_48;  // +0x48
} __attribute__((packed));

// UIKeypadObserver : Entity, size 0x30
struct UIKeypadObserver {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
} __attribute__((packed));

// UILayerScroll : Entity, size 0x38
struct UILayerScroll {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    s32 f_30;  // +0x30
    u8 f_34;  // +0x34
    u8 _pad4[0x3];
} __attribute__((packed));

// UIMapSteppingStone : Entity, size 0x70
struct UIMapSteppingStone {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s16 f_2c;  // +0x2c
    s16 f_2e;  // +0x2e
    u32 f_30;  // +0x30
    s16 f_34;  // +0x34
    s16 f_36;  // +0x36
    u32 f_38;  // +0x38
    u8 f_3c;  // +0x3c
    u8 f_3d;  // +0x3d
    s8 f_3e;  // +0x3e
    u8 _pad4[0x1];
    u32 f_40;  // +0x40
    u32 f_44;  // +0x44
    u32 f_48;  // +0x48
    u32 f_4c;  // +0x4c
    u32 f_50;  // +0x50
    u32 f_54;  // +0x54
    u32 f_58;  // +0x58
    u32 f_5c;  // +0x5c
    s32 f_60;  // +0x60
    s32 f_64;  // +0x64
    u8 f_68;  // +0x68
    u8 _pad5[0x3];
    u32 f_6c;  // +0x6c
} __attribute__((packed));

// UIObject : Entity, size unknown
struct UIObject {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
} __attribute__((packed));

// UIPasswordCharacter : Entity, size 0x6c
struct UIPasswordCharacter {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s16 f_2c;  // +0x2c
    s16 f_2e;  // +0x2e
    u32 f_30;  // +0x30
    s16 f_34;  // +0x34
    s16 f_36;  // +0x36
    u32 f_38;  // +0x38
    u8 f_3c;  // +0x3c
    u8 f_3d;  // +0x3d
    s8 f_3e;  // +0x3e
    u8 _pad4[0x1];
    u32 f_40;  // +0x40
    u32 f_44;  // +0x44
    u32 f_48;  // +0x48
    u32 f_4c;  // +0x4c
    u32 f_50;  // +0x50
    u32 f_54;  // +0x54
    u32 f_58;  // +0x58
    u32 f_5c;  // +0x5c
    s32 f_60;  // +0x60
    s32 f_64;  // +0x64
    s8 f_68;  // +0x68
    s8 f_69;  // +0x69
    u8 _pad5[0x2];
} __attribute__((packed));

// UIPasswordWatcher : Entity, size 0x30
struct UIPasswordWatcher {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
} __attribute__((packed));

// Waypoint : Entity, size 0x34
struct Waypoint {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    u32 f_2c;  // +0x2c
    u32 f_30;  // +0x30
} __attribute__((packed));

// CutsceneManager : PlacedSpeechBubble, size 0x98
struct CutsceneManager {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s16 f_2c;  // +0x2c
    s16 f_2e;  // +0x2e
    u32 f_30;  // +0x30
    s16 f_34;  // +0x34
    s16 f_36;  // +0x36
    u32 f_38;  // +0x38
    u8 f_3c;  // +0x3c
    u8 f_3d;  // +0x3d
    s8 f_3e;  // +0x3e
    u8 _pad4[0x1];
    u32 f_40;  // +0x40
    u32 f_44;  // +0x44
    u32 f_48;  // +0x48
    u32 f_4c;  // +0x4c
    u32 f_50;  // +0x50
    u32 f_54;  // +0x54
    u32 f_58;  // +0x58
    u32 f_5c;  // +0x5c
    u8 _pad5[0x1c];
    s32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    u8 f_84;  // +0x84
    u8 _pad6[0x3];
    s32 f_88;  // +0x88
    s32 f_8c;  // +0x8c
    s32 f_90;  // +0x90
    u32 f_94;  // +0x94
} __attribute__((packed));

// DamagePitBox : TriggerBox, size 0x50
struct DamagePitBox {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s8 f_2c;  // +0x2c
    u8 _pad4[0x3];
    u32 f_30;  // +0x30
    u32 f_34;  // +0x34
    u32 f_38;  // +0x38
    u32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 f_41;  // +0x41
    u8 f_42;  // +0x42
    u8 _pad5[0x1];
    s32 f_44;  // +0x44
    u32 f_48;  // +0x48
    u8 f_4c;  // +0x4c
    u8 _pad6[0x3];
} __attribute__((packed));

// MsgDrivenGauge : HUDGauge, size 0x80
struct MsgDrivenGauge {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    u32 f_2c;  // +0x2c
    s32 f_30;  // +0x30
    u32 f_34;  // +0x34
    u32 f_38;  // +0x38
    u32 f_3c;  // +0x3c
    u32 f_40;  // +0x40
    s32 f_44;  // +0x44
    u8 _pad4[0x14];
    const void* vtable_5c;  // +0x5c
    u8 _pad5[0x4];
    const void* vtable_64;  // +0x64
    s32 f_68;  // +0x68
    u8 _pad6[0x2];
    u8 f_6e;  // +0x6e
    u8 f_6f;  // +0x6f
    s16 f_70;  // +0x70
    u8 f_72;  // +0x72
    u8 f_73;  // +0x73
    u8 f_74;  // +0x74
    u8 f_75;  // +0x75
    u8 _pad7[0x6];
    u8 f_7c;  // +0x7c
    u8 _pad8[0x3];
} __attribute__((packed));

// SideScrollingCreature : SideScrollingObject, size unknown
struct SideScrollingCreature {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    s8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 _pad4[0x2];
    u16 f_32;  // +0x32
    s16 f_34;  // +0x34
    u8 _pad5[0x2];
    s32 f_38;  // +0x38
    s32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 _pad6[0x3];
    const void* vtable_44;  // +0x44
    const void* vtable_48;  // +0x48
    u8 _pad7[0x4];
    const void* vtable_50;  // +0x50
    u8 f_54;  // +0x54
    u8 _pad8[0x3];
    s32 f_58;  // +0x58
    s32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    u32 f_64;  // +0x64
    u32 f_68;  // +0x68
    u32 f_6c;  // +0x6c
    u32 f_70;  // +0x70
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
    u32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    u32 f_84;  // +0x84
    s32 f_88;  // +0x88
    u32 f_8c;  // +0x8c
    s32 f_90;  // +0x90
    u32 f_94;  // +0x94
    u8 f_98;  // +0x98
    u8 f_99;  // +0x99
    u8 f_9a;  // +0x9a
    u8 f_9b;  // +0x9b
    u8 f_9c;  // +0x9c
    u8 _pad9[0x3];
    u32 f_a0;  // +0xa0
    u32 f_a4;  // +0xa4
    u8 _pad10[0x4];
    const void* vtable_ac;  // +0xac
    s32 f_b0;  // +0xb0
    u8 _pad11[0x18];
    u32 f_cc;  // +0xcc
    u32 f_d0;  // +0xd0
} __attribute__((packed));

// SideScrollingParticleEffect : SideScrollingObject, size unknown
struct SideScrollingParticleEffect {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
} __attribute__((packed));

// SideScrollingPickup : SideScrollingObject, size 0x94
struct SideScrollingPickup {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    s8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    s16 f_30;  // +0x30
    s16 f_32;  // +0x32
    u32 f_34;  // +0x34
    s16 f_38;  // +0x38
    s16 f_3a;  // +0x3a
    u32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 f_41;  // +0x41
    s8 f_42;  // +0x42
    u8 _pad4[0x1];
    u32 f_44;  // +0x44
    u32 f_48;  // +0x48
    u32 f_4c;  // +0x4c
    u32 f_50;  // +0x50
    u32 f_54;  // +0x54
    u32 f_58;  // +0x58
    u32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    u8 _pad5[0x10];
    u8 f_74;  // +0x74
    u8 _pad6[0x3];
    s32 f_78;  // +0x78
    s32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    s16 f_84;  // +0x84
    u8 _pad7[0x2];
    s32 f_88;  // +0x88
    s32 f_8c;  // +0x8c
    s32 f_90;  // +0x90
} __attribute__((packed));

// SideScrollingPlatform : SideScrollingObject, size 0x84
struct SideScrollingPlatform {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    s8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    s16 f_30;  // +0x30
    s16 f_32;  // +0x32
    u32 f_34;  // +0x34
    s16 f_38;  // +0x38
    s16 f_3a;  // +0x3a
    u32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 f_41;  // +0x41
    u8 f_42;  // +0x42
    u8 _pad4[0x1];
    u32 f_44;  // +0x44
    u32 f_48;  // +0x48
    u32 f_4c;  // +0x4c
    u32 f_50;  // +0x50
    u32 f_54;  // +0x54
    u32 f_58;  // +0x58
    u32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    s32 f_64;  // +0x64
    s32 f_68;  // +0x68
    s32 f_6c;  // +0x6c
    s32 f_70;  // +0x70
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
    s32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
} __attribute__((packed));

// SideScrollingRope : SideScrollingObject, size 0x38
struct SideScrollingRope {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u32 f_30;  // +0x30
    u32 f_34;  // +0x34
} __attribute__((packed));

// UIButton : UIObject, size 0x6c
struct UIButton {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    u8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s16 f_2c;  // +0x2c
    s16 f_2e;  // +0x2e
    u32 f_30;  // +0x30
    s16 f_34;  // +0x34
    s16 f_36;  // +0x36
    u32 f_38;  // +0x38
    u8 f_3c;  // +0x3c
    u8 f_3d;  // +0x3d
    s8 f_3e;  // +0x3e
    u8 _pad4[0x1];
    u32 f_40;  // +0x40
    u32 f_44;  // +0x44
    u32 f_48;  // +0x48
    u32 f_4c;  // +0x4c
    u32 f_50;  // +0x50
    u32 f_54;  // +0x54
    u32 f_58;  // +0x58
    u32 f_5c;  // +0x5c
    s32 f_60;  // +0x60
    s32 f_64;  // +0x64
    u8 f_68;  // +0x68
    u8 f_69;  // +0x69
    u8 f_6a;  // +0x6a
    u8 f_6b;  // +0x6b
} __attribute__((packed));

// NPCFriendly : SideScrollingCreature, size 0x134
struct NPCFriendly {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    s8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 _pad4[0x2];
    u16 f_32;  // +0x32
    s16 f_34;  // +0x34
    u8 _pad5[0x2];
    s32 f_38;  // +0x38
    s32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 _pad6[0x3];
    const void* vtable_44;  // +0x44
    const void* vtable_48;  // +0x48
    u8 _pad7[0x4];
    const void* vtable_50;  // +0x50
    u8 f_54;  // +0x54
    u8 _pad8[0x3];
    s32 f_58;  // +0x58
    s32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    u32 f_64;  // +0x64
    u32 f_68;  // +0x68
    u32 f_6c;  // +0x6c
    u32 f_70;  // +0x70
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
    u32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    u32 f_84;  // +0x84
    s32 f_88;  // +0x88
    u32 f_8c;  // +0x8c
    s32 f_90;  // +0x90
    u32 f_94;  // +0x94
    u8 f_98;  // +0x98
    u8 f_99;  // +0x99
    u8 f_9a;  // +0x9a
    u8 f_9b;  // +0x9b
    u8 f_9c;  // +0x9c
    u8 _pad9[0x3];
    u32 f_a0;  // +0xa0
    u32 f_a4;  // +0xa4
    u8 _pad10[0x4];
    const void* vtable_ac;  // +0xac
    s32 f_b0;  // +0xb0
    u8 _pad11[0x18];
    u32 f_cc;  // +0xcc
    u32 f_d0;  // +0xd0
    u8 _pad12[0x4];
    s16 f_d8;  // +0xd8
    s16 f_da;  // +0xda
    u32 f_dc;  // +0xdc
    s16 f_e0;  // +0xe0
    s16 f_e2;  // +0xe2
    u32 f_e4;  // +0xe4
    u8 f_e8;  // +0xe8
    u8 f_e9;  // +0xe9
    s8 f_ea;  // +0xea
    u8 _pad13[0x1];
    u32 f_ec;  // +0xec
    u32 f_f0;  // +0xf0
    u32 f_f4;  // +0xf4
    u32 f_f8;  // +0xf8
    u32 f_fc;  // +0xfc
    u32 f_100;  // +0x100
    u32 f_104;  // +0x104
    u32 f_108;  // +0x108
    u8 _pad14[0x8];
    u32 f_114;  // +0x114
    u32 f_118;  // +0x118
    u32 f_11c;  // +0x11c
    u32 f_120;  // +0x120
    u32 f_124;  // +0x124
    u32 f_128;  // +0x128
    u32 f_12c;  // +0x12c
    u32 f_130;  // +0x130
} __attribute__((packed));

// SideScrollingAutoWalker : SideScrollingCreature, size 0x11c
struct SideScrollingAutoWalker {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    s8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 _pad4[0x2];
    u16 f_32;  // +0x32
    s16 f_34;  // +0x34
    u8 _pad5[0x2];
    s32 f_38;  // +0x38
    s32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 _pad6[0x3];
    const void* vtable_44;  // +0x44
    const void* vtable_48;  // +0x48
    u8 _pad7[0x4];
    const void* vtable_50;  // +0x50
    u8 f_54;  // +0x54
    u8 _pad8[0x3];
    s32 f_58;  // +0x58
    s32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    u32 f_64;  // +0x64
    u32 f_68;  // +0x68
    u32 f_6c;  // +0x6c
    u32 f_70;  // +0x70
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
    u32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    u32 f_84;  // +0x84
    s32 f_88;  // +0x88
    u32 f_8c;  // +0x8c
    s32 f_90;  // +0x90
    u32 f_94;  // +0x94
    u8 f_98;  // +0x98
    u8 f_99;  // +0x99
    u8 f_9a;  // +0x9a
    u8 f_9b;  // +0x9b
    u8 f_9c;  // +0x9c
    u8 _pad9[0x3];
    u32 f_a0;  // +0xa0
    u32 f_a4;  // +0xa4
    u8 _pad10[0x4];
    const void* vtable_ac;  // +0xac
    s32 f_b0;  // +0xb0
    u8 _pad11[0x18];
    u32 f_cc;  // +0xcc
    u32 f_d0;  // +0xd0
    u8 _pad12[0x10];
    u32 f_e4;  // +0xe4
    s16 f_e8;  // +0xe8
    s16 f_ea;  // +0xea
    u32 f_ec;  // +0xec
    s16 f_f0;  // +0xf0
    s16 f_f2;  // +0xf2
    u32 f_f4;  // +0xf4
    u8 f_f8;  // +0xf8
    u8 f_f9;  // +0xf9
    s8 f_fa;  // +0xfa
    u8 _pad13[0x1];
    u32 f_fc;  // +0xfc
    u32 f_100;  // +0x100
    u32 f_104;  // +0x104
    u32 f_108;  // +0x108
    u32 f_10c;  // +0x10c
    u32 f_110;  // +0x110
    u32 f_114;  // +0x114
    u32 f_118;  // +0x118
} __attribute__((packed));

// SideScrollingBackgroundChaseable : SideScrollingCreature, size 0x120
struct SideScrollingBackgroundChaseable {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    s8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 _pad4[0x2];
    u16 f_32;  // +0x32
    s16 f_34;  // +0x34
    u8 _pad5[0x2];
    s32 f_38;  // +0x38
    s32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 _pad6[0x3];
    const void* vtable_44;  // +0x44
    const void* vtable_48;  // +0x48
    u8 _pad7[0x4];
    const void* vtable_50;  // +0x50
    u8 f_54;  // +0x54
    u8 _pad8[0x3];
    s32 f_58;  // +0x58
    s32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    u32 f_64;  // +0x64
    u32 f_68;  // +0x68
    u32 f_6c;  // +0x6c
    u32 f_70;  // +0x70
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
    u32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    u32 f_84;  // +0x84
    s32 f_88;  // +0x88
    u32 f_8c;  // +0x8c
    s32 f_90;  // +0x90
    u32 f_94;  // +0x94
    u8 f_98;  // +0x98
    u8 f_99;  // +0x99
    u8 f_9a;  // +0x9a
    u8 f_9b;  // +0x9b
    u8 f_9c;  // +0x9c
    u8 _pad9[0x3];
    u32 f_a0;  // +0xa0
    u32 f_a4;  // +0xa4
    u8 _pad10[0x4];
    const void* vtable_ac;  // +0xac
    s32 f_b0;  // +0xb0
    u8 _pad11[0x18];
    u32 f_cc;  // +0xcc
    u32 f_d0;  // +0xd0
    u8 _pad12[0x4];
    u32 f_d8;  // +0xd8
    u32 f_dc;  // +0xdc
    u32 f_e0;  // +0xe0
    u32 f_e4;  // +0xe4
    u32 f_e8;  // +0xe8
    s16 f_ec;  // +0xec
    s16 f_ee;  // +0xee
    u32 f_f0;  // +0xf0
    s16 f_f4;  // +0xf4
    s16 f_f6;  // +0xf6
    u32 f_f8;  // +0xf8
    u8 f_fc;  // +0xfc
    u8 f_fd;  // +0xfd
    u8 f_fe;  // +0xfe
    u8 _pad13[0x1];
    u32 f_100;  // +0x100
    u32 f_104;  // +0x104
    u32 f_108;  // +0x108
    u32 f_10c;  // +0x10c
    u32 f_110;  // +0x110
    u32 f_114;  // +0x114
    u32 f_118;  // +0x118
    u32 f_11c;  // +0x11c
} __attribute__((packed));

// SideScrollingBalloon : SideScrollingCreature, size 0x118
struct SideScrollingBalloon {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    s8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 _pad4[0x2];
    u16 f_32;  // +0x32
    s16 f_34;  // +0x34
    u8 _pad5[0x2];
    s32 f_38;  // +0x38
    s32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 _pad6[0x3];
    const void* vtable_44;  // +0x44
    const void* vtable_48;  // +0x48
    u8 _pad7[0x4];
    const void* vtable_50;  // +0x50
    u8 f_54;  // +0x54
    u8 _pad8[0x3];
    s32 f_58;  // +0x58
    s32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    u32 f_64;  // +0x64
    u32 f_68;  // +0x68
    u32 f_6c;  // +0x6c
    u32 f_70;  // +0x70
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
    u32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    u32 f_84;  // +0x84
    s32 f_88;  // +0x88
    u32 f_8c;  // +0x8c
    s32 f_90;  // +0x90
    u32 f_94;  // +0x94
    u8 f_98;  // +0x98
    u8 f_99;  // +0x99
    u8 f_9a;  // +0x9a
    u8 f_9b;  // +0x9b
    u8 f_9c;  // +0x9c
    u8 _pad9[0x3];
    u32 f_a0;  // +0xa0
    u32 f_a4;  // +0xa4
    u8 _pad10[0x4];
    const void* vtable_ac;  // +0xac
    s32 f_b0;  // +0xb0
    u8 _pad11[0x18];
    u32 f_cc;  // +0xcc
    u32 f_d0;  // +0xd0
    u8 _pad12[0x4];
    u8 f_d8;  // +0xd8
    u8 _pad13[0x3];
    u32 f_dc;  // +0xdc
    u32 f_e0;  // +0xe0
    s16 f_e4;  // +0xe4
    s16 f_e6;  // +0xe6
    u32 f_e8;  // +0xe8
    s16 f_ec;  // +0xec
    s16 f_ee;  // +0xee
    u32 f_f0;  // +0xf0
    u8 f_f4;  // +0xf4
    u8 f_f5;  // +0xf5
    s8 f_f6;  // +0xf6
    u8 _pad14[0x1];
    u32 f_f8;  // +0xf8
    u32 f_fc;  // +0xfc
    u32 f_100;  // +0x100
    u32 f_104;  // +0x104
    u32 f_108;  // +0x108
    u32 f_10c;  // +0x10c
    u32 f_110;  // +0x110
    u32 f_114;  // +0x114
} __attribute__((packed));

// SideScrollingBasicDamagable : SideScrollingCreature, size 0x128
struct SideScrollingBasicDamagable {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    s8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 _pad4[0x2];
    u16 f_32;  // +0x32
    s16 f_34;  // +0x34
    u8 _pad5[0x2];
    s32 f_38;  // +0x38
    s32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 _pad6[0x3];
    const void* vtable_44;  // +0x44
    const void* vtable_48;  // +0x48
    u8 _pad7[0x4];
    const void* vtable_50;  // +0x50
    u8 f_54;  // +0x54
    u8 _pad8[0x3];
    s32 f_58;  // +0x58
    s32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    u32 f_64;  // +0x64
    u32 f_68;  // +0x68
    u32 f_6c;  // +0x6c
    u32 f_70;  // +0x70
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
    u32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    u32 f_84;  // +0x84
    s32 f_88;  // +0x88
    u32 f_8c;  // +0x8c
    s32 f_90;  // +0x90
    u32 f_94;  // +0x94
    u8 f_98;  // +0x98
    u8 f_99;  // +0x99
    u8 f_9a;  // +0x9a
    u8 f_9b;  // +0x9b
    u8 f_9c;  // +0x9c
    u8 _pad9[0x3];
    u32 f_a0;  // +0xa0
    u32 f_a4;  // +0xa4
    u8 _pad10[0x4];
    const void* vtable_ac;  // +0xac
    s32 f_b0;  // +0xb0
    u8 _pad11[0x18];
    u32 f_cc;  // +0xcc
    u32 f_d0;  // +0xd0
    u8 _pad12[0x4];
    s16 f_d8;  // +0xd8
    s16 f_da;  // +0xda
    u32 f_dc;  // +0xdc
    s16 f_e0;  // +0xe0
    s16 f_e2;  // +0xe2
    u32 f_e4;  // +0xe4
    u8 f_e8;  // +0xe8
    u8 f_e9;  // +0xe9
    s8 f_ea;  // +0xea
    u8 _pad13[0x1];
    u32 f_ec;  // +0xec
    u32 f_f0;  // +0xf0
    u32 f_f4;  // +0xf4
    u32 f_f8;  // +0xf8
    u32 f_fc;  // +0xfc
    u32 f_100;  // +0x100
    u32 f_104;  // +0x104
    u32 f_108;  // +0x108
    u8 _pad14[0x1];
    u8 f_10d;  // +0x10d
    u8 f_10e;  // +0x10e
    u8 f_10f;  // +0x10f
    s8 f_110;  // +0x110
    u8 _pad15[0x3];
    s32 f_114;  // +0x114
    s32 f_118;  // +0x118
    s8 f_11c;  // +0x11c
    s8 f_11d;  // +0x11d
    u8 f_11e;  // +0x11e
    u8 _pad16[0x1];
    u16 f_120;  // +0x120
    u8 f_122;  // +0x122
    s8 f_123;  // +0x123
    u8 _pad17[0x4];
} __attribute__((packed));

// SideScrollingCuriousObject : SideScrollingCreature, size 0x114
struct SideScrollingCuriousObject {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    s8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 _pad4[0x2];
    u16 f_32;  // +0x32
    s16 f_34;  // +0x34
    u8 _pad5[0x2];
    s32 f_38;  // +0x38
    s32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 _pad6[0x3];
    const void* vtable_44;  // +0x44
    const void* vtable_48;  // +0x48
    u8 _pad7[0x4];
    const void* vtable_50;  // +0x50
    u8 f_54;  // +0x54
    u8 _pad8[0x3];
    s32 f_58;  // +0x58
    s32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    u32 f_64;  // +0x64
    u32 f_68;  // +0x68
    u32 f_6c;  // +0x6c
    u32 f_70;  // +0x70
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
    u32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    u32 f_84;  // +0x84
    s32 f_88;  // +0x88
    u32 f_8c;  // +0x8c
    s32 f_90;  // +0x90
    u32 f_94;  // +0x94
    u8 f_98;  // +0x98
    u8 f_99;  // +0x99
    u8 f_9a;  // +0x9a
    u8 f_9b;  // +0x9b
    u8 f_9c;  // +0x9c
    u8 _pad9[0x3];
    u32 f_a0;  // +0xa0
    u32 f_a4;  // +0xa4
    u8 _pad10[0x4];
    const void* vtable_ac;  // +0xac
    s32 f_b0;  // +0xb0
    u8 _pad11[0x18];
    u32 f_cc;  // +0xcc
    u32 f_d0;  // +0xd0
    u8 _pad12[0x4];
    s16 f_d8;  // +0xd8
    s16 f_da;  // +0xda
    u32 f_dc;  // +0xdc
    s16 f_e0;  // +0xe0
    s16 f_e2;  // +0xe2
    u32 f_e4;  // +0xe4
    u8 f_e8;  // +0xe8
    u8 f_e9;  // +0xe9
    s8 f_ea;  // +0xea
    u8 _pad13[0x1];
    u32 f_ec;  // +0xec
    u32 f_f0;  // +0xf0
    u32 f_f4;  // +0xf4
    u32 f_f8;  // +0xf8
    u32 f_fc;  // +0xfc
    u32 f_100;  // +0x100
    u32 f_104;  // +0x104
    u32 f_108;  // +0x108
    s32 f_10c;  // +0x10c
    s32 f_110;  // +0x110
} __attribute__((packed));

// SideScrollingEndLevel : SideScrollingCreature, size 0xe0
struct SideScrollingEndLevel {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    s8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 _pad4[0x2];
    u16 f_32;  // +0x32
    s16 f_34;  // +0x34
    u8 _pad5[0x2];
    s32 f_38;  // +0x38
    s32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 _pad6[0x3];
    const void* vtable_44;  // +0x44
    const void* vtable_48;  // +0x48
    u8 _pad7[0x4];
    const void* vtable_50;  // +0x50
    u8 f_54;  // +0x54
    u8 _pad8[0x3];
    s32 f_58;  // +0x58
    s32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    u32 f_64;  // +0x64
    u32 f_68;  // +0x68
    u32 f_6c;  // +0x6c
    u32 f_70;  // +0x70
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
    u32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    u32 f_84;  // +0x84
    s32 f_88;  // +0x88
    u32 f_8c;  // +0x8c
    s32 f_90;  // +0x90
    u32 f_94;  // +0x94
    u8 f_98;  // +0x98
    u8 f_99;  // +0x99
    u8 f_9a;  // +0x9a
    u8 f_9b;  // +0x9b
    u8 f_9c;  // +0x9c
    u8 _pad9[0x3];
    u32 f_a0;  // +0xa0
    u32 f_a4;  // +0xa4
    u8 _pad10[0x4];
    const void* vtable_ac;  // +0xac
    s32 f_b0;  // +0xb0
    u8 _pad11[0x18];
    u32 f_cc;  // +0xcc
    u32 f_d0;  // +0xd0
    u8 _pad12[0x4];
    u32 f_d8;  // +0xd8
    u32 f_dc;  // +0xdc
} __attribute__((packed));

// SideScrollingFloatingBubble : SideScrollingCreature, size unknown
struct SideScrollingFloatingBubble {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    s8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 _pad4[0x2];
    u16 f_32;  // +0x32
    s16 f_34;  // +0x34
    u8 _pad5[0x2];
    s32 f_38;  // +0x38
    s32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 _pad6[0x3];
    const void* vtable_44;  // +0x44
    const void* vtable_48;  // +0x48
    u8 _pad7[0x4];
    const void* vtable_50;  // +0x50
    u8 f_54;  // +0x54
    u8 _pad8[0x3];
    s32 f_58;  // +0x58
    s32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    u32 f_64;  // +0x64
    u32 f_68;  // +0x68
    u32 f_6c;  // +0x6c
    u32 f_70;  // +0x70
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
    u32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    u32 f_84;  // +0x84
    s32 f_88;  // +0x88
    u32 f_8c;  // +0x8c
    s32 f_90;  // +0x90
    u32 f_94;  // +0x94
    u8 f_98;  // +0x98
    u8 f_99;  // +0x99
    u8 f_9a;  // +0x9a
    u8 f_9b;  // +0x9b
    u8 f_9c;  // +0x9c
    u8 _pad9[0x3];
    u32 f_a0;  // +0xa0
    u32 f_a4;  // +0xa4
    u8 _pad10[0x4];
    const void* vtable_ac;  // +0xac
    s32 f_b0;  // +0xb0
    u8 _pad11[0x18];
    u32 f_cc;  // +0xcc
    u32 f_d0;  // +0xd0
} __attribute__((packed));

// SideScrollingNPC : SideScrollingCreature, size 0x16c
struct SideScrollingNPC {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    s8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 _pad4[0x2];
    u16 f_32;  // +0x32
    s16 f_34;  // +0x34
    u8 _pad5[0x2];
    s32 f_38;  // +0x38
    s32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 _pad6[0x3];
    const void* vtable_44;  // +0x44
    const void* vtable_48;  // +0x48
    u8 _pad7[0x4];
    const void* vtable_50;  // +0x50
    u8 f_54;  // +0x54
    u8 _pad8[0x3];
    s32 f_58;  // +0x58
    s32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    u32 f_64;  // +0x64
    u32 f_68;  // +0x68
    u32 f_6c;  // +0x6c
    u32 f_70;  // +0x70
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
    u32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    u32 f_84;  // +0x84
    s32 f_88;  // +0x88
    u32 f_8c;  // +0x8c
    s32 f_90;  // +0x90
    u32 f_94;  // +0x94
    u8 f_98;  // +0x98
    u8 f_99;  // +0x99
    u8 f_9a;  // +0x9a
    u8 f_9b;  // +0x9b
    u8 f_9c;  // +0x9c
    u8 _pad9[0x3];
    u32 f_a0;  // +0xa0
    u32 f_a4;  // +0xa4
    u8 _pad10[0x4];
    const void* vtable_ac;  // +0xac
    s32 f_b0;  // +0xb0
    u8 _pad11[0x18];
    u32 f_cc;  // +0xcc
    u32 f_d0;  // +0xd0
    u8 _pad12[0x4];
    s16 f_d8;  // +0xd8
    s16 f_da;  // +0xda
    u32 f_dc;  // +0xdc
    s16 f_e0;  // +0xe0
    s16 f_e2;  // +0xe2
    u32 f_e4;  // +0xe4
    u8 f_e8;  // +0xe8
    u8 f_e9;  // +0xe9
    s8 f_ea;  // +0xea
    u8 _pad13[0x1];
    u32 f_ec;  // +0xec
    u32 f_f0;  // +0xf0
    u32 f_f4;  // +0xf4
    u32 f_f8;  // +0xf8
    u32 f_fc;  // +0xfc
    s16 f_100;  // +0x100
    s16 f_102;  // +0x102
    u32 f_104;  // +0x104
    u32 f_108;  // +0x108
    u32 f_10c;  // +0x10c
    s32 f_110;  // +0x110
    u8 f_114;  // +0x114
    u8 _pad14[0xb];
    u16 f_120;  // +0x120
    s8 f_122;  // +0x122
    s8 f_123;  // +0x123
    u8 _pad15[0x4];
    u8 f_128;  // +0x128
    u8 _pad16[0x3];
    u32 f_12c;  // +0x12c
    u8 _pad17[0x4];
    u32 f_134;  // +0x134
    u32 f_138;  // +0x138
    u32 f_13c;  // +0x13c
    u8 f_140;  // +0x140
    u8 _pad18[0x3];
    s32 f_144;  // +0x144
    u32 f_148;  // +0x148
    u8 _pad19[0xc];
    u8 f_158;  // +0x158
    s8 f_159;  // +0x159
    u8 f_15a;  // +0x15a
    u8 _pad20[0x1];
    u32 f_15c;  // +0x15c
    u8 f_160;  // +0x160
    u8 _pad21[0x3];
    u32 f_164;  // +0x164
    u32 f_168;  // +0x168
} __attribute__((packed));

// SideScrollingPlayer : SideScrollingCreature, size unknown
struct SideScrollingPlayer {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    s8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 _pad4[0x2];
    u16 f_32;  // +0x32
    s16 f_34;  // +0x34
    u8 _pad5[0x2];
    s32 f_38;  // +0x38
    s32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 _pad6[0x3];
    const void* vtable_44;  // +0x44
    const void* vtable_48;  // +0x48
    u8 _pad7[0x4];
    const void* vtable_50;  // +0x50
    s8 f_54;  // +0x54
    u8 _pad8[0x3];
    s32 f_58;  // +0x58
    s32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    u32 f_64;  // +0x64
    u32 f_68;  // +0x68
    u32 f_6c;  // +0x6c
    u32 f_70;  // +0x70
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
    u32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    u32 f_84;  // +0x84
    s32 f_88;  // +0x88
    u32 f_8c;  // +0x8c
    s32 f_90;  // +0x90
    u32 f_94;  // +0x94
    u8 f_98;  // +0x98
    u8 f_99;  // +0x99
    u8 f_9a;  // +0x9a
    u8 f_9b;  // +0x9b
    u8 f_9c;  // +0x9c
    u8 _pad9[0x3];
    u32 f_a0;  // +0xa0
    u32 f_a4;  // +0xa4
    u8 _pad10[0x4];
    const void* vtable_ac;  // +0xac
    s32 f_b0;  // +0xb0
    u8 _pad11[0x18];
    u32 f_cc;  // +0xcc
    u32 f_d0;  // +0xd0
    u8 _pad12[0x6];
    u16 f_da;  // +0xda
    s16 f_dc;  // +0xdc
    u8 _pad13[0x2];
    u8 f_e0;  // +0xe0
    u8 _pad14[0x3];
    const void* vtable_e4;  // +0xe4
    u8 f_e8;  // +0xe8
    u8 _pad15[0x3];
    u32 f_ec;  // +0xec
    u32 f_f0;  // +0xf0
    u32 f_f4;  // +0xf4
    u32 f_f8;  // +0xf8
    u32 f_fc;  // +0xfc
    u32 f_100;  // +0x100
    u8 f_104;  // +0x104
    u8 _pad16[0x3];
    s32 f_108;  // +0x108
    s32 f_10c;  // +0x10c
    u32 f_110;  // +0x110
    u32 f_114;  // +0x114
    u8 f_118;  // +0x118
    u8 f_119;  // +0x119
    u8 f_11a;  // +0x11a
    u8 _pad17[0x1];
    u32 f_11c;  // +0x11c
    u32 f_120;  // +0x120
    s32 f_124;  // +0x124
    u32 f_128;  // +0x128
    s32 f_12c;  // +0x12c
    u32 f_130;  // +0x130
    u32 f_134;  // +0x134
    u32 f_138;  // +0x138
    u32 f_13c;  // +0x13c
    s32 f_140;  // +0x140
    s32 f_144;  // +0x144
    u32 f_148;  // +0x148
    u32 f_14c;  // +0x14c
    u32 f_150;  // +0x150
    u32 f_154;  // +0x154
    u8 f_158;  // +0x158
    u8 _pad18[0x3];
    u16 f_15c;  // +0x15c
    u8 _pad19[0x2];
    u32 f_160;  // +0x160
    u32 f_164;  // +0x164
    u32 f_168;  // +0x168
    s32 f_16c;  // +0x16c
    u32 f_170;  // +0x170
    u32 f_174;  // +0x174
    u32 f_178;  // +0x178
    u32 f_17c;  // +0x17c
    s32 f_180;  // +0x180
    s32 f_184;  // +0x184
    u32 f_188;  // +0x188
    u32 f_18c;  // +0x18c
    s16 f_190;  // +0x190
    s16 f_192;  // +0x192
    u32 f_194;  // +0x194
    s16 f_198;  // +0x198
    s16 f_19a;  // +0x19a
    u32 f_19c;  // +0x19c
    u8 f_1a0;  // +0x1a0
    u8 f_1a1;  // +0x1a1
    s8 f_1a2;  // +0x1a2
    u8 _pad20[0x1];
    u32 f_1a4;  // +0x1a4
    u32 f_1a8;  // +0x1a8
    u32 f_1ac;  // +0x1ac
    u32 f_1b0;  // +0x1b0
    u32 f_1b4;  // +0x1b4
    u32 f_1b8;  // +0x1b8
    u32 f_1bc;  // +0x1bc
    u32 f_1c0;  // +0x1c0
} __attribute__((packed));

// SideScrollingProjectile : SideScrollingCreature, size unknown
struct SideScrollingProjectile {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    s8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 _pad4[0x2];
    u16 f_32;  // +0x32
    s16 f_34;  // +0x34
    u8 _pad5[0x2];
    s32 f_38;  // +0x38
    s32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 _pad6[0x3];
    const void* vtable_44;  // +0x44
    const void* vtable_48;  // +0x48
    u8 _pad7[0x4];
    const void* vtable_50;  // +0x50
    s8 f_54;  // +0x54
    u8 _pad8[0x3];
    s32 f_58;  // +0x58
    s32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    u32 f_64;  // +0x64
    u32 f_68;  // +0x68
    u32 f_6c;  // +0x6c
    u32 f_70;  // +0x70
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
    u32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    u32 f_84;  // +0x84
    s32 f_88;  // +0x88
    u32 f_8c;  // +0x8c
    s32 f_90;  // +0x90
    u32 f_94;  // +0x94
    u8 f_98;  // +0x98
    u8 f_99;  // +0x99
    u8 f_9a;  // +0x9a
    u8 f_9b;  // +0x9b
    u8 f_9c;  // +0x9c
    u8 _pad9[0x3];
    u32 f_a0;  // +0xa0
    u32 f_a4;  // +0xa4
    u8 _pad10[0x4];
    const void* vtable_ac;  // +0xac
    s32 f_b0;  // +0xb0
    u8 _pad11[0x18];
    u32 f_cc;  // +0xcc
    u32 f_d0;  // +0xd0
    u8 _pad12[0x4];
    s16 f_d8;  // +0xd8
    s16 f_da;  // +0xda
    u32 f_dc;  // +0xdc
    s16 f_e0;  // +0xe0
    s16 f_e2;  // +0xe2
    u32 f_e4;  // +0xe4
    u8 f_e8;  // +0xe8
    u8 f_e9;  // +0xe9
    s8 f_ea;  // +0xea
    u8 _pad13[0x1];
    u32 f_ec;  // +0xec
    u32 f_f0;  // +0xf0
    u32 f_f4;  // +0xf4
    u32 f_f8;  // +0xf8
    u32 f_fc;  // +0xfc
    u32 f_100;  // +0x100
    u32 f_104;  // +0x104
    u32 f_108;  // +0x108
    s32 f_10c;  // +0x10c
    s32 f_110;  // +0x110
    s32 f_114;  // +0x114
    u32 f_118;  // +0x118
    s32 f_11c;  // +0x11c
    s8 f_120;  // +0x120
    s8 f_121;  // +0x121
    s8 f_122;  // +0x122
    u8 _pad14[0x1];
    u32 f_124;  // +0x124
    s8 f_128;  // +0x128
    u8 f_129;  // +0x129
    u8 f_12a;  // +0x12a
    u8 _pad15[0x3];
    s8 f_12e;  // +0x12e
    u8 f_12f;  // +0x12f
    u8 _pad16[0x4];
    u16 f_134;  // +0x134
    s8 f_136;  // +0x136
    s8 f_137;  // +0x137
    u8 _pad17[0x4];
    u32 f_13c;  // +0x13c
    u32 f_140;  // +0x140
    s32 f_144;  // +0x144
    s32 f_148;  // +0x148
    u32 f_14c;  // +0x14c
    u32 f_150;  // +0x150
    s8 f_154;  // +0x154
    u8 _pad18[0x7];
    s32 f_15c;  // +0x15c
    u32 f_160;  // +0x160
} __attribute__((packed));

// SideScrollingRespawnPoint : SideScrollingCreature, size 0x118
struct SideScrollingRespawnPoint {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    s8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 _pad4[0x2];
    u16 f_32;  // +0x32
    s16 f_34;  // +0x34
    u8 _pad5[0x2];
    s32 f_38;  // +0x38
    s32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 _pad6[0x3];
    const void* vtable_44;  // +0x44
    const void* vtable_48;  // +0x48
    u8 _pad7[0x4];
    const void* vtable_50;  // +0x50
    u8 f_54;  // +0x54
    u8 _pad8[0x3];
    s32 f_58;  // +0x58
    s32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    u32 f_64;  // +0x64
    u32 f_68;  // +0x68
    u32 f_6c;  // +0x6c
    u32 f_70;  // +0x70
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
    u32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    u32 f_84;  // +0x84
    s32 f_88;  // +0x88
    u32 f_8c;  // +0x8c
    s32 f_90;  // +0x90
    u32 f_94;  // +0x94
    u8 f_98;  // +0x98
    u8 f_99;  // +0x99
    u8 f_9a;  // +0x9a
    u8 f_9b;  // +0x9b
    u8 f_9c;  // +0x9c
    u8 _pad9[0x3];
    u32 f_a0;  // +0xa0
    u32 f_a4;  // +0xa4
    u8 _pad10[0x4];
    const void* vtable_ac;  // +0xac
    s32 f_b0;  // +0xb0
    u8 _pad11[0x18];
    u32 f_cc;  // +0xcc
    u32 f_d0;  // +0xd0
    u8 _pad12[0x4];
    u32 f_d8;  // +0xd8
    s32 f_dc;  // +0xdc
    u8 f_e0;  // +0xe0
    u8 f_e1;  // +0xe1
    u8 _pad13[0x2];
    s16 f_e4;  // +0xe4
    s16 f_e6;  // +0xe6
    u32 f_e8;  // +0xe8
    s16 f_ec;  // +0xec
    s16 f_ee;  // +0xee
    u32 f_f0;  // +0xf0
    u8 f_f4;  // +0xf4
    u8 f_f5;  // +0xf5
    s8 f_f6;  // +0xf6
    u8 _pad14[0x1];
    u32 f_f8;  // +0xf8
    u32 f_fc;  // +0xfc
    u32 f_100;  // +0x100
    u32 f_104;  // +0x104
    u32 f_108;  // +0x108
    u32 f_10c;  // +0x10c
    u32 f_110;  // +0x110
    u32 f_114;  // +0x114
} __attribute__((packed));

// SideScrollingTrampoline : SideScrollingCreature, size 0x10c
struct SideScrollingTrampoline {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    s8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 _pad4[0x2];
    u16 f_32;  // +0x32
    s16 f_34;  // +0x34
    u8 _pad5[0x2];
    s32 f_38;  // +0x38
    s32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 _pad6[0x3];
    const void* vtable_44;  // +0x44
    const void* vtable_48;  // +0x48
    u8 _pad7[0x4];
    const void* vtable_50;  // +0x50
    u8 f_54;  // +0x54
    u8 _pad8[0x3];
    s32 f_58;  // +0x58
    s32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    u32 f_64;  // +0x64
    u32 f_68;  // +0x68
    u32 f_6c;  // +0x6c
    u32 f_70;  // +0x70
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
    u32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    u32 f_84;  // +0x84
    s32 f_88;  // +0x88
    u32 f_8c;  // +0x8c
    s32 f_90;  // +0x90
    u32 f_94;  // +0x94
    u8 f_98;  // +0x98
    u8 f_99;  // +0x99
    u8 f_9a;  // +0x9a
    u8 f_9b;  // +0x9b
    u8 f_9c;  // +0x9c
    u8 _pad9[0x3];
    u32 f_a0;  // +0xa0
    u32 f_a4;  // +0xa4
    u8 _pad10[0x4];
    const void* vtable_ac;  // +0xac
    s32 f_b0;  // +0xb0
    u8 _pad11[0x18];
    u32 f_cc;  // +0xcc
    u32 f_d0;  // +0xd0
    u8 _pad12[0x4];
    s16 f_d8;  // +0xd8
    s16 f_da;  // +0xda
    u32 f_dc;  // +0xdc
    s16 f_e0;  // +0xe0
    s16 f_e2;  // +0xe2
    u32 f_e4;  // +0xe4
    u8 f_e8;  // +0xe8
    u8 f_e9;  // +0xe9
    u8 f_ea;  // +0xea
    u8 _pad13[0x1];
    u32 f_ec;  // +0xec
    u32 f_f0;  // +0xf0
    u32 f_f4;  // +0xf4
    u32 f_f8;  // +0xf8
    u32 f_fc;  // +0xfc
    u32 f_100;  // +0x100
    u32 f_104;  // +0x104
    u32 f_108;  // +0x108
} __attribute__((packed));

// SideScrollingTrap : SideScrollingCreature, size 0x128
struct SideScrollingTrap {
    u8 _pad0[0x4];
    const void* vtable;  // +0x4
    u32 f_8;  // +0x8
    u8 f_c;  // +0xc
    s8 f_d;  // +0xd
    u8 _pad1[0x6];
    u16 f_14;  // +0x14
    u8 _pad2[0x2];
    s8 f_18;  // +0x18
    u8 f_19;  // +0x19
    u8 _pad3[0x2];
    u32 f_1c;  // +0x1c
    u32 f_20;  // +0x20
    u16 f_24;  // +0x24
    u16 f_26;  // +0x26
    u32 f_28;  // +0x28
    s32 f_2c;  // +0x2c
    u8 _pad4[0x2];
    u16 f_32;  // +0x32
    s16 f_34;  // +0x34
    u8 _pad5[0x2];
    s32 f_38;  // +0x38
    s32 f_3c;  // +0x3c
    u8 f_40;  // +0x40
    u8 _pad6[0x3];
    const void* vtable_44;  // +0x44
    const void* vtable_48;  // +0x48
    u8 _pad7[0x4];
    const void* vtable_50;  // +0x50
    u8 f_54;  // +0x54
    u8 _pad8[0x3];
    s32 f_58;  // +0x58
    s32 f_5c;  // +0x5c
    u32 f_60;  // +0x60
    u32 f_64;  // +0x64
    u32 f_68;  // +0x68
    u32 f_6c;  // +0x6c
    u32 f_70;  // +0x70
    u32 f_74;  // +0x74
    u32 f_78;  // +0x78
    u32 f_7c;  // +0x7c
    u32 f_80;  // +0x80
    u32 f_84;  // +0x84
    s32 f_88;  // +0x88
    u32 f_8c;  // +0x8c
    s32 f_90;  // +0x90
    u32 f_94;  // +0x94
    u8 f_98;  // +0x98
    u8 f_99;  // +0x99
    u8 f_9a;  // +0x9a
    u8 f_9b;  // +0x9b
    u8 f_9c;  // +0x9c
    u8 _pad9[0x3];
    u32 f_a0;  // +0xa0
    u32 f_a4;  // +0xa4
    u8 _pad10[0x4];
    const void* vtable_ac;  // +0xac
    s32 f_b0;  // +0xb0
    u8 _pad11[0x18];
    u32 f_cc;  // +0xcc
    u32 f_d0;  // +0xd0
    u8 _pad12[0x16];
    u8 f_ea;  // +0xea
    u8 _pad13[0x1];
    s32 f_ec;  // +0xec
    u8 _pad14[0x8];
    s16 f_f8;  // +0xf8
    s16 f_fa;  // +0xfa
    s32 f_fc;  // +0xfc
    u8 _pad15[0x8];
    u32 f_108;  // +0x108
    u8 _pad16[0x2];
    u8 f_10e;  // +0x10e
    u8 _pad17[0x19];
} __attribute__((packed));

}  // namespace game::layout
