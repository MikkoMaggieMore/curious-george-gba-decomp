// KeyComboWatcher (0x080537b4..0x08053b9a): watches the keypad for button
// combinations (the title screen's cheat codes) and tells its listeners
// which one was entered. Hand-converted from the ROM.
#include "game/engine.hpp"
#include "system/heap.hpp"

namespace game {

// 0x080537b4: priority 0x80; room for 16 combinations from the heap.
KeyComboWatcher::KeyComboWatcher(void* keySource) : EngineListObject(0x80) {  // 0x080537b4
    listeners_.lock = 0;
    InitList(&listeners_);
    source_ = static_cast<KeyComboSource*>(keySource);
    combos_ = static_cast<Combo*>(heap::Alloc(kMaxCombos * sizeof(Combo)));
}

// 0x080537ec
KeyComboWatcher::~KeyComboWatcher() {  // 0x080537ec
    if (combos_) heap::Free(combos_);
    DestroyList(&listeners_);
}

// 0x08053828 (the ROM does not check for a 17th combination).
u32 KeyComboWatcher::Add(const u16* combo, u16 timeout) {
    Combo* c = &combos_[count_++];
    u32 length = 0;
    while (combo[1 + length] != 0xffff) ++length;
    c->hold = combo[0];
    c->steps = combo + 1;
    c->length = length;
    c->timeout = timeout;
    c->timer = 0;
    c->progress = 0;
    return count_ - 1;
}

// 0x08053b7c: one more step matched; true when the combination is complete.
bool KeyComboWatcher::Advance(Combo* c, u16 key) {
    c->lastKey = key;
    ++c->progress;
    c->timer = 0;
    return c->progress == c->length;
}

// 0x0805397c
void KeyComboWatcher::Notify(u32 id) {
    listeners_.ForEach([this, id](void* l) { static_cast<KeyComboListener*>(l)->OnCombo(this, id); });
}

// 0x0805387c. When a key is pressed, each combination whose hold key (if
// any) is down checks its next step; a wrong key starts it over. Note that
// a match narrows the pressed keys the later combinations see to the keys
// that matched. Then the time-outs run.
void KeyComboWatcher::Update() {  // 0x0805387c
    u16 pressed = source_->pressed;
    const u16 held = source_->held;
    if (pressed) {
        for (u32 i = 0; i < count_; ++i) {
            Combo* c = &combos_[i];
            if (c->hold && !(held & c->hold)) continue;
            const u16 step = c->steps[c->progress];
            bool complete = false;
            if (step == kRepeat && pressed == c->lastKey) {
                complete = Advance(c, pressed);
            } else if ((step & kAnyOf) && (pressed & step)) {
                pressed &= step;
                complete = Advance(c, pressed);
            } else if (pressed == step) {
                complete = Advance(c, pressed);
            } else {
                c->progress = 0;
            }
            if (complete) {
                c->progress = 0;
                c->timer = 0;
                Notify(i);
            }
        }
    }
    for (u32 i = 0; i < count_; ++i) {
        Combo* c = &combos_[i];
        if (c->progress && c->timeout && ++c->timer == c->timeout) {
            c->progress = 0;
            c->timer = 0;
        }
    }
}

}  // namespace game
