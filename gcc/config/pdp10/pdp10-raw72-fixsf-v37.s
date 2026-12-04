; Canonical SF to raw 72-bit integer, truncating toward zero.
; Defined range only. Negative unsigned inputs return zero.
        .text
        .globl __fixsfdi
        .globl __fixunssfdi
__fixsfdi:
        setz 5,
        jumpge 1,%Lraw72_sf_mag
        movei 5,1
        movns 1
        jrst %Lraw72_sf_mag
__fixunssfdi:
        jumpl 1,%Lraw72_sf_zero
        setz 5,
%Lraw72_sf_mag:
        jumpe 1,%Lraw72_sf_zero
        move 6,1
        lsh 6,-033
        andi 6,0377
        subi 6,0201
        jumpl 6,%Lraw72_sf_zero
        subi 6,032
        move 2,1
        and 2,[0777777777]
        setz 1,
        lshc 1,0(6)
        jumpe 5,%Lraw72_sf_done
        movn 1,1
        skipe 2
         subi 1,1
        movn 2,2
%Lraw72_sf_done:
        popj 17,
%Lraw72_sf_zero:
        setz 1,
        setz 2,
        popj 17,
