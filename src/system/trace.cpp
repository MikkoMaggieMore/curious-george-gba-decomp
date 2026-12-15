// Call tracing for debugging, compiled in only with -DGAME_TRACE together with
// -finstrument-functions (see docs/building_rom.md). Every function entry is
// written to a ring buffer, so a memory dump after a crash shows the last calls.
#ifdef GAME_TRACE
#include <cstdint>

extern "C" {
struct TraceEntry { void* fn; void* caller; };
// gTraceIndex counts entries; the newest is gTrace[(gTraceIndex - 1) % 1024].
__attribute__((used)) TraceEntry gTrace[1024];
__attribute__((used)) volatile std::uint32_t gTraceIndex;

__attribute__((no_instrument_function)) void __cyg_profile_func_enter(void* fn, void* caller) {
    TraceEntry& e = gTrace[gTraceIndex++ & 1023];
    e.fn = fn;
    e.caller = caller;
}
__attribute__((no_instrument_function)) void __cyg_profile_func_exit(void*, void*) {}
}
#endif
