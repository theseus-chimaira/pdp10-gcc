; Raw 72-bit integer to SF conversion.
; Separate ABI member; never use for normalized 71-bit integers.
; AC1:2 full raw magnitude, normalized by LSHC; all discarded bits
; participate in nearest-even rounding. Floating layout is unchanged.
	.text
	.globl __floatundisf
__floatundisf:
	SETZ 7,
	JRST %Lfdsf_entry
	.globl __floatdisf
__floatdisf:
	MOVEI 7,1
%Lfdsf_entry:
	PUSH 17,3
	PUSH 17,4
	PUSH 17,5
	PUSH 17,6
	MOVE 3,1
	IOR 3,2
	JUMPE 3,%Lfdsf_zero
	JUMPE 7,%Lfdsf_unsigned
	JUMPL 1,%Lfdsf_abs
	SETZ 7,
	JRST %Lfdsf_unsigned
%Lfdsf_abs:
	MOVN 1,1
	SKIPE 2
	 SUBI 1,1
	MOVN 2,2
%Lfdsf_unsigned:
	MOVEI 3,0110
%Lfdsf_normalize:
	TLNE 1,0400000
	 JRST %Lfdsf_mantissa
	LSHC 1,1
	SOJA 3,%Lfdsf_normalize
%Lfdsf_mantissa:
; 72-bit normalized integer: AC1 high bit35 is the implicit 1.
	MOVE 4,1
	LSH 4,-011
	MOVE 5,1
	ANDI 5,0777
	SUBI 5,0400
	JUMPL 5,%Lfdsf_pack
	JUMPG 5,%Lfdsf_round
; Exactly half an SF ULP at bit8: any remaining low bit means > half.
	JUMPN 2,%Lfdsf_round
	TRNE 4,1
	 JRST %Lfdsf_round
	JRST %Lfdsf_pack
%Lfdsf_round:
	AOJ 4,
	CAME 4,[01000000000]
	 JRST %Lfdsf_pack
	LSH 4,-1
	AOJ 3,
%Lfdsf_pack:
	ADDI 3,0200
	LSH 3,033
	IOR 4,3
	MOVE 1,4
	JUMPE 7,%Lfdsf_done
	MOVNS 1
	JRST %Lfdsf_done
%Lfdsf_zero:
	SETZ 1,
%Lfdsf_done:
	POP 17,6
	POP 17,5
	POP 17,4
	POP 17,3
	popj 17,
