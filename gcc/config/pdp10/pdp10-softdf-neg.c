/* Baseline-safe D-format negation, independent of the add/sub member.
   Preserve software subtraction's normalization and exponent-wrap
   behavior, including noncanonical mantissas and copied sign bits.
   No floating instructions or wider integer type are required. */

typedef unsigned int uword_t;
#define DF_SIGN 0400000000000UL
#define DF_LOW35 0377777777777UL
#define DF_FRAC27 0777777777UL
#define DF_NORM27 0400000000UL

union df_words {
    double d;
    uword_t w[2];
};

double __negdf2(double);

double
__negdf2(double a)
{
    union df_words u;
    uword_t hi, lo, exp;
    int negative;

    u.d = a;
    hi = u.w[0];
    lo = u.w[1] & DF_LOW35;
    negative = (hi & DF_SIGN) != 0;
    if (negative) {
        /* Decode the two's-complement 71-bit magnitude. */
        hi = ~hi + (lo == 0);
        lo = -lo & DF_LOW35;
    }
    exp = hi & ~DF_FRAC27;
    hi &= DF_FRAC27;
    if ((hi | lo) == 0) {
        u.w[0] = u.w[1] = 0;
        return u.d;
    }
    /* Canonical inputs skip this loop.  Unnormalized inputs use the
       same modulo-exponent normalization as the old subtraction. */
    while (!(hi & DF_NORM27)) {
        hi = (hi << 1) | (lo >> 34);
        lo = (lo << 1) & DF_LOW35;
        exp -= 1UL << 27;
    }
    hi |= exp & (0377UL << 27);
    if (!negative) {
        hi = ~hi + (lo == 0);
        lo = (-lo & DF_LOW35) | DF_SIGN;
    }
    u.w[0] = hi;
    u.w[1] = lo;
    return u.d;
}
