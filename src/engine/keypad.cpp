// The keypad (0x08053b9c..0x0805b2dc, 0x08069f5c..0x0806a01a): the engine's
// input object. Each frame it fills its `local` channel with the keys held,
// newly pressed and released, from the buttons, a recording, or (in a
// link-cable game) from the keys both GBAs agreed on. Hand-converted from
// the ROM; the ROM inlines every handle-list walk, which is why SetMode is
// 15 KB and the link functions are 4-5 KB each.
#include "game/engine.hpp"
#include "game/world.hpp"
#include "gba/hardware.hpp"

namespace game {

// The link layer (src/engine/link.cpp).
struct LinkPacket;
LinkPacket* LinkAllocPacket();                 // 0x08051a78
void LinkFreePacket(LinkPacket* p);            // 0x08051ac4
bool LinkSend(LinkPacket* p, bool needAck);    // 0x08051afc
LinkPacket* LinkReceive();                     // 0x08051b74
u8   LinkPlayerId();                           // 0x08051a00
u8   LinkPacketSender(const LinkPacket* p);    // byte 9, bits 2-3
u8*  LinkPacketPayload(LinkPacket* p);         // +0x0c

// The recorder (src/engine/key_recorder.cpp).
KeyRecorder* NewKeyRecorder();                              // 0x0805feb0
void DeleteKeyRecorder(KeyRecorder* r);                     // 0x08060998
void StartPlayback(KeyRecorder* r, const void* recording);  // 0x0805fed8
bool PlaybackStep(KeyRecorder* r);                          // 0x0805ff00: true at the end
void StartRecording(KeyRecorder* r);                        // 0x080609a4
bool RecordStep(KeyRecorder* r);                            // 0x080609d4: true when full
const void* FinishRecording(KeyRecorder* r);                // 0x08060a3c

Keypad* gKeypad;  // 0x03002124

// ---------------------------------------------------------------- KeyChannel

void KeyChannel::Assign(u16 h, u16 p, u16 r) {
    held = h;
    pressed = p;
    released = r;
    listeners.ForEach([this](void* l) { static_cast<KeypadListener*>(l)->OnHeld(&held); });
    listeners.ForEach([this](void* l) { static_cast<KeypadListener*>(l)->OnPressed(&pressed); });
    listeners.ForEach([this](void* l) { static_cast<KeypadListener*>(l)->OnReleased(&released); });
}

void KeyChannel::SetHeld(u16 keys) {
    held = keys;
    listeners.ForEach([&keys](void* l) { static_cast<KeypadListener*>(l)->OnHeld(&keys); });
}
void KeyChannel::SetPressed(u16 keys) {
    pressed = keys;
    listeners.ForEach([&keys](void* l) { static_cast<KeypadListener*>(l)->OnPressed(&keys); });
}
void KeyChannel::SetReleased(u16 keys) {
    released = keys;
    listeners.ForEach([&keys](void* l) { static_cast<KeypadListener*>(l)->OnReleased(&keys); });
}

void KeyChannel::Advance(u16 newHeld) {
    const u16 old = held;
    SetHeld(newHeld);
    SetPressed(u16(newHeld & ~old));
    SetReleased(u16(old & ~newHeld));
}

// ---------------------------------------------------------------- Keypad

// 0x08058a64: made at start-up from the object pool.
void CreateKeypad() {  // 0x08058a64
    if (!gKeypad) gKeypad = new (PoolAlloc(sizeof(Keypad))) Keypad;  // 0x08052aa8
}

// 0x08058a88
void DestroyKeypad() {  // 0x08058a88
    if (!gKeypad) return;
    gKeypad->~Keypad();
    PoolFree(gKeypad);
    gKeypad = nullptr;
}

// 0x08058948
Keypad::Keypad() : EngineListObject(0x80) {  // 0x08058948
    linkListeners.lock = 0;
    InitList(&linkListeners);
    frame_ &= 0xf0;
    session_ &= ~3;
}

// 0x08069f5c (the channels are destroyed by their own destructors)
Keypad::~Keypad() { DestroyList(&linkListeners); }  // 0x08069f5c

// 0x08054014: read the buttons. Keys in `ignored` stay ignored until they
// are let go.
void Keypad::ReadButtons() {  // 0x08054014
    const u16 down = REG_KEYINPUT ^ 0x3ff;
    ignored &= down;
    local.Advance(u16(down & ~ignored));
}

// Set channels local and remote (count 2) or all four (count 4) to no keys.
void Keypad::ClearChannels(u32 count) {
    KeyChannel* channels[] = {&local, &remote_, &sent_, &saved_};
    for (u32 i = 0; i < count; ++i) channels[i]->Assign(0, 0, 0);
}

// 0x08053b9c
void Keypad::Update() {  // 0x08053b9c
    switch (mode) {
    case kLive:
        ReadButtons();
        break;
    case kLinked:
        UpdateLinked();
        break;
    case kPlayback:
        if (PlaybackStep(recorder)) {
            DemoListeners()->ForEach([](void* l) { static_cast<DemoListener*>(l)->OnPlaybackEnded(); });  // 0x0806183c
            SetMode(kLive);
        } else if ((REG_KEYINPUT ^ 0x3ff) & abortKeys_) {
            // A key stops the demo.
            DemoListeners()->ForEach([](void* l) { static_cast<DemoListener*>(l)->OnPlaybackEnded(); });
            SetMode(kLive);
        }
        break;
    case kRecording:
        ReadButtons();
        if (RecordStep(recorder)) SetMode(kLive);
        break;
    default:  // kOff, kLinkWaiting
        break;
    }
}

// 0x080546b0. The new mode is set up first, then the old one is closed.
// (Ghidra splits off 0x0805891c, the end of this function, and takes the
// literal 0xfffe at 0x08054a54 for a function.)
void Keypad::SetMode(u32 newMode) {  // 0x080546b0
    if (mode == newMode) return;
    if (mode == kLinkWaiting && newMode != kLinked) return;
    switch (newMode) {
    case kOff:
        ClearChannels(1);
        break;
    case kLinkWaiting:
    case kLive:
        ClearChannels(2);
        break;
    case kLinked:
        ClearChannels(4);
        linkStarted_ = 0;
        session_ = u8((session_ & ~3) | ((session_ & 3) < 2 ? (session_ & 3) + 1 : 0));
        break;
    case kPlayback:
        recorder = NewKeyRecorder();
        StartPlayback(recorder, recording);
        break;
    case kRecording:
        recorder = NewKeyRecorder();
        StartRecording(recorder);
        break;
    }
    switch (mode) {
    case kPlayback:
        DeleteKeyRecorder(recorder);
        recorder = nullptr;
        break;
    case kLinked:
        ClearChannels(2);
        break;
    case kRecording:
        FinishRecording(recorder);  // (the recording is left allocated)
        recorder = nullptr;
        break;
    }
    mode = newMode;
}

// ---------------------------------------------------------------- link play
// Both GBAs run one frame behind their buttons: each frame a GBA sends its
// keys and waits for the other's, then both see the same keys, ours in
// `local` and the other GBA's in `remote_`.
//
// A key packet's 4-byte payload:
//   byte 0: bits 0-3 type (1), bits 4-7 frame number (mod 13)
//   byte 1: bit 0 desync, bits 2-3 session, bits 4-7 tag
//   bytes 2-3: the keys held
namespace {
constexpr u8 kKeyPacket = 1;
}

// 0x08058ab0
void Keypad::UpdateLinked() {  // 0x08058ab0
    if (linkStarted_) {
        ReceiveLinked();
        u8 n = u8(((frame_ & 0xf) + 1) & 0xf);
        if (n > 12) n = 0;
        frame_ = u8((frame_ & 0xf0) | n);
    } else {
        localTag_ &= 0xf0;
        remoteTag_ &= ~0xfu;
        frame_ &= 0xf0;
        linkStarted_ = 1;
        desync_ = 0;
    }
    // Read this frame's buttons and send them, but keep showing the keys of
    // the frame both GBAs agreed on.
    saved_.CopyFrom(local);
    ReadButtons();
    for (bool sent = false; !sent;) {
        LinkPacket* p = LinkAllocPacket();
        if (!p) continue;
        u8 msg[4];
        msg[0] = u8(kKeyPacket | (frame_ << 4));
        msg[1] = u8(((session_ & 3) << 2) | (localTag_ << 4) | (desync_ ? 1 : 0));
        msg[2] = u8(local.held);
        msg[3] = u8(local.held >> 8);
        MemCopy(LinkPacketPayload(p), msg, 4);
        sent = LinkSend(p, true);
    }
    sent_.CopyFrom(local);
    local.CopyFrom(saved_);
}

// 0x08059e40: wait for the other GBA's keys for this frame. A packet from
// another session is dropped; one with the desync bit or another frame
// number marks the game out of step (and is still used).
void Keypad::ReceiveLinked() {  // 0x08059e40
    if (desync_) return;
    u32 polls = 0;
    for (;;) {
        while (LinkPacket* p = LinkReceive()) {
            u8* msg = LinkPacketPayload(p);
            if (LinkPacketSender(p) != LinkPlayerId() && (msg[0] & 0xf) == kKeyPacket &&
                ((msg[1] >> 2) & 3) == (session_ & 3)) {
                remoteTag_ = (remoteTag_ & ~0xfu) | (msg[1] >> 4);
                if ((msg[1] & 3) == 1 || (msg[0] >> 4) != (frame_ & 0xf)) desync_ = 1;
                remote_.Advance(u16(msg[2] | (msg[3] << 8)));
                local.CopyFrom(sent_);
                LinkFreePacket(p);
                linkListeners.ForEach([](void* l) { static_cast<KeypadLinkListener*>(l)->OnLinkReceived(); });
                return;
            }
            LinkFreePacket(p);
        }
        ++polls;
        if (polls == 50000)
            linkListeners.ForEach([](void* l) { static_cast<KeypadLinkListener*>(l)->OnLinkSlow(); });
        if (polls > 420000) {
            linkListeners.ForEach([](void* l) { static_cast<KeypadLinkListener*>(l)->OnLinkLost(); });
            return;
        }
        if (desync_) return;
    }
}

}  // namespace game
