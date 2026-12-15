// The link-cable layer (0x080518e8..0x08052490): up to four GBAs in
// multi-player serial mode exchange 16-byte packets, one halfword per
// transfer, with a CRC, acknowledgements and resending. Nothing in this
// build starts it (LinkInit has no caller); the code is complete.
// Hand-converted from the ROM.
//
// Player 0 (the master) drives the transfers from timer 1; the others answer
// in the serial interrupt and use timer 1 as a time-out. A player that sends
// nothing valid for 20 packets is dropped.
#include "game/engine.hpp"
#include "gba/hardware.hpp"

namespace game {

struct LinkPacket {
    u16 sync;        // +0x00 the session's sync word
    u16 crc;         // +0x02 CRC-16 of the packet with this field set to 0xbabe
    u8 acks[4];      // +0x04 the last sequence number taken from each player
    u8 seq;          // +0x08
    u8 type : 2;     // +0x09 0 data, 1 idle
    u8 sender : 2;
    u8 ackMask : 4;  // players that must acknowledge it (0: none)
    u8 payload[6];   // +0x0a
};
static_assert(sizeof(LinkPacket) == 16, "a link packet is 16 bytes");

namespace {
constexpr u32 kQueueSize = 16;
constexpr u8 kMaxMisses = 20;
constexpr u8 kMaxBadSync = 16;
constexpr u8 kNoSeq = 0x80;
constexpr u16 kCrcPlaceholder = 0xbabe;
constexpr u16 kMasterReload = 0xcfe0;  // timer 1 between transfers
constexpr u16 kSlaveTimeout = 0x3f80;  // timer 1 time-out on the others
constexpr u16 kIrqTimer1 = 1 << 4;
constexpr u16 kIrqSerial = 1 << 7;
constexpr u16 kTimerStart = 0x80, kTimerIrq = 0x40;
constexpr u16 kSioStart = 0x80, kSioError = 0x40, kSioIrq = 0x4000;

struct PacketQueue {   // a ring of packet pointers
    u8 head;
    u8 count;
    u8 pad[2];
    LinkPacket* slots[kQueueSize];
};

// IWRAM 0x03000140..0x030001f8 (cleared as one block at start).
struct LinkState {
    u8 sendSeq;              // +0x00 (0..15)
    u8 halfword;             // +0x01 position within the packet being swapped
    u8 badSync;              // +0x02
    u8 pad03;
    u8 lastSeq[4];           // +0x04 per player, kNoSeq when there is none
    u8 misses[4];            // +0x08 per player
    u8 connected : 4;        // +0x0c players heard from
    u8 synced : 1;           // this packet started with the sync word
    u8 myId : 2;
    u8 pad0c : 1;
    u8 pad0d;
    u16 syncWord;            // +0x0e
    LinkPacket* idle;        // +0x10 sent when there is nothing to send
    LinkPacket* sending;     // +0x14
    LinkPacket* receiving[4];  // +0x18
    PacketQueue sendQueue;     // +0x28
    PacketQueue receiveQueue;  // +0x6c
    BlockPool* pool;           // +0xb0 37 packets
    void (*timerHandler)();    // +0xb4
} gLink;

// Interrupts off around the queues; restores the IME bit as it was.
struct IrqLock {
    u16 saved = REG_IME;
    IrqLock() { REG_IME = u16(REG_IME & ~1); }
    ~IrqLock() { REG_IME = u16((REG_IME & ~1) | (saved & 1)); }
};

// 0x08051d88
bool Push(PacketQueue* q, LinkPacket* p) {
    IrqLock lock;
    if (q->count == kQueueSize) return false;
    q->slots[(q->head + q->count) & 0xf] = p;
    ++q->count;
    return true;
}

// 0x08051de4
LinkPacket* Pop(PacketQueue* q) {
    IrqLock lock;
    if (q->count == 0) return nullptr;
    LinkPacket* p = q->slots[q->head];
    q->head = (q->head + 1) & 0xf;
    --q->count;
    return p;
}

// 0x08051f34: players in mask no longer need to acknowledge queued packets.
void ClearAcks(PacketQueue* q, u32 mask) {
    IrqLock lock;
    for (u32 i = 0; i < q->count; ++i) {
        LinkPacket* p = q->slots[(q->head + i) & 0xf];
        p->ackMask = u8(p->ackMask & ~mask);
    }
}

// 0x08051e6c
u16 PacketCrc(LinkPacket* p) {
    const u16 crc = p->crc;
    p->crc = kCrcPlaceholder;
    const u16 result = Crc16(reinterpret_cast<const u8*>(p), sizeof(LinkPacket));  // 0x08050d10
    p->crc = crc;
    return result;
}

// 0x08051e90: the players whose received packet has a good CRC.
u32 GoodPackets() {
    u32 good = 0;
    for (u32 i = 0; i < 4; ++i)
        if (PacketCrc(gLink.receiving[i]) == gLink.receiving[i]->crc) good |= 1u << i;
    return good;
}

// 0x08051e3c
void InitIdlePacket() {
    LinkPacket* p = gLink.idle;
    p->sync = gLink.syncWord;
    p->acks[0] = 0;
    p->ackMask = 0;
    p->type = 1;
}

// 0x08051ef8: stamp the acknowledgements and the CRC before (re)sending.
void Refresh(LinkPacket* p) {
    for (u32 i = 0; i < 4; ++i) p->acks[i] = gLink.lastSeq[i];
    p->sender = gLink.myId;
    p->crc = PacketCrc(p);
}

// 0x08051fb0: move on to the next queued packet (or the idle one).
void SendNext(PacketQueue* q) {
    LinkPacket* p = Pop(q);
    if (!p) p = gLink.idle;
    if (gLink.sending && gLink.sending != gLink.idle) gLink.pool->Free(gLink.sending);
    gLink.sending = p;
    Refresh(p);
    gLink.halfword = 0;
}

// 0x08051ff0: hand a received packet to the game, taking a fresh buffer.
bool Deliver(LinkPacket* p, u32 player) {
    gLink.lastSeq[player] = ((p->ackMask >> gLink.myId) & 1) ? p->seq : kNoSeq;
    if (!Push(&gLink.receiveQueue, p)) return false;
    gLink.receiving[player] = static_cast<LinkPacket*>(gLink.pool->Alloc());
    return gLink.receiving[player] != nullptr;
}

// 0x08051b84: a short busy wait (the sum is not used).
u32 SpinDelay() {
    u32 sum = 0;
    for (u32 i = 0; i < 300; ++i) sum += i;
    return sum;
}

void Restart();
void MasterTick();
void SlaveTimeout();

// 0x08052054: swap one halfword with every player; after eight, check the
// packets that arrived and pick what to send next.
void Transfer() {
    const u16 data = REG_SIOMULTI(0);
    if (!gLink.synced) {
        gLink.synced = data == gLink.syncWord;
        if (!gLink.synced) {
            if (++gLink.badSync > kMaxBadSync) {
                gLink.badSync = 0;
                if (++gLink.misses[gLink.myId] > kMaxMisses) Restart();
            }
            REG_SIOMLT_SEND = reinterpret_cast<const u16*>(gLink.sending)[gLink.halfword];
            return;
        }
    }
    for (u32 i = 0; i < 4; ++i)
        reinterpret_cast<u16*>(gLink.receiving[i])[gLink.halfword] = REG_SIOMULTI(i);
    if (++gLink.halfword > 7) {
        u32 acked = 0;
        const u32 good = GoodPackets();
        for (u32 i = 0; i < 4; ++i) {
            const u32 bit = 1u << i;
            if (!(good & bit)) {
                if ((gLink.connected & bit) && ++gLink.misses[i] > kMaxMisses) {
                    gLink.connected = u8(gLink.connected & ~bit);
                    gLink.misses[i] = 0;
                }
                continue;
            }
            LinkPacket* p = gLink.receiving[i];
            if (gLink.sending->seq == p->acks[gLink.myId]) acked |= bit;
            if (p->type == 0) {
                if (p->ackMask == 0) Deliver(p, i);
                else if (((p->ackMask >> gLink.myId) & 1) && gLink.lastSeq[i] != p->seq) Deliver(p, i);
            }
            gLink.connected = u8(gLink.connected | bit);
            gLink.misses[i] = 0;
        }
        if (gLink.sending->ackMask == 0 || gLink.sending->ackMask == acked) SendNext(&gLink.sendQueue);
        else Refresh(gLink.sending);
        gLink.halfword = 0;
        gLink.synced = 0;
    }
    REG_SIOMLT_SEND = reinterpret_cast<const u16*>(gLink.sending)[gLink.halfword];
}

// 0x08052270: (re)start multi-player mode at 115200 bps.
void Restart() {
    IrqLock lock;
    REG_TM1CNT_H = u16(REG_TM1CNT_H & ~kTimerStart);
    REG_IE = u16(REG_IE & ~kIrqSerial);
    REG_RCNT = 0x8000;
    REG_SIOCNT = 0;
    REG_RCNT = 0;
    REG_SIOCNT = 0x2003;
    REG_TM1CNT_H = u16(REG_TM1CNT_H & ~3);
    SpinDelay();
    REG_TM1CNT_H = u16(REG_TM1CNT_H | kTimerIrq);
    REG_IE = u16(REG_IE | kIrqTimer1);
    gLink.halfword = 0;
    REG_SIOMLT_SEND = gLink.sending->sync;
    gLink.myId = (REG_SIOCNT & kSioError) ? 0 : (REG_SIOCNT >> 4) & 3;
    gLink.synced = 0;
    if (gLink.myId == 0) {
        REG_TM1CNT_L = kMasterReload;
        gLink.timerHandler = MasterTick;
        REG_SIOCNT = u16(REG_SIOCNT | kSioStart);
    } else {
        REG_TM1CNT_L = kSlaveTimeout;
        gLink.timerHandler = SlaveTimeout;
        REG_SIOCNT = u16(REG_SIOCNT | kSioIrq);
        REG_RCNT = u16(REG_RCNT | 0x100);
        REG_IE = u16(REG_IE | kIrqSerial);
    }
    gLink.connected = 0;
    for (u8& m : gLink.misses) m = 0;
    REG_TM1CNT_H = u16(REG_TM1CNT_H | kTimerStart);
}

// 0x080523e4: the master's timer tick.
void MasterTick() {
    if (!(REG_SIOCNT & kSioError) && (REG_SIOCNT & 0x30)) {
        Restart();
        return;
    }
    REG_TM1CNT_H = u16(REG_TM1CNT_H & ~kTimerStart);
    Transfer();
    REG_SIOCNT = u16(REG_SIOCNT | kSioStart);
    REG_TM1CNT_L = kMasterReload;
    REG_TM1CNT_H = u16(REG_TM1CNT_H | kTimerStart);
}

// 0x08052440: nothing came from the master in time.
void SlaveTimeout() {
    if (++gLink.misses[gLink.myId] > kMaxMisses) Restart();
}

// The fresh-start part of LinkInit and LinkReset.
void StartSession() {
    for (u32 i = 0; i < 4; ++i) {
        gLink.receiving[i] = static_cast<LinkPacket*>(gLink.pool->Alloc());
        gLink.lastSeq[i] = kNoSeq;
    }
    gLink.idle = static_cast<LinkPacket*>(gLink.pool->Alloc());
    reinterpret_cast<u16*>(gLink.idle)[6] = 0xdead;
    reinterpret_cast<u16*>(gLink.idle)[7] = 0xdead;
    InitIdlePacket();
    SendNext(&gLink.sendQueue);
    Restart();
}
}  // namespace

// 0x08051a38: the timer 1 interrupt.
void LinkTimerInterrupt() { gLink.timerHandler(); }

// 0x08051a4c: the serial interrupt on the other players.
void LinkSerialInterrupt() {
    REG_TM1CNT_H = u16(REG_TM1CNT_H & ~kTimerStart);
    Transfer();
    REG_TM1CNT_L = kSlaveTimeout;
    REG_TM1CNT_H = u16(REG_TM1CNT_H | kTimerStart);
}

// 0x080518e8
void LinkInit(u16 syncWord) {
    gLink = LinkState{};
    gLink.syncWord = syncWord;
    gLink.pool = BlockPool::Create(sizeof(LinkPacket), 37, false);
    StartSession();
}

// 0x08051984
void LinkShutdown() {
    IrqLock lock;
    REG_TM1CNT_H = u16(REG_TM1CNT_H & ~kTimerStart & ~kTimerIrq);
    REG_SIOCNT = u16(REG_SIOCNT & 0xbfff);
    REG_RCNT = u16(REG_RCNT & 0xfeff);
    REG_IE = u16(REG_IE & 0xff6f);
    gLink.pool->Destroy();
}

// 0x08051bac: start again with the same sync word and pool.
void LinkReset() {
    IrqLock lock;
    const u16 sync = gLink.syncWord;
    BlockPool* pool = gLink.pool;
    gLink = LinkState{};
    gLink.syncWord = sync;
    gLink.pool = pool;
    pool->Reset();
    StartSession();
}

u8 LinkPlayerId() { return gLink.myId; }                // 0x08051a00
u8 LinkConnectedPlayers() { return gLink.connected; }   // 0x08051a10
// 0x08051a20 (a table at 0x083daa6c)
u8 LinkPlayerCount() { return u8(__builtin_popcount(gLink.connected)); }

// 0x08051a78: a packet to fill in; null when none is free.
LinkPacket* LinkAllocPacket() {
    IrqLock lock;
    LinkPacket* p = static_cast<LinkPacket*>(gLink.pool->Alloc());
    if (p) {
        reinterpret_cast<u16*>(p)[6] = 0xc0de;
        reinterpret_cast<u16*>(p)[7] = 0xc0de;
    }
    return p;
}

// 0x08051ac4
void LinkFreePacket(LinkPacket* p) {
    IrqLock lock;
    gLink.pool->Free(p);
}

// 0x08051afc: queue p for sending; with needAck it is resent until every
// connected player has it. False (and p freed) when the queue is full.
bool LinkSend(LinkPacket* p, bool needAck) {
    if (!p) return false;
    p->sync = gLink.syncWord;
    p->seq = gLink.sendSeq;
    p->type = 0;
    p->sender = gLink.myId;
    p->ackMask = 0;
    if (needAck) {
        p->ackMask = gLink.connected;
        gLink.sendSeq = (gLink.sendSeq + 1) & 0xf;
    }
    if (Push(&gLink.sendQueue, p)) return true;
    LinkFreePacket(p);
    return false;
}

// 0x08051b74: the next packet received, or null.
LinkPacket* LinkReceive() { return Pop(&gLink.receiveQueue); }

// What the keypad reads and writes in a packet (inlined in the ROM): the
// sender, and the 4 bytes of user data at +0x0c.
u8 LinkPacketSender(const LinkPacket* p) { return p->sender; }
u8* LinkPacketPayload(LinkPacket* p) { return p->payload + 2; }

// 0x0805246c: put a packet back at the end of the received queue.
bool LinkRequeue(LinkPacket* p) {
    if (Push(&gLink.receiveQueue, p)) return true;
    LinkFreePacket(p);
    return false;
}

// 0x08051c8c: stop waiting for a player.
void LinkDropPlayer(u32 player) {
    IrqLock lock;
    const u32 bit = 1u << player;
    gLink.connected = u8(gLink.connected & ~bit);
    gLink.misses[player] = 0;
    ClearAcks(&gLink.sendQueue, bit);
    gLink.sending->ackMask = u8(gLink.sending->ackMask & ~bit);
}

// 0x08051d14: forget the packets waiting to be sent (not freed).
void LinkFlushSend() {
    IrqLock lock;
    gLink.sendQueue.count = 0;
    if (gLink.sending && gLink.sending != gLink.idle) gLink.pool->Free(gLink.sending);
    gLink.sending = gLink.idle;
}

// 0x08051d60: forget the received packets (not freed).
void LinkFlushReceive() {
    IrqLock lock;
    gLink.receiveQueue.count = 0;
}

}  // namespace game
