// The object pool (0x08052aa8..0x08052b6c and 0x0805b314..0x0805b626): a
// buddy allocator that every factory allocates game objects from. Memory
// comes from the heap in 256-byte chunks, split into halves down to 16-byte
// blocks; a freed block merges with its free buddy again. Requests that do
// not fit in a chunk go straight to the heap. Hand-converted from the ROM.
#include "game/engine.hpp"
#include "system/heap.hpp"

namespace game {

namespace {

constexpr u32 kLevels = 5;      // blocks of 16, 32, 64, 128 and 256 bytes
constexpr u32 kChunkLevel = 4;  // a whole chunk
constexpr u8  kFromHeap = 0xff;

// The 12-byte header in front of every block.
struct Block {
    u8  level;   // +0x00 size = 16 << level, or kFromHeap
    u8  used;    // +0x01
    u16 offset;  // +0x02 from the start of its chunk
    Block* next; // +0x04 in its free list
    Block* prev; // +0x08
};
constexpr u32 kHeader = sizeof(Block);

u32 BlockSize(u32 level) { return 1u << (level + 4); }

struct BuddyPool {
    u8 ready;          // +0x00
    Block** freeLists; // +0x04 kLevels list heads
    u32 chunks;        // +0x08 chunks taken from the heap
    u32 minChunks;     // +0x0c chunks kept even when empty
    u32 peakBlocks;    // +0x10
    u32 blocks;        // +0x14 blocks in use
    u32 peakBytes;     // +0x18
    u32 bytes;         // +0x1c bytes in use
};

// 0x03001308. Its static constructor (0x08052f90 -> 0x0805b2e4) clears
// `ready` and the counters; its destructor (0x08052f7c -> 0x0805b2f4, in the
// static destructor table) calls Shutdown.
BuddyPool gObjectPool;

void PushFree(BuddyPool* pool, Block* b) {
    b->prev = nullptr;
    Block*& head = pool->freeLists[b->level];
    if (head) head->prev = b;
    b->next = head;
    head = b;
}

void FreeChunks(BuddyPool* pool) {
    for (Block* b = pool->freeLists[kChunkLevel]; b;) {
        Block* next = b->next;
        heap::Free(b);
        b = next;
    }
    pool->freeLists[kChunkLevel] = nullptr;
}

// 0x0805b314: allocate the list heads and `size` bytes of chunks.
bool Init(BuddyPool* pool, u32 size) {
    pool->minChunks = size >> 8;
    if (pool->ready) return true;
    pool->freeLists = static_cast<Block**>(heap::Alloc(kLevels * sizeof(Block*)));
    if (!pool->freeLists) return false;
    for (u32 i = 0; i < kLevels; ++i) pool->freeLists[i] = nullptr;
    pool->chunks = 0;
    bool ok = true;
    while (pool->chunks < pool->minChunks) {
        Block* c = static_cast<Block*>(heap::Alloc(BlockSize(kChunkLevel)));
        if (!c) {
            ok = false;
        } else {
            c->used = 0;
            c->offset = 0;
            c->level = kChunkLevel;
            PushFree(pool, c);
        }
        ++pool->chunks;
        if (!ok) break;
    }
    if (!ok) {
        FreeChunks(pool);
        return false;
    }
    pool->peakBlocks = pool->blocks = 0;
    pool->peakBytes = pool->bytes = 0;
    pool->ready = 1;
    return true;
}

// 0x0805b3c4: give every free chunk back to the heap and drop the lists.
void Shutdown(BuddyPool* pool) {
    if (!pool->ready) return;
    FreeChunks(pool);
    for (u32 i = 0; i < kLevels; ++i) pool->freeLists[i] = nullptr;
    heap::Free(pool->freeLists);
    pool->freeLists = nullptr;
    pool->ready = 0;
}

// 0x0805b584: a free block of the level, splitting a bigger one (or taking
// a new chunk from the heap) when the list is empty.
Block* Take(BuddyPool* pool, u32 level) {
    Block*& head = pool->freeLists[level];
    if (Block* b = head) {
        if (b->next) b->next->prev = nullptr;
        head = b->next;
        b->next = nullptr;
        return b;
    }
    if (level == kChunkLevel) {
        Block* c = static_cast<Block*>(heap::Alloc(BlockSize(level)));
        if (c) {
            c->next = nullptr;
            c->level = u8(level);
            c->offset = 0;
            c->used = 0;
            ++pool->chunks;
        }
        return c;
    }
    Block* lower = Take(pool, level + 1);
    if (!lower) return nullptr;
    --lower->level;  // keep the lower half free
    PushFree(pool, lower);
    Block* upper = reinterpret_cast<Block*>(reinterpret_cast<u8*>(lower) + BlockSize(level));
    upper->level = u8(level);
    upper->offset = u16(lower->offset + BlockSize(level));
    upper->next = nullptr;
    return upper;
}

// 0x0805b41c
void* Alloc(BuddyPool* pool, u32 size) {
    u32 shift = 4;
    for (u32 n = (size + kHeader) >> 4; n; n >>= 1) ++shift;
    if (shift > 4 + kChunkLevel) {
        Block* b = static_cast<Block*>(heap::Alloc(s32(size + kHeader)));
        b->used = 1;
        b->level = kFromHeap;
        return b + 1;
    }
    Block* b = Take(pool, shift - 4);
    if (!b) return nullptr;
    b->used = 1;
    if (++pool->blocks > pool->peakBlocks) pool->peakBlocks = pool->blocks;
    pool->bytes += 1u << shift;
    if (pool->bytes > pool->peakBytes) pool->peakBytes = pool->bytes;
    return b + 1;
}

// 0x0805b48c: free a block, merging it with its buddy as long as the buddy
// is free and whole. An empty chunk goes back to the heap if the pool holds
// more than its minimum.
void Free(BuddyPool* pool, void* p) {
    if (!p) return;
    Block* b = static_cast<Block*>(p) - 1;
    b->used = 0;
    if (b->level == kFromHeap) {
        heap::Free(b);
        return;
    }
    const u32 level = b->level;
    for (;;) {
        if (b->level >= kChunkLevel) {
            if (pool->chunks > pool->minChunks) {
                heap::Free(b);
                b = nullptr;
                --pool->chunks;
            }
            break;
        }
        const u32 size = BlockSize(b->level);
        Block* buddy = reinterpret_cast<Block*>(reinterpret_cast<u8*>(b) +
                                                (u32(b->offset ^ size) - b->offset));
        if (buddy->used || buddy->level != b->level) break;
        if (buddy->next) buddy->next->prev = buddy->prev;
        if (buddy->prev) buddy->prev->next = buddy->next;
        else pool->freeLists[buddy->level] = buddy->next;
        buddy->next = nullptr;
        buddy->prev = nullptr;
        if (buddy < b) b = buddy;
        ++b->level;
    }
    if (b) PushFree(pool, b);
    --pool->blocks;
    pool->bytes -= BlockSize(level);
}

}  // namespace

void* PoolAlloc(u32 size) { return Alloc(&gObjectPool, size); }  // 0x08052aa8
void PoolFree(void* p) { Free(&gObjectPool, p); }               // 0x08052abc
bool InitObjectPool(u32 size) { return Init(&gObjectPool, size); }  // 0x08052b4c
void ShutdownObjectPool() { Shutdown(&gObjectPool); }  // 0x08052b60, never called

// 0x08063300 / 0x080633cc: thin wrappers over the heap allocator.
void* HeapAlloc(u32 size) { return heap::Alloc(static_cast<s32>(size)); }
void  HeapFree(void* p) { heap::Free(p); }

}  // namespace game
