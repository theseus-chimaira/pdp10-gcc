/* Software PDP-10 D-format addition and subtraction.
   Copyright (C) 2026 Free Software Foundation, Inc.

   PDP-10 DFmode has 62 bits of precision and a copied sign bit in the
   continuation word.  PDP-6 and KA10 long floating formats are not the
   same representation, so these routines deliberately use only integer
   word operations and are valid for the oldest pdp10-dec-none baseline.

   The arithmetic result bits follow PDP-10 exponent-field behavior on
   range overflow/underflow: the final exponent is stored modulo 8 bits.
   Hardware also reports floating overflow/underflow in processor status;
   a C libgcc helper has no portable interface for setting those flags.  */

typedef unsigned int uword_t;

#define DF_SIGN 0400000000000UL
#define DF_LOW35 0377777777777UL
#define DF_FRAC27 0777777777UL
#define DF_GUARD_MASK 0377UL
#define DF_GUARD_HALF 0200UL
#define DF_NORM_BIT 0100000000000UL
#define DF_CARRY_BIT 0200000000000UL

struct u72_pair {
    uword_t hi;
    uword_t lo;
};

union df_words {
    double d;
    uword_t w[2];
};

double __adddf3(double, double);
double __subdf3(double, double);

static int
pair_cmp(const struct u72_pair *a, const struct u72_pair *b)
{
    if (a->hi < b->hi)
        return -1;
    if (a->hi > b->hi)
        return 1;
    if (a->lo < b->lo)
        return -1;
    if (a->lo > b->lo)
        return 1;
    return 0;
}

static void
pair_add(struct u72_pair *a, const struct u72_pair *b)
{
    uword_t old;
    uword_t carry;
    old = a->lo;
    a->lo += b->lo;
    carry = a->lo < old;
    a->hi += b->hi;
    if (carry)
        a->hi += 1U;
}

static void
pair_sub(struct u72_pair *a, const struct u72_pair *b)
{
    uword_t borrow;
    borrow = a->lo < b->lo;
    a->lo -= b->lo;
    a->hi -= b->hi;
    if (borrow)
        a->hi -= 1U;
}

static int
decode_df(double d, struct u72_pair *m, int *exp)
{
    union df_words u;
    uword_t hi;
    uword_t lo;
    uword_t mh;
    int sign;

    u.d = d;
    hi = u.w[0];
    lo = u.w[1];
    if (hi == 0 && lo == 0) {
        m->hi = 0;
        m->lo = 0;
        *exp = 0;
        return 0;
    }
    sign = (hi & DF_SIGN) != 0;
    if (sign) {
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
    *exp = (int)((hi >> 27) & 0377U);
    mh = hi & DF_FRAC27;
    /* The 62-bit magnitude has eight guard bits appended.  Pack
       directly instead of shifting the pair eight times. */
    m->hi = (mh << 7) | (lo >> 28);
    m->lo = lo << 8;
    /* Normalize before alignment, not just after the operation.
       Otherwise cancellation of noncanonical inputs can lose bits
       which are significant at the smaller result's exponent. */
    if ((m->hi | m->lo) == 0)
        return 0;
    while (!(m->hi & DF_NORM_BIT)) {
        m->hi = (m->hi << 1) | (m->lo >> 35);
        m->lo <<= 1;
        --*exp;
    }
    return sign ? -1 : 1;
}

static void
align_right(struct u72_pair *m, int count)
{
    uword_t hi = m->hi;
    uword_t lo = m->lo;
    uword_t lost;

    /* A nonzero discarded suffix contributes one sticky bit.  Split
       at the physical word boundary; never shift a word by 36. */
    if (count >= 72) {
        m->hi = 0;
        m->lo = (hi | lo) != 0;
    } else if (count >= 36) {
        count -= 36;
        m->hi = 0;
        m->lo = hi >> count;
        lost = lo | (hi ^ (m->lo << count));
        m->lo |= lost != 0;
    } else if (count > 0) {
        m->hi = hi >> count;
        lost = lo ^ ((lo >> count) << count);
        m->lo = (lo >> count) | (hi << (36 - count));
        m->lo |= lost != 0;
    }
}

static double
encode_df(uword_t hi, uword_t lo, int exp, int sign)
{
    union df_words u;
    uword_t rem, mh, ml;

    if ((hi | lo) == 0) {
        u.w[0] = u.w[1] = 0;
        return u.d;
    }

    /* The sum of two 70-bit magnitudes has at most 71 bits. */
    if (hi & DF_CARRY_BIT) {
        /* Preserve the sticky bit when normalization discards another
           bit. Otherwise a value above halfway can become a false tie. */
        lo = (lo >> 1) | (hi << 35) | (lo & 1U);
        hi >>= 1;
        ++exp;
    }
    while (!(hi & DF_NORM_BIT)) {
        hi = (hi << 1) | (lo >> 35);
        lo <<= 1;
        --exp;
    }

    rem = lo & DF_GUARD_MASK;
    if (rem > DF_GUARD_HALF || (rem == DF_GUARD_HALF && (lo & 0400U))) {
        lo += 0400U;
        if (lo < 0400U)
            ++hi;
        if (hi & DF_CARRY_BIT) {
            lo = (lo >> 1) | (hi << 35);
            hi >>= 1;
            ++exp;
        }
    }

    mh = (hi >> 7) & DF_FRAC27;
    ml = ((hi << 28) | (lo >> 8)) & DF_LOW35;
    mh |= (uword_t)(exp & 0377) << 27;
    if (sign) {
        mh = ~mh + (ml == 0);
        ml = (-ml & DF_LOW35) | DF_SIGN;
    }
    u.w[0] = mh;
    u.w[1] = ml;
    return u.d;
}

static double
soft_addsub(double a, double b, int subtract)
{
    struct u72_pair ma;
    struct u72_pair mb;
    int ea;
    int eb;
    int sa;
    int sb;
    int cmp;
    struct u72_pair *result;
    int exp, sign;

    sa = decode_df(a, &ma, &ea);
    sb = decode_df(b, &mb, &eb);
    if (subtract)
        sb = -sb;
    if (sa == 0) {
        result = &mb;
        exp = eb;
        sign = sb;
    } else if (sb == 0) {
        result = &ma;
        exp = ea;
        sign = sa;
    } else {
        if (ea > eb)
            align_right(&mb, ea - eb);
        else if (eb > ea) {
            align_right(&ma, eb - ea);
            ea = eb;
        }
        exp = ea;
        result = &ma;
        sign = sa;
        if (sa == sb)
            pair_add(&ma, &mb);
        else {
            cmp = pair_cmp(&ma, &mb);
            if (cmp >= 0)
                pair_sub(&ma, &mb);
            else {
                pair_sub(&mb, &ma);
                result = &mb;
                sign = sb;
            }
        }
    }
    return encode_df(result->hi, result->lo, exp, sign < 0);
}

double
__adddf3(double a, double b)
{
    return soft_addsub(a, b, 0);
}

double
__subdf3(double a, double b)
{
    return soft_addsub(a, b, 1);
}
