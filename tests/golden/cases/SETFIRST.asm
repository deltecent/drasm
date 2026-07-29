	ORG	100H
;	ASM 2.0 SET bug: the FIRST assignment of a SET symbol leaves its value
;	0 on the defining pass (the "already a SET?" type test fails while the
;	type is still undefined, bypassing the value expression). On the output
;	pass the symbol is already a SET, so it takes the correct value -- a
;	disagreement that surfaces as a phase error. --asm21 evaluates the first
;	SET correctly, so both passes agree and no phase error is reported.
N	SET	1
	IF	N		;defining pass 2.0: N=0 -> skip; output pass: N=1
	DB	0,0,0
	ENDIF
;	2.0: N=0 on the defining pass skips the block, so TAG is placed at 0100;
;	the output pass (N=1) assembles it and puts TAG at 0103 -> phase error 'P'.
;	--asm21: N=1 on both passes, TAG is 0103 throughout, no phase error.
TAG:	DB	0
	END
