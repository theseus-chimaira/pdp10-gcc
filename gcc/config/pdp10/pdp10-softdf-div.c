/* Software PDP-10 D-format division.
   Copyright (C) 2026 Free Software Foundation, Inc.

   A PDP-10 DF value occupies two 36-bit words and has 62 bits of
   precision.  This implementation uses restoring binary division over
   two 36-bit words and therefore requires no KI10-or-later floating
   instructions and no wider integer type.  */

typedef unsigned int uword_t;

#define DF_SIGN 0400000000000UL
#define DF_LOW35 0377777777777UL
#define DF_FRAC27 0777777777UL

struct df_parts {
    uword_t hi;
    uword_t lo;
    int exp;
    int sign;
};

union df_words {
    double d;
    uword_t w[2];
};

double __divdf3(double, double);

static void
negate_df(uword_t *hi, uword_t *lo)
{
    *hi = ~*hi;
    *lo = ~*lo;
    *lo &= DF_LOW35;
    *lo += 1U;
    if (*lo & DF_SIGN) {
        *lo &= DF_LOW35;
        *hi += 1U;
    } else {
        *lo &= DF_LOW35;
    }
    *lo |= DF_SIGN;
}

static int
decode_parts(double d, struct df_parts *p)
{
    union df_words u;
    uword_t hi;
    uword_t lo;
    uword_t mh;

    u.d = d;
    hi = u.w[0];
    lo = u.w[1];
    if (hi == 0 && lo == 0) {
        p->hi = 0;
        p->lo = 0;
        p->exp = 0;
        p->sign = 0;
        return 0;
    }

    p->sign = (hi & DF_SIGN) != 0;
    if (p->sign) {
        hi = ~hi;
        lo = ~lo;
        lo &= DF_LOW35;
        lo += 1U;
        if (lo & DF_SIGN) {
            lo &= DF_LOW35;
            hi += 1U;
        } else {
            lo &= DF_LOW35;
        }
    } else {
        lo &= DF_LOW35;
    }

    p->exp = (int)((hi >> 27) & 0377U);
    mh = hi & DF_FRAC27;
    /* The arithmetic kernels require a normalized magnitude.  A
       zero fraction is zero independently of its exponent/sign bits.
       Do not wrap the exponent until the final result is packed. */
    if ((mh | lo) == 0)
        return 0;
    while (!(mh & 0400000000UL)) {
        mh = (mh << 1) | (lo >> 34);
        lo = (lo << 1) & DF_LOW35;
        --p->exp;
    }
    p->hi = mh >> 1;
    p->lo = lo | ((mh & 1U) << 35);
    return 1;
}

static double
encode_parts(uword_t hi, uword_t lo, int exp, int sign)
{
    union df_words u;
    uword_t mh;

    mh = (hi << 1) | (lo >> 35);
    u.w[0] = ((uword_t)(exp & 0377) << 27) | (mh & DF_FRAC27);
    u.w[1] = lo & DF_LOW35;
    if (sign)
        negate_df(&u.w[0], &u.w[1]);
    return u.d;
}

double
__divdf3(double a, double b)
{
    struct df_parts pa;
    struct df_parts pb;
    uword_t rh, rl, dh, dl;
    uword_t qh, ql;
    uword_t old;
    int count;
    int exp;
    int sign;

    if (!decode_parts(a, &pa) || !decode_parts(b, &pb)) {
        /* Zero numerator returns zero.  As before, zero denominator
           returns zero because the freestanding helper has no portable
           interface for reporting the hardware floating divide check. */
        union df_words z;
        z.w[0] = 0;
        z.w[1] = 0;
        return z.d;
    }

    rh = pa.hi;
    rl = pa.lo;
    dh = pb.hi;
    dl = pb.lo;
    qh = 0;
    ql = 0;
    exp = pa.exp - pb.exp + 128;
    sign = pa.sign ^ pb.sign;
    count = 62;

    /* Normalize the quotient to 62 significant bits.  The unsigned
       two-word remainder is strictly less than the denominator after
       each subtraction; doubling it fits in at most 63 bits.  No
       redundant sign bit belongs in these internal full-width words. */
    if (rh > dh || (rh == dh && rl >= dl)) {
        old = rl;
        rl -= dl;
        rh -= dh + (old < dl);
        ql = 1;
        --count;
        ++exp;
    }

    while (count-- > 0) {
        rh = (rh << 1) | (rl >> 35);
        rl <<= 1;
        qh = (qh << 1) | (ql >> 35);
        ql <<= 1;
        if (rh > dh || (rh == dh && rl >= dl)) {
            old = rl;
            rl -= dl;
            rh -= dh + (old < dl);
            ql |= 1U;
        }
    }

    /* Compare twice the exact remainder for round-to-nearest-even.
       Propagate a low-word carry into the high word before checking
       for the one possible rounding-induced normalization step. */
    rh = (rh << 1) | (rl >> 35);
    rl <<= 1;
    if (rh > dh || (rh == dh && (rl > dl || (rl == dl && (ql & 1U))))) {
        ++ql;
        if (ql == 0)
            ++qh;
        if (qh & (1U << 26)) {
            ql = (ql >> 1) | ((qh & 1U) << 35);
            qh >>= 1;
            ++exp;
        }
    }

    return encode_parts(qh, ql, exp, sign);
}
