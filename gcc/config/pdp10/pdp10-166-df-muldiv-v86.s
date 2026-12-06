/* Type 166 D-compatible multiply/divide, shared source, separate members.
   Copyright (C) 2026 Free Software Foundation, Inc.
   Included by libgcc1.s with exactly one L_166_* selector.
   Canonical 62-bit fractions, excess-128 exponent, copied continuation
   sign. AC1:2 and AC3:4 are operands, AC1:2 is result. AC10..15 saved.
   Round once to nearest even; exponent wraps as in portable softdf.
   Ignore redundant continuation sign on input. No static temporaries.
   Normalize finite input fractions, including noncanonical magnitudes.
   Zero fraction or zero divisor returns canonical zero.
   F1 v69 provides independent arithmetic/ABI qualification of the design. */
#if defined(L_166_muldf3)
        GLOBAL(FUNC(muldf3))
FUNC(muldf3):
#else
        GLOBAL(FUNC(divdf3))
FUNC(divdf3):
#endif
        PUSH 17,010
        PUSH 17,011
        PUSH 17,012
        PUSH 17,013
        PUSH 17,014
        PUSH 17,015
        MOVE 014,1
        XOR 014,3
        PUSHJ 17,%L166_decode
        JUMPE 1,%L166_zero
        MOVE 015,7
        EXCH 1,3
        EXCH 2,4
        PUSHJ 17,%L166_decode
        JUMPE 1,%L166_zero
        EXCH 1,3
        EXCH 2,4
#ifdef L_166_muldf3
        ADD 015,7
        SUBI 015,0200
; Four nonnegative 35-bit limb products.  AC5:6:7:10 receive the
; exact 124-bit product in radix 2^35.  Sign-bit carries are removed.
        MOVE 7,2
        MUL 7,4
        MOVE 5,1
        MUL 5,3
        MOVE 011,1
        MUL 011,4
        ADD 7,012
        TLZE 7,0400000
         ADDI 6,1
        ADD 6,011
        TLZE 6,0400000
         ADDI 5,1
        MOVE 011,2
        MUL 011,3
        ADD 7,012
        TLZE 7,0400000
         ADDI 6,1
        ADD 6,011
        TLZE 6,0400000
         ADDI 5,1
; Normalize to 70 bits, retaining eight guard bits and all sticky bits.
        SETZ 013,
        TLNN 5,1
         JRST %L166_mul_low
        MOVE 011,7
        LSH 011,-023
        ASHC 5,020
        TLZ 7,0777776
        JRST %L166_mul_sticky
%L166_mul_low:
        SETO 013,
        MOVE 011,7
        LSH 011,-022
        ASHC 5,021
        HRRZ 7,7
%L166_mul_sticky:
        IOR 6,011
        MOVE 1,7
        MOVE 2,010
#else
        SUB 015,7
        ADDI 015,0200
; Both magnitudes become normalized two-digit radix-2^35 values.
; Their low eight bits are zero, so halving the numerator is exact.
        ASHC 1,010
        ASHC 3,010
        SETZ 013,
        CAMGE 1,3
         JRST %L166_div_start
        CAMG 1,3
         CAML 2,4
          JRST %L166_div_half
        JRST %L166_div_start
%L166_div_half:
        ASHC 1,-1
        MOVEI 013,1
%L166_div_start:
        PUSHJ 17,%L166_digit
        MOVE 5,7
        PUSHJ 17,%L166_digit
        MOVE 6,7
; AC1:2 are the exact final remainder (sticky).
#endif
; AC5:6 = 70-bit normalized fraction, AC1:2 = discarded remainder.
; AC13 = exponent correction.  Round the retained top 62 bits once.
        MOVE 7,6
        ANDI 7,0377
        TRZ 6,0377
        CAIGE 7,0200
         JRST %L166_pack
        CAIE 7,0200
         JRST %L166_round_up
        IOR 1,2
        JUMPN 1,%L166_round_up
        TRNN 6,0400
         JRST %L166_pack
%L166_round_up:
        ADDI 6,0400
        TLZE 6,0400000
         ADDI 5,1
        TLZN 5,0400000
         JRST %L166_pack
        MOVE 5,[0200000000000]
        ADDI 013,1
%L166_pack:
        ADD 015,013
        ASHC 5,-010
        ANDI 015,0377
        LSH 015,033
        IOR 5,015
        JUMPGE 014,%L166_return
; Two's complement across the whole 71-bit packed value.
        MOVN 6,6
        TLZ 6,0400000
        SETCM 5,5
        SKIPN 6,6
         ADDI 5,1
        TLO 6,0400000
%L166_return:
        MOVE 1,5
        MOVE 2,6
%L166_restore:
        POP 17,015
        POP 17,014
        POP 17,013
        POP 17,012
        POP 17,011
        POP 17,010
        POPJ 17,
%L166_zero:
        SETZB 1,2
        JRST %L166_restore
; Unpack signed 71-bit word pair to positive magnitude and exponent.
; Normalize before the product/quotient algorithms, which require
; a leading one. Keep the exponent signed until final packing.
%L166_decode:
        TLZ 2,0400000
        JUMPGE 1,%L166_positive
        MOVN 2,2
        TLZ 2,0400000
        SETCM 1,1
        SKIPN 2,2
         ADDI 1,1
%L166_positive:
        MOVE 7,1
        LSH 7,-033
        ANDI 7,0377
        TLZ 1,0777000
        JUMPN 1,%L166_decode_norm
        JUMPE 2,%L166_decode_done
%L166_decode_norm:
        TLNE 1,0400
         JRST %L166_decode_done
        ASHC 1,1
        SOJA 7,%L166_decode_norm
%L166_decode_done:
        POPJ 17,
#ifdef L_166_divdf3
; One quotient digit: AC1:2 remainder < AC3:4 normalized divisor.
; Return AC7 digit, AC1:2 new remainder. AC10:12 scratch.
; Clamp the hardware estimate if the high limbs are equal; otherwise
; DIV cannot overflow. The estimate exceeds the true digit by <= 2.
%L166_digit:
        MOVE 7,1
        MOVE 010,2
        CAMGE 7,3
         JRST %L166_digit_hw
        MOVE 7,[0377777777777]
        ADD 010,3
        JRST %L166_digit_prod
%L166_digit_hw:
        DIV 7,3
%L166_digit_prod:
        MOVE 011,7
        MUL 011,4
        SUB 010,011
        MOVN 2,012
        JUMPE 2,%L166_digit_test
        SUBI 010,1
        TLZ 2,0400000
%L166_digit_test:
        JUMPGE 010,%L166_digit_done
        SUBI 7,1
        ADD 2,4
        TLZE 2,0400000
         ADDI 010,1
        ADD 010,3
        JRST %L166_digit_test
%L166_digit_done:
        MOVE 1,010
        POPJ 17,
#endif
