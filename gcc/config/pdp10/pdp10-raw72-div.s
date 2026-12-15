; Raw 72-bit integer division and remainder for the bare PDP-10 ABI.
; Assemble only for the raw-72 runtime archive, not native 71-bit.
;
; AC1:2 numerator, AC3:4 denominator, result AC1:2.
; Each low word has 36 value bits. AC numbers and constants are octal.
; AC5:6 remainder, AC7 count, AC10:11 comparison scratch.
; AC12: bit 0 selects remainder, bit 1 signed, bit 2 negate result.
; The unsigned restoring divider needs no 73rd bit: before each
; subtraction the partial remainder is bounded by the numerator prefix,
; which is at most 72 bits. ADD carry gives borrow on both Type 166
; and later CPUs by complementing the low minuend first.
;
; As in the native helper, a zero denominator returns zero for direct
; calls. C division by zero and signed MIN/-1 are undefined.

        .text
        .globl __udivdi3
        .globl __umoddi3
        .globl __divdi3
        .globl __moddi3

__udivdi3:
        push 17,12
        movei 12,0
        jrst %Lraw72_start
__umoddi3:
        push 17,12
        movei 12,1
        jrst %Lraw72_start
__divdi3:
        push 17,12
        movei 12,2
        jrst %Lraw72_start
__moddi3:
        push 17,12
        movei 12,3
%Lraw72_start:
        push 17,10
        push 17,11
        trnn 12,2
         jrst %Lraw72_unsigned
        jumpge 1,%Lraw72_den
        xori 12,4
        pushj 17,%Lraw72_neg12
%Lraw72_den:
        jumpge 3,%Lraw72_unsigned
        trnn 12,1
         xori 12,4
        movn 3,3
        skipe 4
         subi 3,1
        movn 4,4
%Lraw72_unsigned:
        jumpn 3,%Lraw72_init
        jumpe 4,%Lraw72_zero
        caie 4,1
         jrst %Lraw72_init
        ; Division by one: quotient unchanged, remainder zero.
        setz 4,
        jrst %Lraw72_done
%Lraw72_init:
        setz 5,
        setz 6,
        movei 7,0110
%Lraw72_loop:
        ; Shift next numerator bit into remainder; quotient shares
        ; the vacated low bits of the numerator.
        move 10,1
        lsh 10,-043
        lshc 1,1
        lshc 5,1
        ior 6,10

        ; Unsigned lexicographic comparison by biasing sign bits.
        move 10,5
        tlc 10,0400000
        move 11,3
        tlc 11,0400000
        camge 10,11
         jrst %Lraw72_next
        came 10,11
         jrst %Lraw72_sub
        move 10,6
        tlc 10,0400000
        move 11,4
        tlc 11,0400000
        camge 10,11
         jrst %Lraw72_next
%Lraw72_sub:
        ; Complement/add/complement gives low subtraction with
        ; CRY0 set precisely when a borrow is required.
        setcm 6,6
        jfcl 17,.+1
        add 6,4
        jcry0 .+2
         jrst .+2
        subi 5,1
        setcm 6,6
        sub 5,3
        iori 2,1
%Lraw72_next:
        sojg 7,%Lraw72_loop
        move 3,5
        move 4,6
%Lraw72_done:
        trnn 12,1
         jrst %Lraw72_sign
        move 1,3
        move 2,4
%Lraw72_sign:
        trne 12,4
         pushj 17,%Lraw72_neg12
        jrst %Lraw72_return
%Lraw72_zero:
        setz 1,
        setz 2,
%Lraw72_return:
        pop 17,11
        pop 17,10
        pop 17,12
        popj 17,

%Lraw72_neg12:
        movn 1,1
        skipe 2
         subi 1,1
        movn 2,2
        popj 17,
