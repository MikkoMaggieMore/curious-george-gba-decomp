// Helpers used by the machine-converted sources in src/game, src/engine and src/iwram.
// Those files are produced by tools/cpp/to_cpp.py from Ghidra's output. They read as
// C++ but are not built: see docs/cpp_conversion.md.
#pragma once
#include <cstdint>

typedef std::uint8_t  u8;   typedef std::int8_t  s8;
typedef std::uint16_t u16;  typedef std::int16_t s16;
typedef std::uint32_t u32;  typedef std::int32_t s32;
typedef std::uint64_t u64;  typedef std::int64_t s64;
typedef void (code)(void);

// Old g++ calls through a function pointer with `bl _call_via_rN`; N is the
// register that held the target. The converter keeps the register number so a
// reader can find the load of the target just above the call.
#define call_via_r0(fn, ...)  (reinterpret_cast<u32 (*)(...)>(fn))(__VA_ARGS__)
#define PMF_NONVIRTUAL 0xffff0000u  // first word of an old-g++ pointer-to-member {s16 delta=0, s16 index=-1}
