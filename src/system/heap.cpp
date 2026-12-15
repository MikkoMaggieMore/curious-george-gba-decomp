// Heap allocator.
// Reconstructed from ROM 0x08063208 (Stat), 0x08063300 (Alloc), 0x080633cc (Free).
//
// Behaviour kept from the original, including its quirks:
//  * A busy flag (IWRAM 0x03001350) makes Alloc/Free fail instead of
//    re-entering; Stat returns its argument unchanged while busy.
//  * Hitting a corrupt header returns failure WITHOUT clearing the busy flag,
//    so the heap stays locked afterwards.
//  * Sizes are rounded up to 4; a block is split only if at least 24 bytes
//    would be left over.
#include "system/heap.hpp"

namespace heap {
namespace {

BlockHeader* g_first;  // original: fixed at 0x02006124
u8 g_busy;             // original: IWRAM 0x03001350

inline BlockHeader* Next(BlockHeader* b) {
    return reinterpret_cast<BlockHeader*>(reinterpret_cast<u8*>(b) + sizeof(BlockHeader) + b->size);
}
inline bool IsFree(const BlockHeader* b) { return (b->flags & 0x7F) == 0; }

}  // namespace

// Not a recovered function: the original heap is set up elsewhere; this is
// the minimal equivalent so the allocator can be used and tested.
void Init(void* base, u32 bytes) {
    g_first = static_cast<BlockHeader*>(base);
    g_first->magic = kMagic;
    g_first->flags = kLast;
    g_first->size  = bytes - sizeof(BlockHeader);
    g_first->prev  = nullptr;
    g_busy = 0;
}

// 0x08063300
void* Alloc(s32 size) {
    if (g_busy) return nullptr;
    g_busy = 1;

    const u32 want = (static_cast<u32>(size) + 3) & ~3u;
    BlockHeader* best = g_first;
    u32 bestSize = 0xFFFFFFFF;

    for (BlockHeader* b = g_first;; b = Next(b)) {
        if (IsFree(b)) {
            if (b->magic != kMagic) {
                g_busy = 1;  // stays locked
                return nullptr;
            }
            if (static_cast<s32>(want) <= static_cast<s32>(b->size) && b->size < bestSize) {
                best = b;
                bestSize = b->size;
            }
        }
        if (b->flags & kLast) break;
    }
    if (bestSize == 0xFFFFFFFF) return nullptr;  // busy flag left set, as in the ROM

    if (static_cast<s32>(want) < static_cast<s32>(best->size) - 24) {
        // Split: the remainder becomes a new free block after this one.
        auto* rest = reinterpret_cast<BlockHeader*>(reinterpret_cast<u8*>(best) + sizeof(BlockHeader) + want);
        const u8 oldFlags = best->flags;
        rest->magic = kMagic;
        rest->flags = oldFlags & kLast;
        rest->size  = best->size - sizeof(BlockHeader) - want;
        rest->prev  = best;
        best->flags = kUsed;
        best->size  = want;
        if ((oldFlags & kLast) != kLast) Next(rest)->prev = rest;
    } else {
        best->flags |= kUsed;
    }
    g_busy = 0;
    return best + 1;
}

// 0x080633cc
bool Free(void* p) {
    if (g_busy) return false;
    g_busy = 1;

    BlockHeader* b = static_cast<BlockHeader*>(p) - 1;
    if (b->magic != kMagic || !(b->flags & kUsed)) return false;  // stays locked

    b->flags &= kLast;  // mark free, keep "last"

    // Merge with the following block if it is free.
    if (b->flags != kLast) {
        BlockHeader* n = Next(b);
        if (n->magic != kMagic) return false;
        if (!(n->flags & kUsed)) {
            b->flags = n->flags;
            b->size += n->size + sizeof(BlockHeader);
            if (!(n->flags & kLast)) Next(b)->prev = b;
        }
    }
    // Merge into the preceding block if it is free.
    if (BlockHeader* pv = b->prev) {
        if (pv->magic != kMagic) return false;
        if (!(pv->flags & kUsed)) {
            pv->flags = b->flags;
            pv->size += b->size + sizeof(BlockHeader);
            if (!(b->flags & kLast)) Next(pv)->prev = pv;
        }
    }
    g_busy = 0;
    return true;
}

// 0x080631bc, never called, is a pointer check (the block header 12 bytes
// before it lies in the heap and has the magic) that branches into the middle
// of Stat's walk below and cannot return properly.

// 0x08063208
s32 Stat(Query q) {
    if (g_busy) return static_cast<s32>(q);
    s32 r = 0;
    for (BlockHeader* b = g_first;; b = Next(b)) {
        if (b->magic != kMagic) return -1;
        switch (q) {
            case Query::LargestFree: if (IsFree(b) && r <= static_cast<s32>(b->size)) r = b->size; break;
            case Query::TotalFree:   if (IsFree(b)) r += b->size; break;
            case Query::FreeBlocks:  if (IsFree(b)) ++r; break;
            case Query::UsedBlocks:  if ((b->flags & 0x7F) == 1) ++r; break;
            default: return static_cast<s32>(q);
        }
        if (b->flags & kLast) break;
    }
    return r;
}

}  // namespace heap
