; Canonical D-format to raw 72-bit integer, truncating toward zero.
; Decode the signed 71-bit floating representation, then construct
; a full raw pair. No floating arithmetic or native integer helpers.
        .text
        .globl __fixdfdi
        .globl __fixunsdfdi
__fixdfdi:
        setz 5,
        jumpge 1,%Lraw72_df_mag
        movei 5,1
        setca 1,1
        setca 2,2
        tlz 2,0400000
        addi 2,1
        tlne 2,0400000
         addi 1,1
        tlz 2,0400000
        jrst %Lraw72_df_mag
__fixunsdfdi:
        jumpl 1,%Lraw72_df_zero
        setz 5,
%Lraw72_df_mag:
        jumpe 1,%Lraw72_df_zero
        move 6,1
        lsh 6,-033
        andi 6,0377
        subi 6,0200
        jumple 6,%Lraw72_df_zero
        ; Align the 62 fraction bits at the top of a raw pair.
        and 1,[0777777777]
        lsh 1,011
        move 3,2
        tlz 3,0400000
        lsh 3,-032
        ior 1,3
        lsh 2,012
        subi 6,0110
        lshc 1,0(6)
        jumpe 5,%Lraw72_df_done
        movn 1,1
        skipe 2
         subi 1,1
        movn 2,2
%Lraw72_df_done:
        popj 17,
%Lraw72_df_zero:
        setz 1,
        setz 2,
        popj 17,
