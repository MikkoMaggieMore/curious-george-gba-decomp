// PlacedSpeechBubble and CutsceneManager: hand-converted from the machine C++
// in src/decomp/game/PlacedSpeechBubble.cpp and CutsceneManager.cpp.
#include "game/dialogue.hpp"
#include "game/display.hpp"
#include "game/placed_timer.hpp"
#include "game/sound.hpp"
#include "game/world.hpp"

namespace game {

// ------------------------------------------------------------ PlacedSpeechBubble

const char* const PlacedSpeechBubble::kTypeName = "PlacedSpeechBubble";

const PlacedSpeechBubble::SM::State PlacedSpeechBubble::kIdleState = {
    &PlacedSpeechBubble::IdleState_Enter, &PlacedSpeechBubble::IdleState_Update,
    &PlacedSpeechBubble::IdleState_Exit, "IdleState"};
const PlacedSpeechBubble::SM::State PlacedSpeechBubble::kDebugSpeechState = {
    &PlacedSpeechBubble::DebugSpeechState_Enter, &PlacedSpeechBubble::DebugSpeechState_Update,
    &PlacedSpeechBubble::DebugSpeechState_Exit, "DebugSpeechState"};
const PlacedSpeechBubble::SM::State PlacedSpeechBubble::kSpeakingState = {
    &PlacedSpeechBubble::SpeakingState_Enter, &PlacedSpeechBubble::SpeakingState_Update,
    &PlacedSpeechBubble::SpeakingState_Exit, "SpeakingState"};

Entity* PlacedSpeechBubble::Create(u32 x, u32 y, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<PlacedSpeechBubble, 0x88>())) PlacedSpeechBubble(Fixed(x), Fixed(y), type, def);
}

PlacedSpeechBubble::PlacedSpeechBubble(Fixed x, Fixed y, u16 type, const PlacedObjectDef* def)
    : Entity(type, x, y, 0x20),
      textBox_(static_cast<const PlacedSpeechBubbleDef*>(def)->style, 0),
      def_(static_cast<const PlacedSpeechBubbleDef*>(def)) {
    if (Save()->skipSpeech()) skipped_ = true;
    flags_ |= kFlagActive;
    sm_.Start(this, kIdleState);
}

PlacedSpeechBubble::~PlacedSpeechBubble() = default;  // ~TextBox runs (0x0800e614)

void PlacedSpeechBubble::HandleMessage(Entity*, u32) {
    if (!sm_.Is(kIdleState)) return;
    if (!def_->useTextTable) sm_.Change(this, kDebugSpeechState);
    else if (!skipped_) sm_.Change(this, kSpeakingState);
    else Finish();
}

// 0x080229ac: the level's own text, or the line's string from the text table.
const char* PlacedSpeechBubble::LineText() const {
    if (!def_->useTextTable) return def_->debugText;
    return reinterpret_cast<const char*>(GetText(TextId()));
}

// 0x0802279c: where the text box goes for a speaker (TextBox::Show placement:
// 0-2 top, 3-5 centred, 6-8 bottom); a portrait style moves some.
u8 PlacedSpeechBubble::BoxPlacement() const {
    const bool styled = def_->style != 0;
    switch (Speaker()) {
        case 0: case 7: return 7;
        case 1:         return styled ? 2 : 1;
        case 6: case 9: case 12: return 4;
        case 8:         return 1;
        default:        return styled ? 0 : 7;  // 2-5, 10, 11 and over 12
    }
}

// Pauses the world but keeps this object running.
void PlacedSpeechBubble::DebugSpeechState_Enter() {
    PauseAllObjects();
    Resume();
}

void PlacedSpeechBubble::DebugSpeechState_Update() {
    line_ = 0;
    ShowLine();
    sm_.Change(this, kIdleState);
}

void PlacedSpeechBubble::DebugSpeechState_Exit() {
    Pause();
    ResumeAllObjects();
    Finish();
}

void PlacedSpeechBubble::SpeakingState_Enter() {
    gScreenFader->PauseFades();
    PauseAllObjects();
    Resume();
    PauseSound();  // 0x08065204 (inferred)
}

void PlacedSpeechBubble::SpeakingState_Update() {
    for (line_ = 0; line_ < 20; ++line_) {
        if (TextId() != kNoText) ShowLine();
        if (skipped_) break;
    }
    sm_.Change(this, kIdleState);
}

void PlacedSpeechBubble::SpeakingState_Exit() {
    ResumeSound();  // 0x08065228 (inferred)
    Pause();
    ResumeAllObjects();
    gScreenFader->ResumeFades();
    Finish();
}

// Shows the current line, box by box, waiting for A after each.
void PlacedSpeechBubble::ShowLine() {
    if (Speaker() == 1) {
        WaitForInput();
        return;
    }
    const char* text = LineText();
    u32 pos = 0;
    bool done = false;
    if (text[0] == '\0') return;
    char buf[256];
    do {
        bool last = false;
        const char* chunk = text + pos;
        s32 n = FindChar(chunk, '|');
        if (n < 0) {
            last = true;
        } else if (n == 0) {
            ++pos;
            chunk = nullptr;
        } else {
            MemCopy(buf, chunk, u32(n));
            buf[n] = '\0';
            chunk = buf;
            pos += u32(n) + 1;
        }
        if (chunk) {
            WaitForVBlank();
            ShowArrow(Speaker());
            u32 left = textBox_.Show(chunk, Speaker(), BoxPlacement(), def_->boxWidth, def_->boxHeight, 6, 0x58);
            if (last) {
                if (left == 0) done = true;
                else pos += left;  // the rest goes in the next box
            }
            unused86_ = 0xf0;
            WaitForInput();
            textBox_.Clear();
            HideArrow();
            DrawSprites();
            RunTasks();
            if (skipped_) return;
        }
    } while (!done && text[pos] != '\0');
}

// 0x08023154: runs frames until A is pressed (speaker 9: until two seconds
// have passed). Start skips the dialogue.
void PlacedSpeechBubble::WaitForInput() {
    ClockTime wait;
    wait.SetFrames(2 * 60);  // built as 0:02:00 and normalised
    bool done = false;
    do {
        DrawSprites();
        RunTasks();
        if (Speaker() == 9) RefreshDisplay();
        WaitForVBlank();
        gKeypad->Poll();
        const u16 keys = gKeypad->local.pressed;
        if (keys & 0x08) {  // Start
            skipped_ = true;
            return;
        }
        wait.Tick();
        done = Speaker() == 9 ? wait.TotalFrames() == 0 : AnyKey(keys, 0x01);
    } while (!done);
}

// 0x08022ae4: tells the keypad listeners about the keys without A, B, Select,
// Start, L and R (so the closing press does nothing else), ignores those keys
// until they are let go, sends onDone and removes the bubble.
void PlacedSpeechBubble::Finish() {
    constexpr u16 kKeep = 0xfcf0;
    Keypad* pad = gKeypad;
    u16 keys = pad->local.held & kKeep;
    pad->local.held = keys;
    pad->local.listeners.ForEach([&](void* l) { static_cast<KeypadListener*>(l)->OnHeld(&keys); });
    keys = pad->local.released & kKeep;
    pad->local.released = keys;
    pad->local.listeners.ForEach([&](void* l) { static_cast<KeypadListener*>(l)->OnReleased(&keys); });
    keys = pad->local.pressed & kKeep;
    pad->local.pressed = keys;
    pad->local.listeners.ForEach([&](void* l) { static_cast<KeypadListener*>(l)->OnPressed(&keys); });
    pad->ignored = 0x30f;  // the keys taken out above
    SendMessageToTargets(&def_->onDone, this, kMsgTrigger);
    Kill();
}

// --------------------------------------------------------------- CutsceneManager

Entity* CutsceneManager::Create(u32 x, u32 y, u32, u32, u16 type, const PlacedObjectDef* def) {
    return new (PoolAlloc(SizedFor<CutsceneManager, 0x98>())) CutsceneManager(Fixed(x), Fixed(y), type, def);
}

CutsceneManager::CutsceneManager(Fixed x, Fixed y, u16 type, const PlacedObjectDef* d)
    : PlacedSpeechBubble(x, y, type, d), def2_(static_cast<const PlacedSpeechBubbleDef*>(d)) {
    flags_ |= kFlagActive;
    HandleMessage(this, kMsgTrigger);  // starts speaking at once
    SetBlendMode(0);
    if (def2_->style) {
        // The first speaker on each side gets a portrait.
        bool haveLeft = false, haveRight = false;
        for (u32 i = 0; i < 20; ++i) {
            set_lineIndex(i);
            const u8 s = Speaker();
            if (s == 12) continue;
            const u8 side = SideOf(s);
            if (side == 0 && !haveLeft) {
                haveLeft = true;
                left_ = new Portrait(0x7800, 0xa000, s, kPortraitResources[s], -1, true);
            } else if (side == 1 && !haveRight) {
                haveRight = true;
                right_ = new Portrait(0xf000, 0xa000, s, kPortraitResources[s], -1, true);
            }
            if (haveLeft && haveRight) break;
        }
        DrawSprites();
        RunTasks();
    }
    set_lineIndex(0);
    arrow_ = Sprite::Create(0x5e);
    HideArrow();
}

CutsceneManager::~CutsceneManager() {
    delete left_;
    delete right_;
    if (arrow_) arrow_->Release();
    SetBlendMode(1);
}

void CutsceneManager::Update() {
    if (left_) left_->Slide();
    if (right_) right_->Slide();
    PlacedSpeechBubble::Update();
}

void CutsceneManager::HandleMessage(Entity* sender, u32 msg) {
    if (IsDestroyMessage(msg)) Destroy();
    PlacedSpeechBubble::HandleMessage(sender, msg);
}

// Runs frames until both portraits are in place. The ROM also steps a portrait
// that does not exist (reading through a null pointer); here that one counts
// as in place.
void CutsceneManager::SlideUntilDone() {
    bool leftDone, rightDone;
    do {
        DrawSprites();
        RunTasks();
        RefreshDisplay();
        WaitForVBlank();
        leftDone = !left_ || left_->Slide();
        rightDone = !right_ || right_->Slide();
    } while (!leftDone || !rightDone);
}

void CutsceneManager::ShowLine() {
    const u8 speaker = Speaker();
    // A new speaker on a side: the old portrait slides out first.
    bool slideOut = false;
    if (SideOf(speaker) == 0) {
        if (left_ && speaker != left_->speaker() && left_->speaker() != 10) {
            left_->SlideOut();
            slideOut = true;
        }
    } else if (right_ && speaker != right_->speaker() && right_->speaker() != 11) {
        right_->SlideOut();
        slideOut = true;
    }
    if (slideOut) SlideUntilDone();

    // Swap in the new speaker and slide it in.
    Portrait* side = SideOf(speaker) == 0 ? left_ : right_;
    if (side && speaker != side->speaker()) side->SetSpeaker(kPortraitResources[speaker], speaker);
    SlideUntilDone();

    if (left_) {
        if (speaker == left_->speaker()) {
            if (speaker == 1) {
                HideArrow();
                u8 pose = 0;
                switch (TextId()) {
                    case 11: pose = 2; break;
                    case 12: pose = 3; break;
                    case 13: pose = 4; break;
                }
                left_->SetPose(pose);
            } else {
                left_->Talk();
            }
        } else {
            left_->Idle();
        }
    }
    if (right_) {
        if (speaker == right_->speaker()) right_->Talk();
        else right_->Idle();
    }

    if ((speaker == 1 && TextId() == kNoText) || speaker == 10 || speaker == 11) return;
    PlacedSpeechBubble::ShowLine();
    if (left_) left_->Idle();
    if (right_) right_->Idle();
}

// 0x080212a8: the arrow points at the speaker: 104 px (flipped) for the left,
// 136 px for the right, at y 50.
void CutsceneManager::ShowArrow(u8 speaker) {
    const u8 side = SideOf(speaker);
    arrow_->SetHidden(false);
    arrow_->SetScreenY(0x32);
    if (side == 0) {
        arrow_->SetScreenX(0x68);
        arrow_->oam()->flags |= Sprite::kFlipped;
    } else if (side == 1) {
        arrow_->SetScreenX(0x88);
        arrow_->oam()->flags &= ~Sprite::kFlipped;
    }
}

}  // namespace game
