	TITLE abort
	; Export a callable library symbol, not a program entry point.
	.globl abort

abort:
	HALT
	JRST abort
	END
