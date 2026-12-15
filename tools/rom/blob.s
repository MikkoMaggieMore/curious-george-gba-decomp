@ The original ROM, minus its first word (the entry branch, from crt0.s).
@ build/base.bin is the user's own dump (baserom/curiousgeorge.gba); it is
@ never committed.
    .section .blob, "a"
    .incbin "build/base.bin", 4
