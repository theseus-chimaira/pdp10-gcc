/* Type 166 D-compatible add/subtract and negate.
   Copyright (C) 2026 Free Software Foundation, Inc.
   Included by libgcc1.s with one L_166_adddf3 or L_166_negdf2.
   ADD/SUB share one member; NEG is independently extractable.
   Positive magnitudes use radix 2^35 limbs and eight guard bits.
   Exponents wrap as in the portable runtime. No static temporaries. */
#ifdef L_166_adddf3
        GLOBAL(FUNC(adddf3))
        GLOBAL(FUNC(subdf3))
FUNC(subdf3):
        SETO 0,
        JRST %L166_as_entry
FUNC(adddf3):
        SETZ 0,
%L166_as_entry:
; AC0 = sign difference, AC11 = sign of first/larger operand.
; AC7 and AC10 are the decoded signed exponent counters.
        PUSH 17,010
        PUSH 17,011
        MOVE 011,1
        XOR 0,1
        XOR 0,3
        PUSHJ 17,%L166_as_decode
        MOVE 010,7
        EXCH 1,3
        EXCH 2,4
        PUSHJ 17,%L166_as_decode
        EXCH 1,3
        EXCH 2,4
        EXCH 7,010
; Zero magnitudes need no alignment. Sort nonzero magnitudes by
; normalized exponent, then by the two positive limbs.
        JUMPN 1,%L166_as_a_nonzero
        JUMPE 3,%L166_as_zero
        JRST %L166_as_swap_zero
%L166_as_a_nonzero:
        JUMPE 3,%L166_as_pack
        CAMGE 7,010
         JRST %L166_as_swap
        CAMLE 7,010
         JRST %L166_as_align
        CAMGE 1,3
         JRST %L166_as_swap
        CAMG 1,3
         CAML 2,4
          JRST %L166_as_align
%L166_as_swap:
        EXCH 1,3
        EXCH 2,4
        EXCH 7,010
        XOR 011,0
%L166_as_align:
        SUB 010,7
        JUMPE 010,%L166_as_combine
        CAMG 010,[-0106]
         JRST %L166_as_tiny
; Keep a copy of the discarded suffix: left shift by (70-count)
; discards the retained bits. ASHC operates on 70 magnitude bits,
; ignoring the redundant continuation sign. Jam any lost bit into bit 0.
        MOVE 5,3
        MOVE 6,4
        ASHC 3,0(010)
        ADDI 010,0106
        ASHC 5,0(010)
        IOR 5,6
        JUMPE 5,%L166_as_combine
        TRO 4,1
        JRST %L166_as_combine
%L166_as_tiny:
        SETZ 3,
        MOVEI 4,1
%L166_as_combine:
        JUMPL 0,%L166_as_subtract
        ADD 2,4
        TLZE 2,0400000
         ADDI 1,1
        ADD 1,3
; The positive sum may use the 71st magnitude bit. Shift it right
; without propagating that bit as a sign, preserving discarded sticky.
        TLZE 1,0400000
         JRST %L166_as_carry
        JRST %L166_as_round
%L166_as_carry:
        MOVE 5,2
        ASHC 1,-1
        TLO 1,0200000
        TRNE 5,1
         TRO 2,1
        ADDI 7,1
        JRST %L166_as_round
%L166_as_subtract:
; Sorted first magnitude is never smaller, including after alignment.
        CAMGE 2,4
         SUBI 1,1
        SUB 2,4
        TLZ 2,0400000
        SUB 1,3
        MOVE 5,1
        IOR 5,2
        JUMPE 5,%L166_as_zero
%L166_as_norm:
        TLNE 1,0200000
         JRST %L166_as_round
        ASHC 1,1
        SOJA 7,%L166_as_norm
%L166_as_round:
; Round once to nearest even. Inexact alignment cannot require more
; than one left normalization shift; eight guard bits retain the tie
; and sticky distinction. Exact cancellation has no discarded suffix.
        MOVE 5,2
        ANDI 5,0377
        TRZ 2,0377
        CAIGE 5,0200
         JRST %L166_as_pack
        CAIE 5,0200
         JRST %L166_as_up
        TRNN 2,0400
         JRST %L166_as_pack
%L166_as_up:
        ADDI 2,0400
        TLZE 2,0400000
         ADDI 1,1
        TLZN 1,0400000
         JRST %L166_as_pack
        TLO 1,0200000
        ADDI 7,1
%L166_as_pack:
        ASHC 1,-010
        ANDI 7,0377
        LSH 7,033
        IOR 1,7
        JUMPGE 011,%L166_as_return
        SETCM 1,1
        MOVN 2,2
        TLZ 2,0400000
        SKIPN 2,2
         ADDI 1,1
        TLO 2,0400000
%L166_as_return:
        POP 17,011
        POP 17,010
        POPJ 17,
%L166_as_swap_zero:
        MOVE 1,3
        MOVE 2,4
        MOVE 7,010
        XOR 011,0
        JRST %L166_as_pack
%L166_as_zero:
        SETZB 1,2
        JRST %L166_as_return
; Decode one 71-bit packed operand to a normalized 70-bit magnitude
; and signed exponent. For a zero fraction return two zero words.
%L166_as_decode:
        TLZ 2,0400000
        JUMPGE 1,%L166_as_positive
        SETCM 1,1
        MOVN 2,2
        TLZ 2,0400000
        SKIPN 2,2
         ADDI 1,1
%L166_as_positive:
        MOVE 7,1
        LSH 7,-033
        ANDI 7,0377
        TLZ 1,0777000
        ASHC 1,010
        JUMPN 1,%L166_as_decode_norm
        JUMPE 2,%L166_as_decode_done
%L166_as_decode_norm:
        TLNE 1,0200000
         JRST %L166_as_decode_done
        ASHC 1,1
        SOJA 7,%L166_as_decode_norm
%L166_as_decode_done:
        POPJ 17,
#endif

#ifdef L_166_negdf2
        GLOBAL(FUNC(negdf2))
FUNC(negdf2):
; Decode magnitude, normalize arbitrary nonzero fraction, then emit
; the opposite sign. Uses only call-clobbered ACs, no local stack.
        MOVE 3,1
        TLZ 2,0400000
        JUMPGE 1,%L166_neg_positive
        SETCM 1,1
        MOVN 2,2
        TLZ 2,0400000
        SKIPN 2,2
         ADDI 1,1
%L166_neg_positive:
        MOVE 4,1
        LSH 4,-033
        ANDI 4,0377
        TLZ 1,0777000
        JUMPN 1,%L166_neg_norm
        JUMPE 2,%L166_neg_done
%L166_neg_norm:
        TLNE 1,0400
         JRST %L166_neg_pack
        ASHC 1,1
        SOJA 4,%L166_neg_norm
%L166_neg_pack:
        ANDI 4,0377
        LSH 4,033
        IOR 1,4
        JUMPL 3,%L166_neg_done
        SETCM 1,1
        MOVN 2,2
        TLZ 2,0400000
        SKIPN 2,2
         ADDI 1,1
        TLO 2,0400000
%L166_neg_done:
        POPJ 17,
#endif
