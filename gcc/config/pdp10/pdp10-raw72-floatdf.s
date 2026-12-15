; Raw 72-bit integer to DF conversion.
; Separate ABI member; never use for normalized 71-bit integers.
; AC1:2 full raw magnitude, normalized by LSHC; all discarded bits
; participate in nearest-even rounding. Floating layout is unchanged.
	.text
	.globl __floatundidf
__floatundidf:
	SETZ 7,
	JRST %Lfd72_entry
	.globl __floatdidf
__floatdidf:
	MOVEI 7,1
%Lfd72_entry:
	PUSH 17,3
	PUSH 17,4
	PUSH 17,5
	PUSH 17,6
	MOVE 3,1
	IOR 3,2
	JUMPE 3,%Lfd72_zero
	JUMPE 7,%Lfd72_unsigned
	JUMPL 1,%Lfd72_abs
	SETZ 7,
	JRST %Lfd72_unsigned
%Lfd72_abs:
	MOVN 1,1
	SKIPE 2
	 SUBI 1,1
	MOVN 2,2
%Lfd72_unsigned:
	MOVEI 3,0110
%Lfd72_normalize:
	TLNE 1,0400000
	 JRST %Lfd72_mantissa
	LSHC 1,1
	SOJA 3,%Lfd72_normalize
%Lfd72_mantissa:
	MOVE 4,1
	LSH 4,-011
	MOVE 5,1
	ANDI 5,0777
	LSH 5,032
	MOVE 6,2
	LSH 6,-012
	IOR 5,6
; Ten lost low bits: guard bit9 and sticky bits8..0.
	MOVE 6,2
	ANDI 6,01777
	SUBI 6,01000
	JUMPL 6,%Lfd72_pack
	JUMPE 6,%Lfd72_tie
	JRST %Lfd72_round
%Lfd72_tie:
	TRNE 5,1
	 JRST %Lfd72_round
	JRST %Lfd72_pack
%Lfd72_round:
	ADDI 5,1
	TLNE 5,0400000
	 JRST %Lfd72_carry
	JRST %Lfd72_pack
%Lfd72_carry:
	AND 5,[0377777777777]
	ADDI 4,1
	MOVE 6,4
	LSH 6,-033
	JUMPE 6,%Lfd72_pack
	MOVE 4,[0400000000]
	AOS 3
%Lfd72_pack:
	ADDI 3,0200
	LSH 3,033
	IOR 4,3
	MOVE 1,4
	MOVE 2,5
	JUMPE 7,%Lfd72_done
; Two's-complement the whole D-format 71-bit pair, not each word.
	SETCA 1,1
	SETCA 2,2
	AND 2,[0377777777777]
	ADDI 2,1
	TLNE 2,0400000
	 ADDI 1,1
	AND 2,[0377777777777]
	TLO 2,0400000
	JRST %Lfd72_done
%Lfd72_zero:
	SETZ 1,
	SETZ 2,
%Lfd72_done:
	POP 17,6
	POP 17,5
	POP 17,4
	POP 17,3
	popj 17,
