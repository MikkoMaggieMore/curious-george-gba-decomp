// The engine's printf (0x08050118..0x08050bd6): a format engine that hands
// each character to an output function, and the sprintf-style wrappers over
// it. Hand-converted from the ROM.
//
// Supported: %c %s %d %u %x %X %p, and %F for 24.8 fixed-point numbers;
// flags '-' (left-align) and '0' (zero padding, which must come first), a
// width, a precision (".n"), and 'l' / 'h', which are skipped. %e %E %f %g
// %G are parsed but print nothing and take no argument.
#include <cstdarg>

#include "game/engine.hpp"
#include "system/heap.hpp"

namespace game {

namespace {
enum Conversion : s32 {
    kChar, kSigned, kUnsigned, kHexLower, kHexUpper,
    kFloatE, kFloatUpperE, kFloatF, kFloatG, kFloatUpperG,  // not printed
    kPointer, kString, kFixed,
};

// A parsed conversion (0x080509f4 fills it in).
struct Spec {
    s32 width;      // +0x00, -1 when absent
    s32 precision;  // +0x04, -1 when absent
    s32 conversion; // +0x08 (left as it was for an unknown letter)
    bool left;      // +0x0c
    bool zeroPad;   // +0x0d (never cleared by the parser)
};

using Out = void (*)(char c, void* context);

// 0x08050ba0
bool IsDigit(char c) { return u8(c - '0') < 10; }

// 0x08050bbc
u32 StrLen(const char* s) {
    u32 n = 0;
    while (s[n]) ++n;
    return n;
}

// 0x080509f4: parse the conversion at f ('%'); returns what follows it.
const char* ParseSpec(const char* f, Spec* spec) {
    spec->width = -1;
    spec->precision = -1;
    spec->left = false;
    ++f;
    if (*f == '-') {
        spec->left = true;
        ++f;
    }
    if (IsDigit(*f)) {
        s32 n = 0;
        if (*f == '0') {
            spec->zeroPad = true;
            ++f;
        }
        for (; IsDigit(*f); ++f) n = n * 10 + (*f - '0');
        spec->width = n;
    }
    if (*f == '.') {
        s32 n = 0;
        for (++f; IsDigit(*f); ++f) n = n * 10 + (*f - '0');
        spec->precision = n;
    }
    if (*f == 'l' || *f == 'h') ++f;
    switch (*f) {
        case 'c': spec->conversion = kChar; break;
        case 'd': spec->conversion = kSigned; break;
        case 'u': spec->conversion = kUnsigned; break;
        case 'x': spec->conversion = kHexLower; break;
        case 'X': spec->conversion = kHexUpper; break;
        case 'e': spec->conversion = kFloatE; break;
        case 'E': spec->conversion = kFloatUpperE; break;
        case 'f': spec->conversion = kFloatF; break;
        case 'g': spec->conversion = kFloatG; break;
        case 'G': spec->conversion = kFloatUpperG; break;
        case 'p': spec->conversion = kPointer; break;
        case 's': spec->conversion = kString; break;
        case 'F': spec->conversion = kFixed; break;
        default: break;
    }
    return f + 1;
}

// 0x0805045c: a string padded to width.
s32 PutString(Out out, void* ctx, s32 width, bool left, bool zeroPad, const char* s) {
    const s32 len = s32(StrLen(s));
    const s32 pad = width > len ? width - len : 0;
    if (!left)
        for (s32 i = 0; i < pad; ++i) out(zeroPad ? '0' : ' ', ctx);
    for (; *s; ++s) out(*s, ctx);
    if (left)
        for (s32 i = 0; i < pad; ++i) out(' ', ctx);
    return len + pad;
}

// 0x08050378: a character padded to width (default 1).
s32 PutChar(Out out, void* ctx, s32 width, bool left, bool zeroPad, char c) {
    if (width == -1) width = 1;
    for (s32 i = 0; i < width; ++i) {
        const bool here = left ? i == 0 : i == width - 1;
        out(here ? c : zeroPad ? '0' : ' ', ctx);
    }
    return width;
}

// 0x080505f4: a decimal number with at least `precision` digits.
s32 PutDecimal(Out out, void* ctx, s32 width, s32 precision, bool left, bool zeroPad, bool isSigned, s32 value) {
    char buf[16];
    char* p = buf + sizeof(buf) - 1;
    *p = 0;
    if (precision < 1) precision = 1;
    bool negative = false;
    if (isSigned && value < 0) {
        value = -value;
        negative = true;
    }
    s32 digits = 0;
    for (u32 v = u32(value); v; v /= 10, ++digits) *--p = char('0' + v % 10);
    for (; digits < precision; ++digits) *--p = '0';
    if (negative) *--p = '-';
    return PutString(out, ctx, width, left, zeroPad, p);
}

// 0x080508a0: hexadecimal with at least `precision` digits.
s32 PutHex(Out out, void* ctx, s32 width, s32 precision, bool left, bool zeroPad, bool upper, u32 value) {
    char buf[16];
    char* p = buf + sizeof(buf) - 1;
    *p = 0;
    if (precision < 1) precision = 1;
    s32 digits = 0;
    for (; value; value >>= 4, ++digits) {
        const u32 d = value & 0xf;
        *--p = char(d < 10 ? '0' + d : (upper ? 'A' : 'a') + d - 10);
    }
    for (; digits < precision; ++digits) *--p = '0';
    return PutString(out, ctx, width, left, zeroPad, p);
}

// 0x0805094c: "0x" and eight upper-case digits.
s32 PutPointer(Out out, void* ctx, s32 width, bool left, u32 value) {
    char buf[12];
    char* p = buf + sizeof(buf) - 1;
    *p = 0;
    s32 digits = 0;
    for (; value; value >>= 4, ++digits) {
        const u32 d = value & 0xf;
        *--p = char(d < 10 ? '0' + d : 'A' + d - 10);
    }
    for (; digits < 8; ++digits) *--p = '0';
    *--p = 'x';
    *--p = '0';
    return PutString(out, ctx, width, left, false, p);
}

// 0x080506c8: a 24.8 number with `precision` decimals (default 2). The
// point is only written for two decimals or more, and the leading 0 only
// when there are none ("12.50", ".50", "125" for 12.5 with one decimal).
s32 PutFixed(Out out, void* ctx, s32 width, s32 precision, bool left, Fixed value) {
    char buf[48];
    char* const fraction = buf + 24;
    const u32 frac = u32(value < 0 ? -value : value) & 0xff;
    if (precision == -1) precision = 2;
    char* q = fraction;
    s32 count = 0;
    u32 scale = 10;
    if (precision > 0) {
        for (s32 i = 0; i < precision; ++i, scale *= 10) *q++ = char('0' + ((scale * frac) >> 8) % 10);
        count = precision;
    }
    *q = 0;
    char* p = fraction;
    if (count > 1) {
        *--p = '.';
        ++count;
    }
    const bool negative = value < 0;
    for (u32 whole = u32(negative ? -value : value) >> 8; whole; whole /= 10, ++count)
        *--p = char('0' + whole % 10);
    for (; count <= 0; ++count) *--p = '0';
    if (negative) *--p = '-';
    return PutString(out, ctx, width, left, false, p);
}

// 0x08050118: Sprintf's output function; ctx points at the write position.
void PutToBuffer(char c, void* ctx) {
    char*& at = *static_cast<char**>(ctx);
    *at++ = c;
}

char* gFormatBuffer;  // 0x03002108: 256 bytes, allocated on first use
}  // namespace

// 0x080501bc: returns the number of characters written.
s32 FormatCore(void (*out)(char c, void* context), void* context, const char* f, va_list args) {
    s32 count = 0;
    Spec spec{};
    while (*f) {
        if (*f != '%') {
            out(*f++, context);
            ++count;
            continue;
        }
        if (f[1] == '%') {
            f += 2;
            out('%', context);
            ++count;
            continue;
        }
        f = ParseSpec(f, &spec);
        switch (spec.conversion) {
            case kChar:
                count += PutChar(out, context, spec.width, spec.left, spec.zeroPad, char(va_arg(args, int)));
                break;
            case kSigned:
            case kUnsigned:
                count += PutDecimal(out, context, spec.width, spec.precision, spec.left, spec.zeroPad,
                                    spec.conversion == kSigned, va_arg(args, s32));
                break;
            case kHexLower:
            case kHexUpper:
                count += PutHex(out, context, spec.width, spec.precision, spec.left, spec.zeroPad,
                                spec.conversion == kHexUpper, va_arg(args, u32));
                break;
            case kPointer:
                count += PutPointer(out, context, spec.width, spec.left, va_arg(args, u32));
                break;
            case kString:
                count += PutString(out, context, spec.width, spec.left, false, va_arg(args, const char*));
                break;
            case kFixed:
                count += PutFixed(out, context, spec.width, spec.precision, spec.left, va_arg(args, Fixed));
                break;
            default:
                break;
        }
    }
    return count;
}

// 0x08050124
s32 Sprintf(char* out, const char* format, ...) {
    va_list args;
    va_start(args, format);
    const s32 n = FormatCore(PutToBuffer, &out, format, args);
    va_end(args);
    *out = 0;
    return n;
}

// 0x0805014c, never called.
s32 VSprintf(char* out, const char* format, va_list args) {
    const s32 n = FormatCore(PutToBuffer, &out, format, args);
    *out = 0;
    return n;
}

// 0x08050174, never called: format into a shared 256-byte buffer.
char* Format(const char* format, ...) {
    if (!gFormatBuffer) gFormatBuffer = static_cast<char*>(heap::Alloc(256));
    char* at = gFormatBuffer;
    va_list args;
    va_start(args, format);
    FormatCore(PutToBuffer, &at, format, args);
    va_end(args);
    *at = 0;
    return gFormatBuffer;
}

}  // namespace game
