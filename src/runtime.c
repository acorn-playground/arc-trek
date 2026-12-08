/* GCCSDK normally obtains these routines from a target C library. Keeping
   them here lets the game run directly against the original 2.00 ROM. */
typedef unsigned int Word;

void *memset(void *dst, int value, Word count) {
    unsigned char *p = dst;
    while (count--)
        *p++ = (unsigned char)value;
    return dst;
}
void *memcpy(void *dst, const void *src, Word count) {
    unsigned char *p = dst;
    const unsigned char *q = src;
    while (count--)
        *p++ = *q++;
    return dst;
}
static Word quotient(Word a, Word b, Word *remainder) {
    Word q = 0, bit = 1;
    if (b) {
        while (b <= (a >> 1)) {
            b <<= 1;
            bit <<= 1;
        }
        while (bit) {
            if (a >= b) {
                a -= b;
                q |= bit;
            }
            b >>= 1;
            bit >>= 1;
        }
    }
    *remainder = a;
    return q;
}
Word __udivsi3(Word a, Word b) {
    Word r;
    return quotient(a, b, &r);
}
Word __umodsi3(Word a, Word b) {
    Word r;
    quotient(a, b, &r);
    return r;
}
int __divsi3(int a, int b) {
    Word q = __udivsi3(a < 0 ? 0u - a : (Word)a, b < 0 ? 0u - b : (Word)b);
    return (int)((a < 0) != (b < 0) ? 0u - q : q);
}
int __modsi3(int a, int b) {
    Word r = __umodsi3(a < 0 ? 0u - a : (Word)a, b < 0 ? 0u - b : (Word)b);
    return (int)(a < 0 ? 0u - r : r);
}
