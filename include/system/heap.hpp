#pragma once
#include "gba/hardware.hpp"

// The game's own allocator: a best-fit, doubly linked block list in EWRAM.
// Every block is preceded by a 12-byte header tagged with the magic 0x4744.
namespace heap {

struct BlockHeader {
    u16 magic;          // kMagic
    u8  flags;          // bit0 = in use, bit7 = last block in heap
    u8  pad;
    u32 size;           // payload bytes, excluding this header
    BlockHeader* prev;  // previous block, or nullptr for the first
};
static_assert(sizeof(BlockHeader) == 12 || sizeof(void*) != 4, "header must be 12 bytes on GBA");

constexpr u16 kMagic   = 0x4744;
constexpr u8  kUsed    = 0x01;
constexpr u8  kLast    = 0x80;

enum class Query : s32 {
    LargestFree = 0,
    TotalFree   = 1,
    FreeBlocks  = 2,
    UsedBlocks  = 3,
};

// The first header sits at EWRAM 0x02006124 in the original; it is a
// parameter here so the code can also run on a host for testing.
void  Init(void* base, u32 bytes);
void* Alloc(s32 size);       // 0x08063300 (53 callers)
bool  Free(void* p);         // 0x080633cc (56 callers)
s32   Stat(Query q);         // 0x08063208 (5 callers)

}  // namespace heap
