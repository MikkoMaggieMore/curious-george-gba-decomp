// The compiler's runtime, 0x08067a2c..0x0806954c, linked from g++ 2.95's
// libgcc. It is the toolchain's code, not the game's, so it is listed here
// by name instead of being converted (as memset 0x0804f7fc is). The names come
// from libgcc's sources (lib1funcs, fp-bit.c, libgcc2.c, frame/eh code) and
// match each function's shape and callers.
//
// Integer:
//   0x08067a2c  __divsi3 (C version; three callers in the game, the rest use
//               the BIOS through BiosDiv)
//   0x08067ac4  __muldi3 (64-bit multiply; fixed-point code calls it a lot)
//   0x08069500  __lshrdi3
//   0x08069534  __negdi2
//
// C++:
//   0x08067b34  __pure_virtual (calls __terminate)
//
// Double precision (fp-bit.c). Only a few spots in the game's code use
// doubles (callers at 0x08032706..0x0803271a).
//   0x08067b3c  pack_d          0x08067c84  unpack_d
//   0x08067d5c  _fpadd_parts    0x08067fc8  __adddf3
//   0x08067ff8  __subdf3        0x08068030  __muldf3
//   0x08068460  __fpcmp_parts_d 0x08068560  __cmpdf2
//   0x0806858c  __eqdf2         0x080685d8  __nedf2
//   0x08068624  __gtdf2         0x08068670  __gedf2
//   0x080686bc  __ltdf2         0x08068708  __ledf2
//   0x08068754  __floatsidf     0x080687d0  __fixdfsi
//   0x08068844  __negdf2        0x0806886c  __make_dp
//   0x08068894  __truncdfsf2
//
// Single precision:
//   0x080688d8  pack_f          0x08068990  unpack_f
//   0x08068a0c  _fpadd_parts_f  0x08068b88  __addsf3
//   0x08068bb4  __subsf3        0x08068be8  __mulsf3
//   0x08068e38  __fpcmp_parts_f 0x08068f1c  __cmpsf2
//   0x08068f44  __eqsf2         0x08068f8c  __nesf2
//   0x08068fd4  __gtsf2         0x0806901c  __gesf2
//   0x08069064  __ltsf2         0x080690ac  __lesf2
//   0x080690f4  __floatsisf     0x080691bc  __negsf2
//   0x080691e0  __make_fp       0x080691f8  __extendsfdf2
//
// Exceptions (setjmp/longjmp model; the game never throws):
//   0x08069224  __default_terminate (calls abort 0x08050f04)
//   0x0806922c  __terminate (through the handler pointer at 0x03002550)
//   0x0806923c  __eh_alloc-style helper: 0 when 0x08050fac fails, else its
//               third argument
//   0x08069250  an empty function (bx lr)
//   0x08069254  new_eh_context (24 bytes from malloc; __terminate when none)
//   0x0806927c  __get_eh_context (through the pointer at 0x03002554)
//   0x0806928c  __get_eh_info (context + 8)
//   0x080692a0  eh_context_initialize
//   0x080692b8  eh_context_static
//   0x080692e8  __get_dynamic_handler_chain (context + 4)
//   0x080692fc  __sjthrow
//   0x0806940c  __sjpopnthrow
//   0x080694dc  __eh_rtime_match
