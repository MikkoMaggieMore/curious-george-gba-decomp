// Class hierarchy recovered from the ROM (see docs/classes.md for how).
// Names come from the game's own type-name strings and factory table, except
// EngineObject / EngineListObject, whose names are inferred.
//
// Declarations only: virtual slots appear in vtable order with their ROM
// addresses. Slots whose purpose is unknown are named vfNN, and their
// signatures are placeholders (void()). Object sizes come from the factory
// allocation. The original was built with g++ 2.95 (vptr at +4, vtable entries
// {s16 delta, s16 index, fn}), so a modern compiler will not reproduce the exact
// memory layout from this header.
#pragma once
#include "gba/hardware.hpp"

namespace game {

using TypeId = const void*;  // address of a class's kTypeName

// --------------------------------------------------------------------------
// vtable 0x02005afc, vptr at this+0x4
// NAME INFERRED: registers itself with the singleton at 0x03002120 (0x08052fd4); ID field at +8
class EngineObject {
 public:
    virtual void vf00();  // slot 0: 0x08069670
    virtual void vf01();  // slot 1: 0x08069648
    virtual ~EngineObject();  // slot 2: 0x08069f1c
    virtual void vf03() = 0;  // slot 3
    virtual void vf04() = 0;  // slot 4
    virtual void vf05();  // slot 5: 0x08069698
    virtual void vf06();  // slot 6: 0x08069694
};

// --------------------------------------------------------------------------
// vtable 0x02005a94, vptr at this+0x4
// ctor 0x080529dc; dtor 0x08052a50
// NAME INFERRED: links itself into the global object list at [0x020003c8]+0xa04
class EngineListObject : public EngineObject {
 public:
    EngineListObject();  // 0x080529dc (real parameters not yet recovered)
    virtual ~EngineListObject() = 0;  // slot 2: pure in this class
    void vf04() override;  // slot 4: 0x08052b1c
    virtual void vf07();  // slot 7: 0x08052fb8
    virtual void vf08();  // slot 8: 0x08052fb4
    virtual void vf09();  // slot 9: 0x08052fac
    virtual void vf0A();  // slot 10: 0x08052fa8
    virtual void vf0B();  // slot 11: 0x08052fa4
};

// --------------------------------------------------------------------------
// vtable 0x02005b3c, vptr at this+0x4
// ctor 0x08053714; dtor 0x080536ac
class Entity : public EngineListObject {
 public:
    static const char* const kTypeName;  // 0x083daacc -> "Entity"
    static TypeId GetTypeId();  // 0x080537ac
    Entity();  // 0x08053714 (real parameters not yet recovered)
    void vf07() override;  // slot 7: 0x08053754
    void vf08() override;  // slot 8: 0x08053758
    virtual void vf0C();  // slot 12: 0x080537a8
    virtual const char* GetClassName() const;  // slot 13: 0x0805379c
    virtual void* Cast(TypeId id);  // slot 14: 0x08053694
    virtual void vf0F();  // slot 15: 0x080536d8
    virtual void vf10();  // slot 16: 0x080536dc
    virtual void vf11();  // slot 17: 0x080536e0
    virtual void vf12();  // slot 18: 0x080536e4
    virtual void vf13();  // slot 19: 0x080536e8
    virtual void vf14();  // slot 20: 0x080536f4
    virtual void vf15();  // slot 21: 0x08053764
    virtual void vf16();  // slot 22: 0x08053760
    virtual void vf17();  // slot 23: 0x0805375c
    virtual void vf18();  // slot 24: 0x08053700
    virtual void vf19();  // slot 25: 0x08053704
};

// --------------------------------------------------------------------------
// factory name "Accumulator", entry 0x0806a968
// sizeof = 0x38 (factory allocation)
// vtable 0x02001c20, vptr at this+0x4
// ctor 0x0801f5d8; dtor 0x08069b38
// Create 0x0801f5bc
// no type ID of its own: inherits Entity's Cast/GetClassName
// Entity constructor inlined into ctor
class Accumulator : public Entity {
 public:
    Accumulator();  // 0x0801f5d8 (real parameters not yet recovered)
    static Entity* Create();  // 0x0801f5bc
    ~Accumulator() override;  // slot 2: 0x08069b38
    void vf03() override;  // slot 3: 0x0801f80c
    void vf19() override;  // slot 25: 0x0801f648
};

// --------------------------------------------------------------------------
// factory name "CutSceneEvent", entry 0x0806aae8
// sizeof = 0x3c (factory allocation)
// vtable 0x02001638, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x30 -> 0x020015a0
// ctor 0x0801e984; dtor 0x0801e9e0
// Create 0x0801e968
// Entity constructor inlined into ctor
class CutSceneEvent : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806bee8 -> "CutSceneEvent"
    static TypeId GetTypeId();  // 0x0801ed6c
    CutSceneEvent();  // 0x0801e984 (real parameters not yet recovered)
    static Entity* Create();  // 0x0801e968
    ~CutSceneEvent() override;  // slot 2: 0x0801e9e0
    void vf03() override;  // slot 3: 0x0801ed58
    void vf0C() override;  // slot 12: 0x0801ed68
    const char* GetClassName() const override;  // slot 13: 0x0801ed5c
    void* Cast(TypeId id) override;  // slot 14: 0x0801e948
    void vf19() override;  // slot 25: 0x0801ea44
};

// --------------------------------------------------------------------------
// factory name "SpeechBubble", entry 0x0806aad8
// sizeof = 0x88 (factory allocation)
// vtable 0x020023d0, vptr at this+0x4
// ctor 0x08021e44; dtor 0x08021f20
// Create 0x08021e0c
// Entity constructor inlined into ctor
class PlacedSpeechBubble : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806c208 -> "PlacedSpeechBubble"
    static TypeId GetTypeId();  // 0x0802332c
    PlacedSpeechBubble();  // 0x08021e44 (real parameters not yet recovered)
    static Entity* Create();  // 0x08021e0c
    ~PlacedSpeechBubble() override;  // slot 2: 0x08021f20
    void vf03() override;  // slot 3: 0x08021f54
    void vf09() override;  // slot 9: 0x08023318
    void vf0C() override;  // slot 12: 0x08023328
    const char* GetClassName() const override;  // slot 13: 0x0802331c
    void* Cast(TypeId id) override;  // slot 14: 0x08021de0
    void vf18() override;  // slot 24: 0x08021e00
    void vf19() override;  // slot 25: 0x08021fb8
    virtual void vf1A();  // slot 26: 0x080225ec
    virtual void vf1B();  // slot 27: 0x08023314
    virtual void vf1C();  // slot 28: 0x08023310
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   IdleState                      enter 0x08022258  exit 0x08022260  update 0x0802225c
    //   DebugSpeechState               enter 0x08022264  exit 0x080223d4  update 0x0802228c
    //   SpeakingState                  enter 0x08022400  exit 0x080225b0  update 0x08022438
};

// --------------------------------------------------------------------------
// factory name "CutsceneManager", entry 0x0806aaf8
// sizeof = 0x98 (factory allocation)
// vtable 0x02001f80, vptr at this+0x4
// ctor 0x08020ce8; dtor 0x08020e98
// Create 0x08020cb0
// no type ID of its own: inherits PlacedSpeechBubble's Cast/GetClassName
class CutsceneManager : public PlacedSpeechBubble {
 public:
    CutsceneManager();  // 0x08020ce8 (real parameters not yet recovered)
    static Entity* Create();  // 0x08020cb0
    ~CutsceneManager() override;  // slot 2: 0x08020e98
    void vf03() override;  // slot 3: 0x08020f04
    void vf19() override;  // slot 25: 0x08020f30
    void vf1A() override;  // slot 26: 0x08020f68
    void vf1B() override;  // slot 27: 0x0802133c
    void vf1C() override;  // slot 28: 0x080212a8
};

// --------------------------------------------------------------------------
// factory name "TriggerBox", entry 0x0806a998
// sizeof = 0x4c (factory allocation)
// vtable 0x02002b84, vptr at this+0x4
// ctor 0x08025238; dtor 0x08025388
// Create 0x08025218
// Entity constructor inlined into ctor
class TriggerBox : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806c478 -> "TriggerBox"
    static TypeId GetTypeId();  // 0x080255dc
    TriggerBox();  // 0x08025238 (real parameters not yet recovered)
    static Entity* Create();  // 0x08025218
    ~TriggerBox() override;  // slot 2: 0x08025388
    void vf03() override;  // slot 3: 0x080253c0
    void vf0C() override;  // slot 12: 0x080255d8
    const char* GetClassName() const override;  // slot 13: 0x080255cc
    void* Cast(TypeId id) override;  // slot 14: 0x080251e4
    void vf18() override;  // slot 24: 0x08025204
    void vf19() override;  // slot 25: 0x08025540
    virtual void vf1A();  // slot 26: 0x08025484
};

// --------------------------------------------------------------------------
// factory name "DamagePitBox", entry 0x0806ab58
// sizeof = 0x50 (factory allocation)
// vtable 0x02000028, vptr at this+0x4
// ctor 0x08000b80; dtor 0x08000ba4
// Create 0x08000bd0
// RTTI declares parent Entity (C++ base from constructor: TriggerBox)
class DamagePitBox : public TriggerBox {
 public:
    static const char* const kTypeName;  // 0x0806a0f8 -> "DamagePitBox"
    static TypeId GetTypeId();  // 0x08000c88
    DamagePitBox();  // 0x08000b80 (real parameters not yet recovered)
    static Entity* Create();  // 0x08000bd0
    ~DamagePitBox() override;  // slot 2: 0x08000ba4
    void vf03() override;  // slot 3: 0x08000bf0
    void vf0C() override;  // slot 12: 0x08000c84
    const char* GetClassName() const override;  // slot 13: 0x08000c78
    void* Cast(TypeId id) override;  // slot 14: 0x08000b60
    void vf19() override;  // slot 25: 0x08000c6c
    void vf1A() override;  // slot 26: 0x08000bfc
};

// --------------------------------------------------------------------------
// factory name "FadeAction", entry 0x0806a8e8
// sizeof = 0x38 (factory allocation)
// vtable 0x02001710, vptr at this+0x4
// ctor 0x0801edb0; dtor 0x0801ee08
// Create 0x0801ed94
class FadeAction : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806bf08 -> "FadeAction"
    static TypeId GetTypeId();  // 0x0801eff0
    FadeAction();  // 0x0801edb0 (real parameters not yet recovered)
    static Entity* Create();  // 0x0801ed94
    ~FadeAction() override;  // slot 2: 0x0801ee08
    void vf03() override;  // slot 3: 0x0801eeb4
    void vf05() override;  // slot 5: 0x0801efcc
    void vf06() override;  // slot 6: 0x0801efc4
    void vf0C() override;  // slot 12: 0x0801efec
    const char* GetClassName() const override;  // slot 13: 0x0801efe0
    void* Cast(TypeId id) override;  // slot 14: 0x0801ed74
    void vf19() override;  // slot 25: 0x0801ee38
};

// --------------------------------------------------------------------------
// factory name "FadeToColourAction", entry 0x0806a8f8
// sizeof = 0x30 (factory allocation)
// vtable 0x020017e8, vptr at this+0x4
// ctor 0x0801f034; dtor 0x08069ae0
// Create 0x0801f018
class FadeToColourAction : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806bf30 -> "FadeToColourAction"
    static TypeId GetTypeId();  // 0x0801f0d4
    FadeToColourAction();  // 0x0801f034 (real parameters not yet recovered)
    static Entity* Create();  // 0x0801f018
    ~FadeToColourAction() override;  // slot 2: 0x08069ae0
    void vf03() override;  // slot 3: 0x0801f0c0
    void vf0C() override;  // slot 12: 0x0801f0d0
    const char* GetClassName() const override;  // slot 13: 0x0801f0c4
    void* Cast(TypeId id) override;  // slot 14: 0x0801eff8
    void vf19() override;  // slot 25: 0x0801f07c
};

// --------------------------------------------------------------------------
// vtable 0x020018c0, vptr at this+0x4
// ctor 0x0801f118; dtor 0x08069b0c
class FadeToNormalAction : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806bf58 -> "FadeToNormalAction"
    static TypeId GetTypeId();  // 0x0801f1a4
    FadeToNormalAction();  // 0x0801f118 (real parameters not yet recovered)
    ~FadeToNormalAction() override;  // slot 2: 0x08069b0c
    void vf03() override;  // slot 3: 0x0801f190
    void vf0C() override;  // slot 12: 0x0801f1a0
    const char* GetClassName() const override;  // slot 13: 0x0801f194
    void* Cast(TypeId id) override;  // slot 14: 0x0801f0dc
    void vf19() override;  // slot 25: 0x0801f160
};

// --------------------------------------------------------------------------
// factory name "GameVariableAccessor", entry 0x0806aa48
// sizeof = 0x3c (factory allocation)
// vtable 0x020002f0, vptr at this+0x4
// ctor 0x08003300; dtor 0x080697cc
// Create 0x080032e4
// no type ID of its own: inherits Entity's Cast/GetClassName
// Entity constructor inlined into ctor
class GameVariableAccessor : public Entity {
 public:
    GameVariableAccessor();  // 0x08003300 (real parameters not yet recovered)
    static Entity* Create();  // 0x080032e4
    ~GameVariableAccessor() override;  // slot 2: 0x080697cc
    void vf03() override;  // slot 3: 0x08003378
    void vf17() override;  // slot 23: 0x0800336c
    void vf19() override;  // slot 25: 0x0800339c
};

// --------------------------------------------------------------------------
// vtable 0x02002e14, vptr at this+0x4
// ctor 0x08025bc0; dtor 0x08025c7c
class HUDGauge : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806c50c -> "HUDGauge"
    static TypeId GetTypeId();  // 0x08025e3c
    HUDGauge();  // 0x08025bc0 (real parameters not yet recovered)
    ~HUDGauge() override;  // slot 2: 0x08025c7c
    void vf03() override;  // slot 3: 0x08025e28
    void vf0C() override;  // slot 12: 0x08025e38
    const char* GetClassName() const override;  // slot 13: 0x08025e2c
    void* Cast(TypeId id) override;  // slot 14: 0x08025ba0
};

// --------------------------------------------------------------------------
// factory name "HUDNumericDisplay", entry 0x0806a928
// sizeof = 0x9c (factory allocation)
// vtable 0x02003044, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x40 -> 0x02003024, this+0x48 -> 0x02002f8c
// ctor 0x080267b0; dtor 0x0802690c
// Create 0x08026760
class HUDNumericDisplay : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806c608 -> "HUDNumericDisplay"
    static TypeId GetTypeId();  // 0x08027208
    HUDNumericDisplay();  // 0x080267b0 (real parameters not yet recovered)
    static Entity* Create();  // 0x08026760
    ~HUDNumericDisplay() override;  // slot 2: 0x0802690c
    void vf03() override;  // slot 3: 0x08026a0c
    void vf0C() override;  // slot 12: 0x08027204
    const char* GetClassName() const override;  // slot 13: 0x080271f8
    void* Cast(TypeId id) override;  // slot 14: 0x08026740
    void vf17() override;  // slot 23: 0x080269a0
    void vf19() override;  // slot 25: 0x08026c34
    virtual void vf1A();  // slot 26: 0x08027118
};

// --------------------------------------------------------------------------
// factory name "Hint", entry 0x0806a958
// sizeof = 0x30 (factory allocation)
// vtable 0x02002070, vptr at this+0x4
// ctor 0x0802137c; dtor 0x08069b90
// Create 0x08021360
// no type ID of its own: inherits Entity's Cast/GetClassName
// Entity constructor inlined into ctor
class Hint : public Entity {
 public:
    Hint();  // 0x0802137c (real parameters not yet recovered)
    static Entity* Create();  // 0x08021360
    ~Hint() override;  // slot 2: 0x08069b90
    void vf03() override;  // slot 3: 0x0802141c
    void vf19() override;  // slot 25: 0x080213d8
};

// --------------------------------------------------------------------------
// factory name "LevelCompleteAction", entry 0x0806a9b8
// sizeof = 0x30 (factory allocation)
// vtable 0x02001998, vptr at this+0x4
// ctor 0x0801f1d0; dtor 0x0801f22c
// Create 0x0801f1b4
// no type ID of its own: inherits Entity's Cast/GetClassName
// Entity constructor inlined into ctor
class LevelCompleteAction : public Entity {
 public:
    LevelCompleteAction();  // 0x0801f1d0 (real parameters not yet recovered)
    static Entity* Create();  // 0x0801f1b4
    ~LevelCompleteAction() override;  // slot 2: 0x0801f22c
    void vf03() override;  // slot 3: 0x0801f2cc
    void vf19() override;  // slot 25: 0x0801f258
};

// --------------------------------------------------------------------------
// factory name "LogicSwitch", entry 0x0806a9a8
// sizeof = 0x34 (factory allocation)
// vtable 0x02001a70, vptr at this+0x4
// ctor 0x0801f324; dtor 0x0801f388
// Create 0x0801f304
class LogicSwitch : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806bf8c -> "LogicSwitch"
    static TypeId GetTypeId();  // 0x0801f424
    LogicSwitch();  // 0x0801f324 (real parameters not yet recovered)
    static Entity* Create();  // 0x0801f304
    ~LogicSwitch() override;  // slot 2: 0x0801f388
    void vf03() override;  // slot 3: 0x0801f3c0
    void vf0C() override;  // slot 12: 0x0801f420
    const char* GetClassName() const override;  // slot 13: 0x0801f414
    void* Cast(TypeId id) override;  // slot 14: 0x0801f2d0
    void vf18() override;  // slot 24: 0x0801f2f0
    void vf19() override;  // slot 25: 0x0801f3c4
};

// --------------------------------------------------------------------------
// factory name "MsgDrivenGauge", entry 0x0806a918
// sizeof = 0x80 (factory allocation)
// vtable 0x02003274, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x5c -> 0x02003254, this+0x64 -> 0x020031bc
// ctor 0x08027230; dtor 0x080274f0
// Create 0x0802756c
class MsgDrivenGauge : public HUDGauge {
 public:
    static const char* const kTypeName;  // 0x0806c63c -> "MsgDrivenGauge"
    static TypeId GetTypeId();  // 0x08027944
    MsgDrivenGauge();  // 0x08027230 (real parameters not yet recovered)
    static Entity* Create();  // 0x0802756c
    ~MsgDrivenGauge() override;  // slot 2: 0x080274f0
    void vf03() override;  // slot 3: 0x080275ac
    void vf0C() override;  // slot 12: 0x08027940
    const char* GetClassName() const override;  // slot 13: 0x08027934
    void* Cast(TypeId id) override;  // slot 14: 0x08027210
    void vf19() override;  // slot 25: 0x080278dc
    virtual void vf1A();  // slot 26: 0x080276d4
};

// --------------------------------------------------------------------------
// vtable 0x02003374, vptr at this+0x4
// ctor 0x0802796c; dtor 0x080279b0
// Entity constructor inlined into ctor
class MultilayerMatrixAnim : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806c670 -> "MultilayerMatrixAnim"
    static TypeId GetTypeId();  // 0x08027b14
    MultilayerMatrixAnim();  // 0x0802796c (real parameters not yet recovered)
    ~MultilayerMatrixAnim() override;  // slot 2: 0x080279b0
    void vf03() override;  // slot 3: 0x08027b00
    void vf0C() override;  // slot 12: 0x08027b10
    const char* GetClassName() const override;  // slot 13: 0x08027b04
    void* Cast(TypeId id) override;  // slot 14: 0x0802794c
    void vf19() override;  // slot 25: 0x08027a18
};

// --------------------------------------------------------------------------
// vtable 0x020043ac, vptr at this+0x4
// ctor 0x0802e6cc; dtor 0x0802e774
class SideScrollingObject : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806cbe0 -> "SideScrollingObject"
    static TypeId GetTypeId();  // 0x0802e970
    SideScrollingObject();  // 0x0802e6cc (real parameters not yet recovered)
    ~SideScrollingObject() override;  // slot 2: 0x0802e774
    void vf03() override;  // slot 3: 0x0802e7c8
    void vf05() override;  // slot 5: 0x0802e8a0
    void vf06() override;  // slot 6: 0x0802e8c8
    void vf08() override;  // slot 8: 0x0802e95c
    void vf0C() override;  // slot 12: 0x0802e96c
    const char* GetClassName() const override;  // slot 13: 0x0802e960
    void* Cast(TypeId id) override;  // slot 14: 0x0802e6ac
    void vf0F() override;  // slot 15: 0x0802e7d8
    void vf10() override;  // slot 16: 0x0802e7e8
    void vf11() override;  // slot 17: 0x0802e7f0
    void vf12() override;  // slot 18: 0x0802e800
    void vf13() override;  // slot 19: 0x0802e808
    void vf14() override;  // slot 20: 0x0802e814
    virtual void vf1A();  // slot 26: 0x0802e7d4
    virtual void vf1B();  // slot 27: 0x0802e8e8
};

// --------------------------------------------------------------------------
// vtable 0x02003c58, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x44 -> 0x02003c38, this+0x48 -> 0x02003c10, this+0x50 -> 0x02003b78, this+0xac -> 0x02003db8
// ctor 0x0802b934; dtor 0x0802bafc
class SideScrollingCreature : public SideScrollingObject {
 public:
    static const char* const kTypeName;  // 0x0806ca40 -> "SideScrollingCreature"
    static TypeId GetTypeId();  // 0x0802cd50
    SideScrollingCreature();  // 0x0802b934 (real parameters not yet recovered)
    ~SideScrollingCreature() override;  // slot 2: 0x0802bafc
    void vf03() override;  // slot 3: 0x0802bbe8
    void vf05() override;  // slot 5: 0x0802c5d0
    void vf06() override;  // slot 6: 0x0802c608
    void vf0B() override;  // slot 11: 0x0802c83c
    void vf0C() override;  // slot 12: 0x0802cd4c
    const char* GetClassName() const override;  // slot 13: 0x0802cd40
    void* Cast(TypeId id) override;  // slot 14: 0x0802b914
    void vf1A() override;  // slot 26: 0x0802c068
    virtual void vf1C();  // slot 28: 0x0802bc4c
    virtual void vf1D();  // slot 29: 0x0802cce4
    virtual void vf1E();  // slot 30: 0x0802c150
    virtual void vf1F();  // slot 31: 0x0802ccfc
    virtual void vf20();  // slot 32: 0x0802cc90
    virtual void vf21();  // slot 33: 0x0802cd1c
    virtual void vf22();  // slot 34: 0x0802c640
    virtual void vf23();  // slot 35: 0x0802c158
    virtual void vf24();  // slot 36: 0x0802cd18
    virtual void vf25();  // slot 37: 0x0802c160
    virtual void vf26();  // slot 38: 0x0802c220
    virtual void vf27();  // slot 39: 0x0802c2c8
    virtual void vf28();  // slot 40: 0x0802c310
    virtual void vf29();  // slot 41: 0x0802c314
    virtual void vf2A();  // slot 42: 0x0802c860
};

// --------------------------------------------------------------------------
// factory name "NPCFriendly", entry 0x0806aa68
// sizeof = 0x134 (factory allocation)
// vtable 0x0200567c, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x44 -> 0x0200565c, this+0x48 -> 0x02005634
// ctor 0x0804da80; dtor 0x0804dbcc
// Create 0x0804da40
// no type ID of its own: inherits SideScrollingCreature's Cast/GetClassName
class NPCFriendly : public SideScrollingCreature {
 public:
    NPCFriendly();  // 0x0804da80 (real parameters not yet recovered)
    static Entity* Create();  // 0x0804da40
    ~NPCFriendly() override;  // slot 2: 0x0804dbcc
    void vf03() override;  // slot 3: 0x0804e2e4
    void vf09() override;  // slot 9: 0x0804e4d0
    void vf19() override;  // slot 25: 0x0804dc10
    void vf25() override;  // slot 37: 0x0804e408
};

// --------------------------------------------------------------------------
// factory name "POG_GenerateBox", entry 0x0806aa08
// sizeof = 0x30 (factory allocation)
// vtable 0x02002220, vptr at this+0x4
// ctor 0x08021be4; dtor 0x08069bbc
// Create 0x08021bc8
// no type ID of its own: inherits Entity's Cast/GetClassName
// Entity constructor inlined into ctor
class POG_GenerateBox : public Entity {
 public:
    POG_GenerateBox();  // 0x08021be4 (real parameters not yet recovered)
    static Entity* Create();  // 0x08021bc8
    ~POG_GenerateBox() override;  // slot 2: 0x08069bbc
    void vf03() override;  // slot 3: 0x08021cf8
    void vf19() override;  // slot 25: 0x08021c30
};

// --------------------------------------------------------------------------
// factory name "PalCycleAction", entry 0x0806a908
// sizeof = 0x34 (factory allocation)
// vtable 0x02001b48, vptr at this+0x4
// ctor 0x0801f468; dtor 0x0801f4b4
// Create 0x0801f44c
class PalCycleAction : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806bfb0 -> "PalCycleAction"
    static TypeId GetTypeId();  // 0x0801f5ac
    PalCycleAction();  // 0x0801f468 (real parameters not yet recovered)
    static Entity* Create();  // 0x0801f44c
    ~PalCycleAction() override;  // slot 2: 0x0801f4b4
    void vf03() override;  // slot 3: 0x0801f4f8
    void vf05() override;  // slot 5: 0x0801f58c
    void vf06() override;  // slot 6: 0x0801f594
    void vf0C() override;  // slot 12: 0x0801f5a8
    const char* GetClassName() const override;  // slot 13: 0x0801f59c
    void* Cast(TypeId id) override;  // slot 14: 0x0801f42c
    void vf19() override;  // slot 25: 0x0801f4e4
};

// --------------------------------------------------------------------------
// factory name "PlacedAmbientSound", entry 0x0806ab48
// sizeof = 0x80 (factory allocation)
// vtable 0x02001cf8, vptr at this+0x4
// ctor 0x0801f82c; dtor 0x0801f960
// Create 0x0801f810
// no type ID of its own: inherits Entity's Cast/GetClassName
// Entity constructor inlined into ctor
class PlacedAmbientSound : public Entity {
 public:
    PlacedAmbientSound();  // 0x0801f82c (real parameters not yet recovered)
    static Entity* Create();  // 0x0801f810
    ~PlacedAmbientSound() override;  // slot 2: 0x0801f960
    void vf03() override;  // slot 3: 0x0801f9a0
    void vf09() override;  // slot 9: 0x08020198
    void vf19() override;  // slot 25: 0x0801fa04
};

// --------------------------------------------------------------------------
// factory name "PlacedAnimation", entry 0x0806a8a8
// sizeof = 0x7c (factory allocation)
// vtable 0x02001dd0, vptr at this+0x4
// ctor 0x08020218; dtor 0x080203a0
// Create 0x080201e0
// Entity constructor inlined into ctor
class PlacedAnimation : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806c04c -> "PlacedAnimation"
    static TypeId GetTypeId();  // 0x08020a94
    PlacedAnimation();  // 0x08020218 (real parameters not yet recovered)
    static Entity* Create();  // 0x080201e0
    ~PlacedAnimation() override;  // slot 2: 0x080203a0
    void vf03() override;  // slot 3: 0x080203f0
    void vf09() override;  // slot 9: 0x08020a80
    void vf0C() override;  // slot 12: 0x08020a90
    const char* GetClassName() const override;  // slot 13: 0x08020a84
    void* Cast(TypeId id) override;  // slot 14: 0x0802019c
    void vf17() override;  // slot 23: 0x08020364
    void vf18() override;  // slot 24: 0x080201bc
    void vf19() override;  // slot 25: 0x080204f8
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   PlayingSequenceState           enter 0x08020838  exit 0x08020a20  update 0x080208a0
};

// --------------------------------------------------------------------------
// factory name "AreaFade", entry 0x0806aa28
// sizeof = 0x34 (factory allocation)
// vtable 0x02001ea8, vptr at this+0x4
// ctor 0x08020ad8; dtor 0x08069b64
// Create 0x08020abc
// Entity constructor inlined into ctor
class PlacedAreaFade : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806c0b0 -> "PlacedAreaFade"
    static TypeId GetTypeId();  // 0x08020ca0
    PlacedAreaFade();  // 0x08020ad8 (real parameters not yet recovered)
    static Entity* Create();  // 0x08020abc
    ~PlacedAreaFade() override;  // slot 2: 0x08069b64
    void vf03() override;  // slot 3: 0x08020b5c
    void vf0C() override;  // slot 12: 0x08020c9c
    const char* GetClassName() const override;  // slot 13: 0x08020c90
    void* Cast(TypeId id) override;  // slot 14: 0x08020a9c
    void vf19() override;  // slot 25: 0x08020b34
};

// --------------------------------------------------------------------------
// factory name "UI_MessageBox", entry 0x0806a858
// sizeof = 0x80 (factory allocation)
// vtable 0x02002148, vptr at this+0x4
// ctor 0x08021478; dtor 0x0802163c
// Create 0x08021440
// Entity constructor inlined into ctor
class PlacedMessageBox : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806c13c -> "PlacedMessageBox"
    static TypeId GetTypeId();  // 0x08021bc0
    PlacedMessageBox();  // 0x08021478 (real parameters not yet recovered)
    static Entity* Create();  // 0x08021440
    ~PlacedMessageBox() override;  // slot 2: 0x0802163c
    void vf03() override;  // slot 3: 0x08021694
    void vf09() override;  // slot 9: 0x08021bac
    void vf0C() override;  // slot 12: 0x08021bbc
    const char* GetClassName() const override;  // slot 13: 0x08021bb0
    void* Cast(TypeId id) override;  // slot 14: 0x08021420
    void vf19() override;  // slot 25: 0x080216f8
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   IdleState                      enter 0x08021858  exit 0x08021894  update 0x08021890
    //   ActiveState                    enter 0x080218cc  exit 0x08021a80  update 0x08021908
    //   SendChoiceState                enter 0x08021aa0  exit 0x08021b00  update 0x08021aac
};

// --------------------------------------------------------------------------
// factory name "PlacedSong", entry 0x0806ab38
// sizeof = 0x34 (factory allocation)
// vtable 0x020022f8, vptr at this+0x4
// ctor 0x08021d18; dtor 0x08021d78
// Create 0x08021cfc
// no type ID of its own: inherits Entity's Cast/GetClassName
// Entity constructor inlined into ctor
class PlacedSong : public Entity {
 public:
    PlacedSong();  // 0x08021d18 (real parameters not yet recovered)
    static Entity* Create();  // 0x08021cfc
    ~PlacedSong() override;  // slot 2: 0x08021d78
    void vf03() override;  // slot 3: 0x08021ddc
    void vf19() override;  // slot 25: 0x08021da4
};

// --------------------------------------------------------------------------
// factory name "TextBanner", entry 0x0806aaa8
// sizeof = 0x144 (factory allocation)
// vtable 0x020024c0, vptr at this+0x4
// ctor 0x08023394; dtor 0x0802366c
// Create 0x08023354
class PlacedTextBanner : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806c2b8 -> "PlacedTextBanner"
    static TypeId GetTypeId();  // 0x08023cdc
    PlacedTextBanner();  // 0x08023394 (real parameters not yet recovered)
    static Entity* Create();  // 0x08023354
    ~PlacedTextBanner() override;  // slot 2: 0x0802366c
    void vf03() override;  // slot 3: 0x080236dc
    void vf09() override;  // slot 9: 0x08023cc0
    void vf0C() override;  // slot 12: 0x08023cd8
    const char* GetClassName() const override;  // slot 13: 0x08023ccc
    void* Cast(TypeId id) override;  // slot 14: 0x08023334
    void vf19() override;  // slot 25: 0x0802377c
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   FallInState                    enter 0x080239b4  exit 0x08023c8c  update 0x08023a44
    //   IdleState                      enter 0x08023c98  exit 0x08023cbc  update 0x08023ca4
};

// --------------------------------------------------------------------------
// factory name "PlacedTimer", entry 0x0806a938
// sizeof = 0x6c (factory allocation)
// vtable 0x02002598, vptr at this+0x4
// ctor 0x08023d04; dtor 0x08023df8
// Create 0x08023e30
// Entity constructor inlined into ctor
class PlacedTimer : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806c314 -> "PlacedTimer"
    static TypeId GetTypeId();  // 0x08024590
    PlacedTimer();  // 0x08023d04 (real parameters not yet recovered)
    static Entity* Create();  // 0x08023e30
    ~PlacedTimer() override;  // slot 2: 0x08023df8
    void vf03() override;  // slot 3: 0x08023e68
    void vf09() override;  // slot 9: 0x0802457c
    void vf0C() override;  // slot 12: 0x0802458c
    const char* GetClassName() const override;  // slot 13: 0x08024580
    void* Cast(TypeId id) override;  // slot 14: 0x08023ce4
    void vf18() override;  // slot 24: 0x08023e2c
    void vf19() override;  // slot 25: 0x08023ecc
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   TimingState                    enter 0x0802451c  exit 0x08024578  update 0x08024520
    //   IdleState                      enter 0x080244e0  exit 0x08024500  update 0x080244fc
};

// --------------------------------------------------------------------------
// factory name "PlayerCutsceneAction" (also "TutorialStation"), entry 0x0806aac8
// sizeof = 0x34 (factory allocation)
// vtable 0x02002748, vptr at this+0x4
// ctor 0x080246e4; dtor 0x08069c14
// Create 0x080246c8
// no type ID of its own: inherits Entity's Cast/GetClassName
// Entity constructor inlined into ctor
class PlayerCutsceneAction : public Entity {
 public:
    PlayerCutsceneAction();  // 0x080246e4 (real parameters not yet recovered)
    static Entity* Create();  // 0x080246c8
    ~PlayerCutsceneAction() override;  // slot 2: 0x08069c14
    void vf03() override;  // slot 3: 0x08024740
    void vf19() override;  // slot 25: 0x08024744
};

// --------------------------------------------------------------------------
// factory name "PushAction", entry 0x0806a9e8
// sizeof = 0x30 (factory allocation)
// vtable 0x02002820, vptr at this+0x4
// ctor 0x080247cc; dtor 0x08024828
// Create 0x080247b0
// no type ID of its own: inherits Entity's Cast/GetClassName
// Entity constructor inlined into ctor
class PushAction : public Entity {
 public:
    PushAction();  // 0x080247cc (real parameters not yet recovered)
    static Entity* Create();  // 0x080247b0
    ~PushAction() override;  // slot 2: 0x08024828
    void vf03() override;  // slot 3: 0x0802488c
    void vf19() override;  // slot 25: 0x08024854
};

// --------------------------------------------------------------------------
// factory name "RandomTargetNotifier", entry 0x0806aa38
// sizeof = 0x30 (factory allocation)
// vtable 0x020028f8, vptr at this+0x4
// ctor 0x080248b0; dtor 0x080248f0
// Create 0x08024924
// Entity constructor inlined into ctor
class RandomTargetNotifier : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806c3a4 -> "RandomTargetNotifier"
    static TypeId GetTypeId();  // 0x0802498c
    RandomTargetNotifier();  // 0x080248b0 (real parameters not yet recovered)
    static Entity* Create();  // 0x08024924
    ~RandomTargetNotifier() override;  // slot 2: 0x080248f0
    void vf03() override;  // slot 3: 0x0802495c
    void vf0C() override;  // slot 12: 0x08024988
    const char* GetClassName() const override;  // slot 13: 0x0802497c
    void* Cast(TypeId id) override;  // slot 14: 0x08024890
    void vf19() override;  // slot 25: 0x08024960
};

// --------------------------------------------------------------------------
// factory name "RespawnPosition", entry 0x0806a838
// sizeof = 0x30 (factory allocation)
// vtable 0x020029d0, vptr at this+0x4
// ctor 0x080249b8; dtor 0x08024a14
// Create 0x0802499c
// no type ID of its own: inherits Entity's Cast/GetClassName
// Entity constructor inlined into ctor
class RespawnPosition : public Entity {
 public:
    RespawnPosition();  // 0x080249b8 (real parameters not yet recovered)
    static Entity* Create();  // 0x0802499c
    ~RespawnPosition() override;  // slot 2: 0x08024a14
    void vf03() override;  // slot 3: 0x08024ab0
    void vf19() override;  // slot 25: 0x08024a40
};

// --------------------------------------------------------------------------
// factory name "AutoWalker", entry 0x0806aa98
// sizeof = 0x11c (factory allocation)
// vtable 0x0200356c, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x44 -> 0x0200354c
// ctor 0x080283b0; dtor 0x08028488
// Create 0x08028370
// RTTI declares parent SideScrollingObject (C++ base from constructor: SideScrollingCreature)
class SideScrollingAutoWalker : public SideScrollingCreature {
 public:
    static const char* const kTypeName;  // 0x0806c6e8 -> "SideScrollingAutoWalker"
    static TypeId GetTypeId();  // 0x08028a30
    SideScrollingAutoWalker();  // 0x080283b0 (real parameters not yet recovered)
    static Entity* Create();  // 0x08028370
    ~SideScrollingAutoWalker() override;  // slot 2: 0x08028488
    void vf09() override;  // slot 9: 0x08028a14
    void vf0C() override;  // slot 12: 0x08028a2c
    const char* GetClassName() const override;  // slot 13: 0x08028a20
    void* Cast(TypeId id) override;  // slot 14: 0x08028350
    void vf19() override;  // slot 25: 0x08028544
    void vf1C() override;  // slot 28: 0x080284cc
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   WalkingState                   enter 0x08028864  exit 0x08028a10  update 0x08028874
    //   WaitingState                   enter 0x08028844  exit 0x08028860  update 0x08028854
};

// --------------------------------------------------------------------------
// factory name "Chaseable", entry 0x0806aa88
// sizeof = 0x120 (factory allocation)
// vtable 0x020036ec, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x44 -> 0x020036cc
// ctor 0x08028a98; dtor 0x08028cfc
// Create 0x08028a58
// RTTI declares parent SideScrollingObject (C++ base from constructor: SideScrollingCreature)
class SideScrollingBackgroundChaseable : public SideScrollingCreature {
 public:
    static const char* const kTypeName;  // 0x0806c780 -> "SideScrollingBackgroundChaseable"
    static TypeId GetTypeId();  // 0x080291b8
    SideScrollingBackgroundChaseable();  // 0x08028a98 (real parameters not yet recovered)
    static Entity* Create();  // 0x08028a58
    ~SideScrollingBackgroundChaseable() override;  // slot 2: 0x08028cfc
    void vf09() override;  // slot 9: 0x0802919c
    void vf0C() override;  // slot 12: 0x080291b4
    const char* GetClassName() const override;  // slot 13: 0x080291a8
    void* Cast(TypeId id) override;  // slot 14: 0x08028a38
    void vf19() override;  // slot 25: 0x08028e20
    void vf1C() override;  // slot 28: 0x08028d6c
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   IdleState                      enter 0x08028fa4  exit 0x08029174  update 0x08028fa8
    //   StoppedState                   enter 0x08029178  exit 0x08029198  update 0x0802918c
};

// --------------------------------------------------------------------------
// factory name "Balloon", entry 0x0806ab68
// sizeof = 0x118 (factory allocation)
// vtable 0x0200386c, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x44 -> 0x0200384c
// ctor 0x08029220; dtor 0x0802932c
// Create 0x080291e0
// RTTI declares parent SideScrollingObject (C++ base from constructor: SideScrollingCreature)
class SideScrollingBalloon : public SideScrollingCreature {
 public:
    static const char* const kTypeName;  // 0x0806c808 -> "SideScrollingBalloon"
    static TypeId GetTypeId();  // 0x0802a318
    SideScrollingBalloon();  // 0x08029220 (real parameters not yet recovered)
    static Entity* Create();  // 0x080291e0
    ~SideScrollingBalloon() override;  // slot 2: 0x0802932c
    void vf09() override;  // slot 9: 0x0802a2fc
    void vf0C() override;  // slot 12: 0x0802a314
    const char* GetClassName() const override;  // slot 13: 0x0802a308
    void* Cast(TypeId id) override;  // slot 14: 0x080291c0
    void vf1A() override;  // slot 26: 0x080293e8
    void vf1C() override;  // slot 28: 0x08029370
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   IdleState                      enter 0x0802977c  exit 0x080297c4  update 0x080297c0
    //   FloatingWithPlayerState        enter 0x080297c8  exit 0x08029dc0  update 0x08029974
    //   PoppedState                    enter 0x08029f64  exit 0x0802a2f8  update 0x08029fa0
    //   FloatingWithoutPlayerState     enter 0x08029dc4  exit 0x08029f60  update 0x08029dcc
    //   AppearState                    enter 0x0802a13c  exit 0x0802a138  update 0x0802a170
};

// --------------------------------------------------------------------------
// factory name "BasicDamagable", entry 0x0806ab08
// sizeof = 0x128 (factory allocation)
// vtable 0x02003a14, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x44 -> 0x020039f4, this+0x48 -> 0x020039cc
// ctor 0x0802a394; dtor 0x0802a648
// Create 0x0802a354
class SideScrollingBasicDamagable : public SideScrollingCreature {
 public:
    static const char* const kTypeName;  // 0x0806c918 -> "SideScrollingBasicDamagable"
    static TypeId GetTypeId();  // 0x0802b90c
    SideScrollingBasicDamagable();  // 0x0802a394 (real parameters not yet recovered)
    static Entity* Create();  // 0x0802a354
    ~SideScrollingBasicDamagable() override;  // slot 2: 0x0802a648
    void vf09() override;  // slot 9: 0x0802b8f0
    void vf0C() override;  // slot 12: 0x0802b908
    const char* GetClassName() const override;  // slot 13: 0x0802b8fc
    void* Cast(TypeId id) override;  // slot 14: 0x0802a320
    void vf18() override;  // slot 24: 0x0802a340
    void vf19() override;  // slot 25: 0x0802a784
    void vf1A() override;  // slot 26: 0x0802a950
    void vf1C() override;  // slot 28: 0x0802a6a8
    void vf25() override;  // slot 37: 0x0802b824
    void vf28() override;  // slot 40: 0x0802b690
    void vf29() override;  // slot 41: 0x0802b4b4
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   IdleGalactusState              enter 0x0802a9bc  exit 0x0802abcc  update 0x0802aa24
    //   IdleState                      enter 0x0802a99c  exit 0x0802a9b8  update 0x0802a9b4
    //   DestroyedState                 enter 0x0802b490  exit 0x0802b4b0  update 0x0802b4ac
    //   BreakingState                  enter 0x0802ade8  exit 0x0802afa4  update 0x0802ae08
    //   InactiveState                  enter 0x0802abd0  exit 0x0802ade4  update 0x0802ac3c
    //   DamageState                    enter 0x0802afa8  exit 0x0802b48c  update 0x0802afd0
};

// --------------------------------------------------------------------------
// factory name "CuriousObject", entry 0x0806ab18
// sizeof = 0x114 (factory allocation)
// vtable 0x02003e48, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x44 -> 0x02003e28, this+0x48 -> 0x02003e00
// ctor 0x0802cdcc; dtor 0x0802cf40
// Create 0x0802cd8c
class SideScrollingCuriousObject : public SideScrollingCreature {
 public:
    static const char* const kTypeName;  // 0x0806ca9c -> "SideScrollingCuriousObject"
    static TypeId GetTypeId();  // 0x0802da04
    SideScrollingCuriousObject();  // 0x0802cdcc (real parameters not yet recovered)
    static Entity* Create();  // 0x0802cd8c
    ~SideScrollingCuriousObject() override;  // slot 2: 0x0802cf40
    void vf09() override;  // slot 9: 0x0802d9e8
    void vf0C() override;  // slot 12: 0x0802da00
    const char* GetClassName() const override;  // slot 13: 0x0802d9f4
    void* Cast(TypeId id) override;  // slot 14: 0x0802cd58
    void vf18() override;  // slot 24: 0x0802cd78
    void vf19() override;  // slot 25: 0x0802d0b8
    void vf1A() override;  // slot 26: 0x0802d284
    void vf1C() override;  // slot 28: 0x0802cfa0
    void vf25() override;  // slot 37: 0x0802d9cc
    void vf28() override;  // slot 40: 0x0802d844
    void vf29() override;  // slot 41: 0x0802d6c0
    void vf2A() override;  // slot 42: 0x0802d2dc
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   IdleState                      enter 0x0802d364  exit 0x0802d3dc  update 0x0802d3d8
    //   DestroyedState                 enter 0x0802d69c  exit 0x0802d6bc  update 0x0802d6b8
    //   BreakingState                  enter 0x0802d3e0  exit 0x0802d698  update 0x0802d4fc
};

// --------------------------------------------------------------------------
// factory name "SideScrollingEndLevel", entry 0x0806ab98
// sizeof = 0xe0 (factory allocation)
// vtable 0x02003fc8, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x44 -> 0x02003fa8
// ctor 0x0802da5c; dtor 0x0802dad0
// Create 0x0802da1c
// no type ID of its own: inherits SideScrollingCreature's Cast/GetClassName
class SideScrollingEndLevel : public SideScrollingCreature {
 public:
    SideScrollingEndLevel();  // 0x0802da5c (real parameters not yet recovered)
    static Entity* Create();  // 0x0802da1c
    ~SideScrollingEndLevel() override;  // slot 2: 0x0802dad0
    void vf03() override;  // slot 3: 0x0802db60
    void vf18() override;  // slot 24: 0x0802da18
    void vf1A() override;  // slot 26: 0x0802db14
};

// --------------------------------------------------------------------------
// vtable 0x02004148, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x44 -> 0x02004128
// ctor 0x0802db8c; dtor 0x0802dbf8
// RTTI declares parent SideScrollingObject (C++ base from constructor: SideScrollingCreature)
class SideScrollingFloatingBubble : public SideScrollingCreature {
 public:
    static const char* const kTypeName;  // 0x0806cb70 -> "SideScrollingFloatingBubble"
    static TypeId GetTypeId();  // 0x0802dc90
    SideScrollingFloatingBubble();  // 0x0802db8c (real parameters not yet recovered)
    ~SideScrollingFloatingBubble() override;  // slot 2: 0x0802dbf8
    void vf0C() override;  // slot 12: 0x0802dc8c
    const char* GetClassName() const override;  // slot 13: 0x0802dc80
    void* Cast(TypeId id) override;  // slot 14: 0x0802db6c
    void vf1A() override;  // slot 26: 0x0802dc7c
    void vf1C() override;  // slot 28: 0x0802dc3c
};

// --------------------------------------------------------------------------
// factory name "NPC", entry 0x0806aa58
// sizeof = 0x16c (factory allocation)
// vtable 0x0200534c, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x44 -> 0x0200532c, this+0x48 -> 0x02005304, this+0x50 -> 0x0200526c
// ctor 0x0804bf3c; dtor 0x0804c3a0
// Create 0x0804be50
class SideScrollingNPC : public SideScrollingCreature {
 public:
    static const char* const kTypeName;  // 0x0806dbc8 -> "SideScrollingNPC"
    static TypeId GetTypeId();  // 0x0804d158
    SideScrollingNPC();  // 0x0804bf3c (real parameters not yet recovered)
    static Entity* Create();  // 0x0804be50
    ~SideScrollingNPC() override;  // slot 2: 0x0804c3a0
    void vf09() override;  // slot 9: 0x0804d124
    void vf0C() override;  // slot 12: 0x0804d154
    const char* GetClassName() const override;  // slot 13: 0x0804d148
    void* Cast(TypeId id) override;  // slot 14: 0x0804bdec
    void vf18() override;  // slot 24: 0x0804be0c
    void vf19() override;  // slot 25: 0x0804c42c
    void vf1C() override;  // slot 28: 0x0804c488
    void vf2A() override;  // slot 42: 0x0804cf50
    virtual void vf2B();  // slot 43: 0x0804c5c0
    virtual void vf2C();  // slot 44: 0x0804c5cc
    virtual void vf2D();  // slot 45: 0x0804c760
    virtual void vf2E();  // slot 46: 0x0804c794
    virtual void vf2F();  // slot 47: 0x0804c934
    virtual void vf30();  // slot 48: 0x0804c938
    virtual void vf31();  // slot 49: 0x0804c984
    virtual void vf32();  // slot 50: 0x0804cb34
    virtual void vf33();  // slot 51: 0x0804cb40
    virtual void vf34();  // slot 52: 0x0804cb60
    virtual void vf35();  // slot 53: 0x0804ccf4
    virtual void vf36();  // slot 54: 0x0804ccf8
    virtual void vf37();  // slot 55: 0x0804ccfc
    virtual void vf38();  // slot 56: 0x0804cd00
};

// --------------------------------------------------------------------------
// vtable 0x02004494, vptr at this+0x4
// ctor 0x0802e998; dtor 0x0802e9ec
class SideScrollingParticleEffect : public SideScrollingObject {
 public:
    static const char* const kTypeName;  // 0x0806cc20 -> "SideScrollingParticleEffect"
    static TypeId GetTypeId();  // 0x0802ea58
    SideScrollingParticleEffect();  // 0x0802e998 (real parameters not yet recovered)
    ~SideScrollingParticleEffect() override;  // slot 2: 0x0802e9ec
    void vf03() override;  // slot 3: 0x0802ea18
    void vf0C() override;  // slot 12: 0x0802ea54
    const char* GetClassName() const override;  // slot 13: 0x0802ea48
    void* Cast(TypeId id) override;  // slot 14: 0x0802e978
};

// --------------------------------------------------------------------------
// factory name "Pickup", entry 0x0806a9c8
// sizeof = 0x94 (factory allocation)
// vtable 0x0200457c, vptr at this+0x4
// ctor 0x0802ec70; dtor 0x0802eda8
// Create 0x0802ec2c
class SideScrollingPickup : public SideScrollingObject {
 public:
    static const char* const kTypeName;  // 0x0806cc58 -> "SideScrollingPickup"
    static TypeId GetTypeId();  // 0x08030eec
    SideScrollingPickup();  // 0x0802ec70 (real parameters not yet recovered)
    static Entity* Create();  // 0x0802ec2c
    ~SideScrollingPickup() override;  // slot 2: 0x0802eda8
    void vf03() override;  // slot 3: 0x0802edec
    void vf09() override;  // slot 9: 0x08030ed8
    void vf0C() override;  // slot 12: 0x08030ee8
    const char* GetClassName() const override;  // slot 13: 0x08030edc
    void* Cast(TypeId id) override;  // slot 14: 0x0802ea60
    void vf19() override;  // slot 25: 0x0802f690
    void vf1A() override;  // slot 26: 0x0802f050
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   FlyingToHUD                    enter 0x080302dc  exit 0x08030e54  update 0x08030b84
    //   PickedUp                       enter 0x0802fdf8  exit 0x080302cc  update 0x08030038
    //   Active                         enter 0x08030e58  exit 0x08030e90  update 0x08030e68
};

// --------------------------------------------------------------------------
// factory name "Platform", entry 0x0806a988
// sizeof = 0x84 (factory allocation)
// vtable 0x02004664, vptr at this+0x4
// ctor 0x08030f50; dtor 0x080310c4
// Create 0x08030f14
class SideScrollingPlatform : public SideScrollingObject {
 public:
    static const char* const kTypeName;  // 0x0806cd7c -> "SideScrollingPlatform"
    static TypeId GetTypeId();  // 0x08031a38
    SideScrollingPlatform();  // 0x08030f50 (real parameters not yet recovered)
    static Entity* Create();  // 0x08030f14
    ~SideScrollingPlatform() override;  // slot 2: 0x080310c4
    void vf03() override;  // slot 3: 0x08031100
    void vf09() override;  // slot 9: 0x08031a24
    void vf0C() override;  // slot 12: 0x08031a34
    const char* GetClassName() const override;  // slot 13: 0x08031a28
    void* Cast(TypeId id) override;  // slot 14: 0x08030ef4
    void vf1A() override;  // slot 26: 0x080311a4
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   MovingState                    enter 0x08031438  exit 0x0803157c  update 0x0803143c
    //   ChangeDirectionState           enter 0x08031580  exit 0x08031754  update 0x080315b0
};

// --------------------------------------------------------------------------
// vtable 0x0200490c, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x44 -> 0x020048ec, this+0x48 -> 0x0200474c, this+0xe4 -> 0x02004774
// ctor 0x08031a60; dtor 0x08031e00
class SideScrollingPlayer : public SideScrollingCreature {
 public:
    static const char* const kTypeName;  // 0x0806ce38 -> "SideScrollingPlayer"
    static TypeId GetTypeId();  // 0x080488f8
    SideScrollingPlayer();  // 0x08031a60 (real parameters not yet recovered)
    ~SideScrollingPlayer() override;  // slot 2: 0x08031e00
    void vf05() override;  // slot 5: 0x08043b7c
    void vf06() override;  // slot 6: 0x08043b70
    void vf08() override;  // slot 8: 0x080487cc
    void vf09() override;  // slot 9: 0x080487c0
    void vf0B() override;  // slot 11: 0x08047a60
    void vf0C() override;  // slot 12: 0x080488f4
    const char* GetClassName() const override;  // slot 13: 0x080488e8
    void* Cast(TypeId id) override;  // slot 14: 0x08031a40
    void vf1A() override;  // slot 26: 0x08043a9c
    void vf1B() override;  // slot 27: 0x080488a4
    void vf1C() override;  // slot 28: 0x08031ec0
    void vf1E() override;  // slot 30: 0x08043b34
    void vf1F() override;  // slot 31: 0x08044cc4
    void vf20() override;  // slot 32: 0x08047ea0
    void vf23() override;  // slot 35: 0x08043b54
    void vf28() override;  // slot 40: 0x080427d4
    void vf29() override;  // slot 41: 0x08042578
    void vf2A() override;  // slot 42: 0x08047aac
    virtual void vf2B();  // slot 43: 0x08032b54
    virtual void vf2C();  // slot 44: 0x08045b54
    virtual void vf2D();  // slot 45: 0x0804656c
    virtual void vf2E();  // slot 46: 0x08046724
    virtual void vf2F();  // slot 47: 0x08043b88
    virtual void vf30();  // slot 48: 0x08043f40
    virtual void vf31();  // slot 49: 0x08044a74
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   LevelWaitStartState            enter 0x0803387c  exit 0x08033b08  update 0x08033958
    //   EndOfBonusLevelState           enter 0x0803ac80  exit 0x0803ad50  update 0x0803acf4
    //   DieInitialState                enter 0x080346a8  exit 0x08034b2c  update 0x0803497c
    //   ClimbDownLedgeState            enter 0x0803ba18  exit 0x0803bca8  update 0x0803bad0
    //   SlideOffLedgeState             enter 0x0803ad54  exit 0x0803addc  update 0x0803ad80
    //   SlideOffLedgeBackwardsState    enter 0x0803ade0  exit 0x0803ae68  update 0x0803ae0c
    //   TeeterState                    enter 0x08039eb8  exit 0x0803a268  update 0x08039edc
    //   IdleState                      enter 0x08034234  exit 0x080344b4  update 0x080342f4
    //   TrampolineState                enter 0x0803eeec  exit 0x0803ef84  update 0x0803ef30
    //   StandState                     enter 0x08032b64  exit 0x08033878  update 0x08032be0
    //   DieFallState                   enter 0x08034b30  exit 0x08034dd4  update 0x08034b64
    //   DashState                      enter 0x08035898  exit 0x080360f8  update 0x080358ec
    //   StandToCrawlState              enter 0x08036d20  exit 0x08036ef4  update 0x08036d44
    //   RunState                       enter 0x08035048  exit 0x08035894  update 0x08035074
    //   CrawlToStandState              enter 0x08036ef8  exit 0x08037254  update 0x08036f14
    //   CrawlIdleState                 enter 0x080367d8  exit 0x08036b48  update 0x08036810
    //   CrawlState                     enter 0x0803647c  exit 0x080367d4  update 0x08036498
    //   CrawlTurnState                 enter 0x08036b4c  exit 0x08036d14  update 0x08036b68
    //   HangOnRopeState                enter 0x0803be64  exit 0x0803c3c8  update 0x0803befc
    //   GrabOnMonkeyBarsState          enter 0x0803cab8  exit 0x0803cd00  update 0x0803cb38
    //   InAirForwardState              enter 0x08037a84  exit 0x080382a4  update 0x08037a90
    //   InAirTurnState                 enter 0x080382a8  exit 0x08038948  update 0x080382c8
    //   GrabLedgeState                 enter 0x0803ae6c  exit 0x0803b3e8  update 0x0803aec8
    //   InAirState                     enter 0x08037260  exit 0x08037a80  update 0x0803726c
    //   ClimbOntoLedgeState            enter 0x0803b828  exit 0x0803ba0c  update 0x0803b870
    //   ClingToLedgeState              enter 0x0803b414  exit 0x0803b7fc  update 0x0803b470
    //   ClimbRopeState                 enter 0x0803c3cc  exit 0x0803c718  update 0x0803c3fc
    //   SlideDownRopeState             enter 0x0803c71c  exit 0x0803c8dc  update 0x0803c740
    //   TurnOnRopeState                enter 0x0803c8e0  exit 0x0803caac  update 0x0803c908
    //   HangOnMonkeyBarsState          enter 0x0803cd0c  exit 0x0803d094  update 0x0803cd3c
    //   MoveOnMonkeyBarsState          enter 0x0803d290  exit 0x0803d618  update 0x0803d2b8
    //   TurnOnMonkeyBarsState          enter 0x0803d0a0  exit 0x0803d278  update 0x0803d0d4
    //   SwimState                      enter 0x0803d844  exit 0x0803dd98  update 0x0803d8b4
    //   JumpOutOfWaterState            enter 0x0803e500  exit 0x0803e880  update 0x0803e53c
    //   SwimTurnState                  enter 0x0803e15c  exit 0x0803e4d8  update 0x0803e194
    //   SwimForwardState               enter 0x0803ddb4  exit 0x0803e140  update 0x0803ddec
    //   FinishJumpOutOfWaterState      enter 0x0803e89c  exit 0x0803ea7c  update 0x0803e8cc
    //   BalloonFloatTurnState          enter 0x0803ed0c  exit 0x0803eed4  update 0x0803ed34
    //   BalloonFloatState              enter 0x0803ea98  exit 0x0803ed00  update 0x0803eae4
    //   SwingOnRopeState               enter 0x0803bcc0  exit 0x0803be20  update 0x0803bd54
    //   LandRunState                   enter 0x08039524  exit 0x08039bd4  update 0x08039558
    //   LandState                      enter 0x08038958  exit 0x08039508  update 0x0803898c
    //   StartSwimmingState             enter 0x0803d624  exit 0x0803d838  update 0x0803d664
    //   TurnState                      enter 0x080360fc  exit 0x08036470  update 0x08036118
    //   InteractState                  enter 0x0803efac  exit 0x0803f174  update 0x0803efc8
    //   LevelCompleteState             enter 0x08039bf0  exit 0x08039eb4  update 0x08039c70
    //   RespawnFadeDownState           enter 0x08044e98  exit 0x08045660  update 0x08044eb8
    //   RespawnFadeUpState             enter 0x080456a0  exit 0x08045854  update 0x080456b4
    //   RespawnState                   enter 0x0803a26c  exit 0x0803a45c  update 0x0803a294
    //   ExitCutsceneModeState          enter 0x0803a828  exit 0x0803abdc  update 0x0803a82c
    //   LevelStartState                enter 0x08033b0c  exit 0x08033d38  update 0x08033b30
    //   LevelEndState                  enter 0x08033d3c  exit 0x08033fc4  update 0x08033dbc
    //   GameEndState                   enter 0x08033ff4  exit 0x08034230  update 0x08034020
    //   FreezeState                    enter 0x0803abe0  exit 0x0803ac4c  update 0x0803ac3c
    //   RocketState                    enter 0x0803f178  exit 0x0803f4a4  update 0x0803f3e4
    //   BubbleState                    enter 0x0803f4c8  exit 0x0803fc54  update 0x0803f924
    //   BalloonMinigameState           enter 0x0803fc60  exit 0x0803ff48  update 0x0803fec8
    //   PlayCutsceneSequenceState      enter 0x0803a470  exit 0x0803a818  update 0x0803a48c
};

// --------------------------------------------------------------------------
// vtable 0x02004b94, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x44 -> 0x02004b74, this+0x48 -> 0x02004b4c, this+0x50 -> 0x02004ab4
// ctor 0x0804939c; dtor 0x0804968c
class SideScrollingProjectile : public SideScrollingCreature {
 public:
    static const char* const kTypeName;  // 0x0806d890 -> "SideScrollingProjectile"
    static TypeId GetTypeId();  // 0x0804aa44
    SideScrollingProjectile();  // 0x0804939c (real parameters not yet recovered)
    ~SideScrollingProjectile() override;  // slot 2: 0x0804968c
    void vf09() override;  // slot 9: 0x0804aa28
    void vf0C() override;  // slot 12: 0x0804aa40
    const char* GetClassName() const override;  // slot 13: 0x0804aa34
    void* Cast(TypeId id) override;  // slot 14: 0x080492d8
    void vf1A() override;  // slot 26: 0x08049cf4
    void vf1C() override;  // slot 28: 0x0804999c
    void vf23() override;  // slot 35: 0x08049890
    void vf24() override;  // slot 36: 0x0804998c
    void vf28() override;  // slot 40: 0x08049cf0
    void vf29() override;  // slot 41: 0x08049cec
    virtual void vf2B();  // slot 43: 0x080496e0
    virtual void vf2C();  // slot 44: 0x0804aa10
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   HomingState                    enter 0x0804a504  exit 0x0804a84c  update 0x0804a524
    //   FlipRotateState                enter 0x0804a850  exit 0x0804a918  update 0x0804a880
    //   MovingState                    enter 0x0804a43c  exit 0x0804a4dc  update 0x0804a470
    //   ExplodingState                 enter 0x0804a91c  exit 0x0804a9f4  update 0x0804a9d4
};

// --------------------------------------------------------------------------
// factory name "SideScrollingRespawn", entry 0x0806ab88
// sizeof = 0x118 (factory allocation)
// vtable 0x02004d24, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x44 -> 0x02004d04
// ctor 0x0804aabc; dtor 0x0804ad34
// Create 0x0804aa7c
class SideScrollingRespawnPoint : public SideScrollingCreature {
 public:
    static const char* const kTypeName;  // 0x0806da00 -> "SideScrollingRespawnPoint"
    static TypeId GetTypeId();  // 0x0804b440
    SideScrollingRespawnPoint();  // 0x0804aabc (real parameters not yet recovered)
    static Entity* Create();  // 0x0804aa7c
    ~SideScrollingRespawnPoint() override;  // slot 2: 0x0804ad34
    void vf03() override;  // slot 3: 0x0804adac
    void vf09() override;  // slot 9: 0x0804b424
    void vf0C() override;  // slot 12: 0x0804b43c
    const char* GetClassName() const override;  // slot 13: 0x0804b430
    void* Cast(TypeId id) override;  // slot 14: 0x0804aa4c
    void vf18() override;  // slot 24: 0x0804aa78
    void vf1A() override;  // slot 26: 0x0804ad78
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   RespawnState                   enter 0x0804b0c4  exit 0x0804b28c  update 0x0804b0e4
    //   ActiveState                    enter 0x0804b0ac  exit 0x0804b0c0  update 0x0804b0bc
    //   IdleState                      enter 0x0804b290  exit 0x0804b420  update 0x0804b2a0
    //   TriggeredState                 enter 0x0804ae64  exit 0x0804b0a8  update 0x0804af20
};

// --------------------------------------------------------------------------
// factory name "Rope_SS", entry 0x0806aa78
// sizeof = 0x38 (factory allocation)
// vtable 0x02004e84, vptr at this+0x4
// ctor 0x0804b468; dtor 0x08069ec4
// Create 0x0804b520
class SideScrollingRope : public SideScrollingObject {
 public:
    static const char* const kTypeName;  // 0x0806dad0 -> "SideScrollingRope"
    static TypeId GetTypeId();  // 0x0804b730
    SideScrollingRope();  // 0x0804b468 (real parameters not yet recovered)
    static Entity* Create();  // 0x0804b520
    ~SideScrollingRope() override;  // slot 2: 0x08069ec4
    void vf03() override;  // slot 3: 0x0804b55c
    void vf0C() override;  // slot 12: 0x0804b72c
    const char* GetClassName() const override;  // slot 13: 0x0804b720
    void* Cast(TypeId id) override;  // slot 14: 0x0804b448
    void vf18() override;  // slot 24: 0x0804b4d8
};

// --------------------------------------------------------------------------
// factory name "Trampoline", entry 0x0806ab78
// sizeof = 0x10c (factory allocation)
// vtable 0x02004f8c, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x44 -> 0x02004f6c
// ctor 0x0804b798; dtor 0x0804b870
// Create 0x0804b758
// RTTI declares parent SideScrollingObject (C++ base from constructor: SideScrollingCreature)
class SideScrollingTrampoline : public SideScrollingCreature {
 public:
    static const char* const kTypeName;  // 0x0806db0c -> "SideScrollingTrampoline"
    static TypeId GetTypeId();  // 0x0804bccc
    SideScrollingTrampoline();  // 0x0804b798 (real parameters not yet recovered)
    static Entity* Create();  // 0x0804b758
    ~SideScrollingTrampoline() override;  // slot 2: 0x0804b870
    void vf09() override;  // slot 9: 0x0804bcb0
    void vf0C() override;  // slot 12: 0x0804bcc8
    const char* GetClassName() const override;  // slot 13: 0x0804bcbc
    void* Cast(TypeId id) override;  // slot 14: 0x0804b738
    void vf1A() override;  // slot 26: 0x0804b924
    void vf1C() override;  // slot 28: 0x0804b8b4
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   IdleState                      enter 0x0804bafc  exit 0x0804bb10  update 0x0804bb0c
    //   BounceState                    enter 0x0804bb14  exit 0x0804bcac  update 0x0804bb24
};

// --------------------------------------------------------------------------
// factory name "Trap", entry 0x0806ab28
// sizeof = 0x128 (factory allocation)
// vtable 0x0200510c, vptr at this+0x4
// own secondary vtables (multiple inheritance): this+0x44 -> 0x020050ec, this+0x48 -> 0x02000148
// ctor 0x0804bd34
// Create 0x0804bcf4
class SideScrollingTrap : public SideScrollingCreature {
 public:
    static const char* const kTypeName;  // 0x0806db8c -> "SideScrollingTrap"
    static TypeId GetTypeId();  // 0x0804bda8
    SideScrollingTrap();  // 0x0804bd34 (real parameters not yet recovered)
    static Entity* Create();  // 0x0804bcf4
    ~SideScrollingTrap() override;  // slot 2: 0x08069efc
    void vf03() override;  // slot 3: 0x080031cc
    void vf09() override;  // slot 9: 0x08003258
    void vf0C() override;  // slot 12: 0x0804bda4
    const char* GetClassName() const override;  // slot 13: 0x0804bd98
    void* Cast(TypeId id) override;  // slot 14: 0x0804bcd4
    void vf18() override;  // slot 24: 0x08002570
    void vf19() override;  // slot 25: 0x080030f8
    void vf28() override;  // slot 40: 0x08003244
    void vf29() override;  // slot 41: 0x08003240
};

// --------------------------------------------------------------------------
// factory name "Spawner", entry 0x0806a948
// sizeof = 0x88 (factory allocation)
// vtable 0x02002aa8, vptr at this+0x4
// ctor 0x08024ad4; dtor 0x08069c40
// Create 0x08024bc4
// Entity constructor inlined into ctor
class Spawner : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806c3f0 -> "Spawner"
    static TypeId GetTypeId();  // 0x080251dc
    Spawner();  // 0x08024ad4 (real parameters not yet recovered)
    static Entity* Create();  // 0x08024bc4
    ~Spawner() override;  // slot 2: 0x08069c40
    void vf03() override;  // slot 3: 0x08024c84
    void vf09() override;  // slot 9: 0x080251c8
    void vf0C() override;  // slot 12: 0x080251d8
    const char* GetClassName() const override;  // slot 13: 0x080251cc
    void* Cast(TypeId id) override;  // slot 14: 0x08024ab4
    void vf17() override;  // slot 23: 0x08024c04
    void vf19() override;  // slot 25: 0x08024ce8
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   InitialSpawnDelayState         enter 0x08024e88  exit 0x080250b4  update 0x08024e8c
    //   SpawningState                  enter 0x080250b8  exit 0x08025158  update 0x080250c0
};

// --------------------------------------------------------------------------
// factory name "UI_StructureEvent", entry 0x0806a878
// sizeof = 0x34 (factory allocation)
// vtable 0x020010c8, vptr at this+0x4
// ctor 0x08018b2c; dtor 0x08018b94
// Create 0x08018b10
// Entity constructor inlined into ctor
class StructureEvent : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806bae8 -> "StructureEvent"
    static TypeId GetTypeId();  // 0x0801a4c8
    StructureEvent();  // 0x08018b2c (real parameters not yet recovered)
    static Entity* Create();  // 0x08018b10
    ~StructureEvent() override;  // slot 2: 0x08018b94
    void vf03() override;  // slot 3: 0x0801a4b4
    void vf0C() override;  // slot 12: 0x0801a4c4
    const char* GetClassName() const override;  // slot 13: 0x0801a4b8
    void* Cast(TypeId id) override;  // slot 14: 0x08018af0
    void vf19() override;  // slot 25: 0x08018bc0
};

// --------------------------------------------------------------------------
// factory name "Toggle", entry 0x0806a978
// sizeof = 0x34 (factory allocation)
// vtable 0x02002670, vptr at this+0x4
// ctor 0x080245bc; dtor 0x08069be8
// Create 0x080245a0
// no type ID of its own: inherits Entity's Cast/GetClassName
// Entity constructor inlined into ctor
class Toggle : public Entity {
 public:
    Toggle();  // 0x080245bc (real parameters not yet recovered)
    static Entity* Create();  // 0x080245a0
    ~Toggle() override;  // slot 2: 0x08069be8
    void vf03() override;  // slot 3: 0x080246bc
    void vf19() override;  // slot 25: 0x0802462c
};

// --------------------------------------------------------------------------
// factory name "TransformPlayerAction", entry 0x0806a9d8
// sizeof = 0x30 (factory allocation)
// vtable 0x020008a4, vptr at this+0x4
// ctor 0x0800d348; dtor 0x0800d3a4
// Create 0x0800d32c
// no type ID of its own: inherits Entity's Cast/GetClassName
// Entity constructor inlined into ctor
class TransformPlayerAction : public Entity {
 public:
    TransformPlayerAction();  // 0x0800d348 (real parameters not yet recovered)
    static Entity* Create();  // 0x0800d32c
    ~TransformPlayerAction() override;  // slot 2: 0x0800d3a4
    void vf03() override;  // slot 3: 0x0800d3f8
    void vf19() override;  // slot 25: 0x0800d3d0
};

// --------------------------------------------------------------------------
// vtable 0x02001440, vptr at this+0x4
// ctor 0x0801b4b4; dtor 0x0801b504
// Entity constructor inlined into ctor
class UIObject : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806bc6c -> "UIObject"
    static TypeId GetTypeId();  // 0x0801b550
    UIObject();  // 0x0801b4b4 (real parameters not yet recovered)
    ~UIObject() override;  // slot 2: 0x0801b504
    void vf0C() override;  // slot 12: 0x0801b54c
    const char* GetClassName() const override;  // slot 13: 0x0801b540
    void* Cast(TypeId id) override;  // slot 14: 0x0801b494
    virtual void vf1A();  // slot 26: 0x0801b53c
};

// --------------------------------------------------------------------------
// factory name "UI_Button", entry 0x0806a868
// sizeof = 0x6c (factory allocation)
// vtable 0x020011a0, vptr at this+0x4
// ctor 0x0801a50c; dtor 0x0801a5e8
// Create 0x0801a4f0
class UIButton : public UIObject {
 public:
    static const char* const kTypeName;  // 0x0806bb18 -> "UIButton"
    static TypeId GetTypeId();  // 0x0801b34c
    UIButton();  // 0x0801a50c (real parameters not yet recovered)
    static Entity* Create();  // 0x0801a4f0
    ~UIButton() override;  // slot 2: 0x0801a5e8
    void vf03() override;  // slot 3: 0x0801a628
    void vf09() override;  // slot 9: 0x0801b338
    void vf0C() override;  // slot 12: 0x0801b348
    const char* GetClassName() const override;  // slot 13: 0x0801b33c
    void* Cast(TypeId id) override;  // slot 14: 0x0801a4d0
    void vf19() override;  // slot 25: 0x0801a748
    void vf1A() override;  // slot 26: 0x0801b2f4
    virtual void vf1B();  // slot 27: 0x0801a9e8
    virtual void vf1C();  // slot 28: 0x0801aa14
    virtual void vf1D();  // slot 29: 0x0801aca0
    virtual void vf1E();  // slot 30: 0x0801aca8
    virtual void vf1F();  // slot 31: 0x0801acd4
    virtual void vf20();  // slot 32: 0x0801ae1c
    virtual void vf21();  // slot 33: 0x0801ae20
    virtual void vf22();  // slot 34: 0x0801ae54
    virtual void vf23();  // slot 35: 0x0801afa0
    virtual void vf24();  // slot 36: 0x0801afa4
    virtual void vf25();  // slot 37: 0x0801afd8
    virtual void vf26();  // slot 38: 0x0801b124
    virtual void vf27();  // slot 39: 0x0801b128
    virtual void vf28();  // slot 40: 0x0801b164
    virtual void vf29();  // slot 41: 0x0801b2b0
    virtual void vf2A();  // slot 42: 0x0801b2f8
    virtual void vf2B();  // slot 43: 0x0801b304
    virtual void vf2C();  // slot 44: 0x0801b2cc
    virtual void vf2D();  // slot 45: 0x0801b2e0
    virtual void vf2E();  // slot 46: 0x0801a814
    virtual void vf2F();  // slot 47: 0x0801a824
    virtual void vf30();  // slot 48: 0x0801a834
    virtual void vf31();  // slot 49: 0x0801a844
    virtual void vf32();  // slot 50: 0x0801a854
    virtual void vf33();  // slot 51: 0x0801a864
    virtual void vf34();  // slot 52: 0x0801a870
    virtual void vf35();  // slot 53: 0x0801a880
    virtual void vf36();  // slot 54: 0x0801a890
    virtual void vf37();  // slot 55: 0x0801a8a0
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   CantCallVirtualFnInCtorState   enter 0x0801b334  exit 0x0801b330  update 0x0801a8b0
};

// --------------------------------------------------------------------------
// factory name "UI_KeypadObserver", entry 0x0806a8b8
// sizeof = 0x30 (factory allocation)
// vtable 0x02001368, vptr at this+0x4
// ctor 0x0801b390; dtor 0x0801b3dc
// Create 0x0801b374
// Entity constructor inlined into ctor
class UIKeypadObserver : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806bc3c -> "UIKeypadObserver"
    static TypeId GetTypeId();  // 0x0801b48c
    UIKeypadObserver();  // 0x0801b390 (real parameters not yet recovered)
    static Entity* Create();  // 0x0801b374
    ~UIKeypadObserver() override;  // slot 2: 0x0801b3dc
    void vf03() override;  // slot 3: 0x0801b408
    void vf0C() override;  // slot 12: 0x0801b488
    const char* GetClassName() const override;  // slot 13: 0x0801b47c
    void* Cast(TypeId id) override;  // slot 14: 0x0801b354
};

// --------------------------------------------------------------------------
// factory name "UI_LayerScroll", entry 0x0806a898
// sizeof = 0x38 (factory allocation)
// vtable 0x02002c64, vptr at this+0x4
// ctor 0x08025658; dtor 0x08069c6c
// Create 0x08025638
class UILayerScroll : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806c4c8 -> "UILayerScroll"
    static TypeId GetTypeId();  // 0x080259e0
    UILayerScroll();  // 0x08025658 (real parameters not yet recovered)
    static Entity* Create();  // 0x08025638
    ~UILayerScroll() override;  // slot 2: 0x08069c6c
    void vf03() override;  // slot 3: 0x08025724
    void vf0C() override;  // slot 12: 0x080259dc
    const char* GetClassName() const override;  // slot 13: 0x080259d0
    void* Cast(TypeId id) override;  // slot 14: 0x080255e4
    void vf18() override;  // slot 24: 0x08025604
    void vf19() override;  // slot 25: 0x080256c0
};

// --------------------------------------------------------------------------
// factory name "UI_MapSteppingStone", entry 0x0806a888
// sizeof = 0x70 (factory allocation)
// vtable 0x02000e20, vptr at this+0x4
// ctor 0x080163ac; dtor 0x080164a8
// Create 0x08016390
// Entity constructor inlined into ctor
class UIMapSteppingStone : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806b890 -> "UIMapSteppingStone"
    static TypeId GetTypeId();  // 0x080179f8
    UIMapSteppingStone();  // 0x080163ac (real parameters not yet recovered)
    static Entity* Create();  // 0x08016390
    ~UIMapSteppingStone() override;  // slot 2: 0x080164a8
    void vf03() override;  // slot 3: 0x08016cd0
    void vf09() override;  // slot 9: 0x080179e4
    void vf0C() override;  // slot 12: 0x080179f4
    const char* GetClassName() const override;  // slot 13: 0x080179e8
    void* Cast(TypeId id) override;  // slot 14: 0x08016370
    void vf19() override;  // slot 25: 0x08017154
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   StartupState                   enter 0x08017754  exit 0x08017764  update 0x08017758
    //   ActiveState                    enter 0x08017954  exit 0x080179d8  update 0x0801798c
    //   InactiveState                  enter 0x08017768  exit 0x0801779c  update 0x08017798
    //   AppearingState                 enter 0x080177a0  exit 0x08017920  update 0x080177dc
};

// --------------------------------------------------------------------------
// factory name "UI_PasswordCharacter", entry 0x0806a8c8
// sizeof = 0x6c (factory allocation)
// vtable 0x02000ef8, vptr at this+0x4
// ctor 0x08017a3c; dtor 0x08017b68
// Create 0x08017a20
// Entity constructor inlined into ctor
class UIPasswordCharacter : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806b964 -> "UIPasswordCharacter"
    static TypeId GetTypeId();  // 0x0801874c
    UIPasswordCharacter();  // 0x08017a3c (real parameters not yet recovered)
    static Entity* Create();  // 0x08017a20
    ~UIPasswordCharacter() override;  // slot 2: 0x08017b68
    void vf03() override;  // slot 3: 0x08017bb8
    void vf09() override;  // slot 9: 0x08018738
    void vf0C() override;  // slot 12: 0x08018748
    const char* GetClassName() const override;  // slot 13: 0x0801873c
    void* Cast(TypeId id) override;  // slot 14: 0x08017a00
    void vf19() override;  // slot 25: 0x08017c1c
    virtual void vf1A();  // slot 26: 0x08018560
    virtual void vf1B();  // slot 27: 0x08018664
    virtual void vf1C();  // slot 28: 0x08018684
    virtual void vf1D();  // slot 29: 0x080186b8
    // State machine states (Enter, Exit, Update are pointer-to-member handlers):
    //   InactiveState                  enter 0x08018044  exit 0x08018070  update 0x0801806c
    //   ActiveState                    enter 0x08018074  exit 0x080183dc  update 0x080180b8
    //   CompleteState                  enter 0x0801851c  exit 0x0801855c  update 0x08018558
    //   CancelState                    enter 0x080183e0  exit 0x08018514  update 0x080183e4
};

// --------------------------------------------------------------------------
// factory name "UI_PasswordWatcher", entry 0x0806a8d8
// sizeof = 0x30 (factory allocation)
// vtable 0x02000ff0, vptr at this+0x4
// ctor 0x08018790; dtor 0x080187fc
// Create 0x08018774
// Entity constructor inlined into ctor
class UIPasswordWatcher : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806ba34 -> "UIPasswordWatcher"
    static TypeId GetTypeId();  // 0x08018ae8
    UIPasswordWatcher();  // 0x08018790 (real parameters not yet recovered)
    static Entity* Create();  // 0x08018774
    ~UIPasswordWatcher() override;  // slot 2: 0x080187fc
    void vf03() override;  // slot 3: 0x08018834
    void vf0C() override;  // slot 12: 0x08018ae4
    const char* GetClassName() const override;  // slot 13: 0x08018ad8
    void* Cast(TypeId id) override;  // slot 14: 0x08018754
    void vf19() override;  // slot 25: 0x0801884c
};

// --------------------------------------------------------------------------
// factory name "Waypoint", entry 0x0806a848
// sizeof = 0x34 (factory allocation)
// vtable 0x02002d3c, vptr at this+0x4
// ctor 0x08025a08; dtor 0x08069ccc
// Create 0x08025a40
// Entity constructor inlined into ctor
class Waypoint : public Entity {
 public:
    static const char* const kTypeName;  // 0x0806c4dc -> "Waypoint"
    static TypeId GetTypeId();  // 0x08025b98
    Waypoint();  // 0x08025a08 (real parameters not yet recovered)
    static Entity* Create();  // 0x08025a40
    ~Waypoint() override;  // slot 2: 0x08069ccc
    void vf03() override;  // slot 3: 0x08025a80
    void vf0C() override;  // slot 12: 0x08025b94
    const char* GetClassName() const override;  // slot 13: 0x08025b88
    void* Cast(TypeId id) override;  // slot 14: 0x080259e8
    void vf17() override;  // slot 23: 0x08025aac
    void vf19() override;  // slot 25: 0x08025a84
};

}  // namespace game
