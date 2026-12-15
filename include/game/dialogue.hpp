// Dialogue: PlacedSpeechBubble runs up to 20 lines of text in a box while the
// world is paused; CutsceneManager adds the speakers' portraits and an arrow.
// Hand-converted from the ROM; see src/game/dialogue.cpp.
#pragma once
#include "game/engine.hpp"
#include "game/sprite.hpp"

namespace game {

// Free background tiles borrowed from whatever the enabled layers leave unused
// (0x14 bytes; 0x0800ef78..0x0800f4aa; see src/game/text_box.cpp).
class VramTiles {
 public:
    VramTiles() = default;                                   // 0x0800ef78
    ~VramTiles() { if (tiles_) TrackedFree(tiles_); }        // 0x0800ef88
    // 0x0800f010: find count free tiles inside two neighbouring character
    // blocks (and, if wanted, a free 2 KiB screen block, searched from 31 down).
    void Allocate(s32 count, bool wantScreen);
    s32 count() const { return count_; }                     // 0x0800efac
    u16 tile(s32 i) const { return tiles_[i]; }              // 0x0800efb0
    s32 screenBlock() const { return screenBlock_; }         // 0x0800efbc
    s32 charBlock() const { return charBlock_; }             // 0x0800efc0

 private:
    void Reserve(s32 capacity);                              // 0x0800efc4
    void Push(u16 tile) { tiles_[count_++] = tile; }         // 0x0800eff0
    void SetScreenBlock(s32 b) { screenBlock_ = b; }         // 0x0800f008
    void SetCharBlock(s32 b) { charBlock_ = b; }             // 0x0800f00c

    u16* tiles_ = nullptr;   // +0x00 tile numbers from the character block
    s32 count_ = 0;          // +0x04
    s32 capacity_ = 0;       // +0x08
    s32 screenBlock_ = -1;   // +0x0c
    s32 charBlock_ = -1;     // +0x10
};

// The text box (0x1c bytes; 0x0800e600..0x0800ed9c; see src/game/text_box.cpp).
// It draws on background 3 with borrowed tiles, which it saves and puts back.
class TextBox {
 public:
    TextBox(u8 noIcon, u8 unknown09);  // 0x0800e600
    ~TextBox();                        // 0x0800e614
    // 0x0800e68c: draw a frame (font frameFont; none for speaker 9) and the
    // text in it; returns how many characters fitted (stopping below the box).
    // placement: 0-2 at the top, 3-5 centred, 6-8 at the bottom. The height
    // given is replaced by 48.
    u32 Show(const char* text, u8 speaker, u8 placement, s32 width, s32 height,
             u32 frameFont, u32 iconSheet);
    void Clear();                      // 0x0800ec6c

 private:
    struct Box { s32 y, x, width, height; };
    struct TextArea { s32 top, left, right, bottom; };
    struct SavedTile { u32* address; u32 data[8]; };

    static s32 BoxX(u8, s32) { return 0; }   // 0x0800ed9c
    static s32 BoxY(u8 placement, s32 height);  // 0x0800eda0
    // 0x0800ee44: place the box and the text inside it (after the speaker icon).
    void Layout(u8 speaker, u8 placement, Box* box, TextArea* text);
    void BorrowTiles(const Box& box);  // 0x0800e784
    const u16* IconPalette() const;    // 0x0800edfc

    s32 savedCount_ = 0;             // +0x00
    SavedTile* saved_ = nullptr;     // +0x04
    u8 shown_ = 0;                   // +0x08
    u8 unknown09_;                   // +0x09
    Sprite* icon_ = nullptr;         // +0x0c
    u16* savedPalette_ = nullptr;    // +0x10 colours 1-15 of palette 0
    u32 iconSheet_ = 0;              // +0x14 sprite resource whose palette the text uses
    u8 noIcon_;                      // +0x18
};

// One line: who speaks and the text id (or, for speaker 1, a portrait pose).
struct SpeechLine {
    u32 speaker;
    u32 text;
};

struct PlacedSpeechBubbleDef : PlacedObjectDef {
    u8  boxHeight;          // +0x14 (TextBox::Show uses 48 whatever this is)
    u8  boxWidth;           // +0x15 pixels
    u8  pad16[6];
    u8  style;              // +0x1c text box style; CutsceneManager: show portraits
    u8  pad1d[3];
    TargetList onDone;      // +0x20 kMsgTrigger when the dialogue ends
    u8  pad28[4];
    SpeechLine lines[20];   // +0x2c
    char debugText[0xff];   // +0xcc used instead when useTextTable is 0
    u8  useTextTable;       // +0x1cb
};

// PlacedSpeechBubble (0x08021de0..0x0802332c, 0x88 bytes; factory "SpeechBubble").
// Any message starts it (only while idle). Then it pauses the world, shows
// each line (text with '|' is split over several boxes, and a box that
// overflows continues in the next one) and waits for A. Start skips the rest.
// When done it lets the keypad listeners see the keys again, sends onDone and
// removes itself. Speakers with special meaning: 1 waits without text, 9
// moves on by itself after two seconds; line text 0xbb ends the list.
class PlacedSpeechBubble : public Entity {
 public:
    GAME_PLACED_CLASS(PlacedSpeechBubble)
    static Entity* Create(u32 x, u32 y, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x08021e0c
    PlacedSpeechBubble(Fixed x, Fixed y, u16 type, const PlacedObjectDef* def);         // 0x08021e44
    ~PlacedSpeechBubble() override;                                                     // 0x08021f20
    void Update() override { sm_.Update(this); }                                        // 0x08021f54
    const char* GetStateName() const override { return sm_.name(); }                    // 0x08023318
    void HandleMessage(Entity* sender, u32 msg) override;                               // 0x08021fb8

    virtual void ShowLine();                 // slot 26 0x080225ec
    virtual void HideArrow() {}              // slot 27 0x08023314
    virtual void ShowArrow(u8 speaker) { (void)speaker; }  // slot 28 0x08023310

    static constexpr u32 kNoText = 0xbb;

 protected:
    const PlacedSpeechBubbleDef* def() const { return def_; }
    u32 lineIndex() const { return line_; }
    void set_lineIndex(u32 i) { line_ = i; }
    u8 Speaker() const {                     // 0x080229e4: 0 past the end
        return line_ < 20 ? u8(def_->lines[line_].speaker) : 0;
    }
    u32 TextId() const {                     // 0x080228a8: kNoText past the end
        return line_ < 20 ? def_->lines[line_].text : kNoText;
    }

 private:
    const char* LineText() const;            // 0x080229ac
    u8 BoxPlacement() const;                   // 0x0802279c
    void WaitForInput();                     // 0x08023154
    void Finish();                           // 0x08022ae4
    static s32 FindChar(const char* s, char c) {  // 0x08022778: -1 if not found
        for (s32 i = 0; s[i] != '\0'; ++i) if (s[i] == c) return i;
        return -1;
    }

    void IdleState_Enter() {}                // 0x08022258
    void IdleState_Update() {}               // 0x0802225c
    void IdleState_Exit() {}                 // 0x08022260
    void DebugSpeechState_Enter();           // 0x08022264
    void DebugSpeechState_Update();          // 0x0802228c
    void DebugSpeechState_Exit();            // 0x080223d4
    void SpeakingState_Enter();              // 0x08022400
    void SpeakingState_Update();             // 0x08022438
    void SpeakingState_Exit();               // 0x080225b0

    using SM = StateMachine<PlacedSpeechBubble>;
    static const SM::State kIdleState, kDebugSpeechState, kSpeakingState;

    SM sm_;                                  // +0x2c
    TextBox textBox_;                        // +0x60
    const PlacedSpeechBubbleDef* def_;       // +0x7c
    u32 line_ = 0;                           // +0x80
    bool skipped_ = false;                   // +0x84 Start was pressed (or the save says skip)
    u8  pad85_;
    u16 unused86_ = 0;                       // +0x86 set to 240 per box, never read
};

// A speaker portrait that slides in from the side (0x18 bytes;
// 0x0800decc..0x0800e114; see src/game/portrait.cpp). Portraits left of
// x = 160 come in from the left, the others from the right, 5 pixels a frame.
class Portrait {
 public:
    // 0x0800decc: frameSprite -1 for none.
    Portrait(Fixed x, Fixed y, u8 speaker, u32 resource, s32 frameSprite, bool slides);
    ~Portrait();                                  // 0x0800df2c
    bool Slide();                                 // 0x0800df7c: one step; true once in place
    void SetSpeaker(u32 resource, u8 speaker);    // 0x0800e04c
    void SetPose(u8 animation);                   // 0x0800e104
    void Talk();                                  // 0x0800e0dc: animation 1
    void Idle();                                  // 0x0800e0f0: animation 0
    u8 speaker() const { return speaker_; }
    void SlideOut() { leaving_ = true; }

 private:
    void ReleaseSprite();
    bool OnLeft() const { return x_ < 0xa000; }

    Sprite* sprite_ = nullptr;  // +0x00
    Sprite* frame_ = nullptr;   // +0x04
    u32 resource_ = 0;          // +0x08
    Fixed x_, y_;          // +0x0c
    bool slides_;          // +0x14
    bool leaving_;         // +0x15
    u8 speaker_;           // +0x16
};
extern const u32 kPortraitResources[];  // 0x0806c0d4, by speaker

// CutsceneManager (0x08020cb0..0x0802133c, 0x98 bytes; factory
// "CutsceneManager"): a speech bubble that starts at once and, when the def's
// style is set, shows the first left and right speakers as portraits that
// slide out and in when the speaker changes. Speakers 2, 3, 5 and 11 stand on
// the right. Speaker 10 / 11 lines only change the left / right portrait;
// speaker 1 lines set the left portrait's pose (text 11, 12, 13 -> 2, 3, 4).
class CutsceneManager : public PlacedSpeechBubble {
 public:
    static Entity* Create(u32 x, u32 y, u32, u32, u16 type, const PlacedObjectDef* def);  // 0x08020cb0
    CutsceneManager(Fixed x, Fixed y, u16 type, const PlacedObjectDef* def);            // 0x08020ce8
    ~CutsceneManager() override;                                                        // 0x08020e98
    void Update() override;                                                             // 0x08020f04
    void HandleMessage(Entity* sender, u32 msg) override;                               // 0x08020f30
    void ShowLine() override;                                                           // 0x08020f68
    void HideArrow() override { arrow_->SetHidden(true); }                              // 0x0802133c
    void ShowArrow(u8 speaker) override;                                                // 0x080212a8

 private:
    static u8 SideOf(u8 speaker) {  // 0x08021254: 1 right, 0 left
        return speaker == 2 || speaker == 3 || speaker == 5 || speaker == 11;
    }
    void SlideUntilDone();

    const PlacedSpeechBubbleDef* def2_;  // +0x88 (the same def)
    Portrait* left_ = nullptr;           // +0x8c
    Portrait* right_ = nullptr;          // +0x90
    Sprite* arrow_ = nullptr;            // +0x94
};

}  // namespace game
