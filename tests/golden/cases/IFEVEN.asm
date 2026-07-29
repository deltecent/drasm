	ORG	100H
;	ASM 2.0 IF bug: only bit 0 of the condition is tested.
;	An even, nonzero condition is FALSE under 2.0 and TRUE under --asm21.
	IF	2		;bit0=0: 2.0 FALSE, 2.1 TRUE
	DB	0AAH
	ENDIF
	IF	4		;bit0=0: 2.0 FALSE, 2.1 TRUE
	DB	0BBH
	ENDIF
	IF	3		;bit0=1: TRUE in both
	DB	0CCH
	ENDIF
	DB	0EEH
	END
