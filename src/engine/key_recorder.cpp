// The key recorder (0x0805feb0..0x08060a52): records the keys held into a
// run-length list and plays such a list back into the keypad (the attract
// mode's demos). Hand-converted from the ROM.
//
// A recording is the random seed, then {keys, frames} pairs ending with
// keys 0xffff. Recording stops after 0x708 frames (30 seconds).
#include "game/engine.hpp"
#include "game/world.hpp"
#include "system/heap.hpp"

extern "C" void* memset(void* p, int c, unsigned n);  // 0x0804f7fc

namespace game {

struct KeyRecorder {
    struct Step {
        u16 keys;
        u16 frames;
    };
    u16 frames;    // +0x00 in the current step
    u32 total;     // +0x04 frames recorded
    u32* data;     // +0x08 the recording: data[0] is the seed
    Step* step;    // +0x0c
};

namespace {
constexpr u32 kMaxFrames = 0x708;
constexpr u16 kEnd = 0xffff;
KeyRecorder::Step* FirstStep(u32* data) { return reinterpret_cast<KeyRecorder::Step*>(data + 1); }
}  // namespace

// 0x0805feb0 and 0x0805fecc (0x08060998 calls the latter).
KeyRecorder* NewKeyRecorder() {
    KeyRecorder* r = static_cast<KeyRecorder*>(heap::Alloc(sizeof(KeyRecorder)));
    memset(r, 0, sizeof(KeyRecorder));
    return r;
}
void DeleteKeyRecorder(KeyRecorder* r) { heap::Free(r); }

// 0x0805fed8: the game's random numbers start from the recorded seed, so
// the demo plays out the same way.
void StartPlayback(KeyRecorder* r, const void* recording) {
    r->data = static_cast<u32*>(const_cast<void*>(recording));
    r->step = FirstStep(r->data);
    r->frames = 0;
    const u32 seed = r->data[0];
    Random::Instance()->Seed(seed, seed);
}

// 0x0805ff00: one frame of playback into the keypad's local keys. True when
// the recording has ended (the keys are then left as they were).
bool PlaybackStep(KeyRecorder* r) {  // 0x0805ff00 (Ghidra splits its epilogue off as 0x08060982)
    KeyChannel& keys = gKeypad->local;
    KeyRecorder::Step* s = r->step;
    if (++r->frames < s->frames) {
        keys.SetPressed(0);
        keys.SetHeld(s->keys);
        return false;
    }
    r->step = ++s;
    if (s->keys == kEnd) return true;
    const u16 now = s->keys;
    const u16 old = keys.held;
    r->frames = 0;
    keys.SetPressed(u16(now & ~old));
    keys.SetReleased(u16(old & ~now));
    keys.SetHeld(now);
    return false;
}

// 0x080609a4: room for the seed and kMaxFrames steps.
void StartRecording(KeyRecorder* r) {
    r->data = static_cast<u32*>(heap::Alloc(4 + kMaxFrames * sizeof(KeyRecorder::Step)));
    r->step = nullptr;
    r->total = 0;
    // The seed is the generator's next number; the generator is not reseeded
    // with it, so a recording only plays back the same if the game did not
    // depend on the random numbers before it.
    r->data[0] = Random::Instance()->Next();
}

// 0x080609d4: one frame of recording; true when the recording is full.
bool RecordStep(KeyRecorder* r) {
    const u16 held = gKeypad->local.held;
    const u16 n = ++r->frames;
    ++r->total;
    if (!r->step) {
        r->step = FirstStep(r->data);
    } else {
        if (held == r->step->keys) return r->total >= kMaxFrames;
        r->step->frames = n;
        ++r->step;
    }
    r->step->keys = held;
    r->frames = 0;
    return r->total >= kMaxFrames;
}

// 0x08060a3c: close the last step and end the list.
const void* FinishRecording(KeyRecorder* r) {
    r->step->frames = ++r->frames;
    ++r->step;
    r->step->keys = kEnd;
    return r->data;
}

}  // namespace game
