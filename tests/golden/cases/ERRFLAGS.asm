	ORG	100H
	MOV	A		;C - missing comma between operands
	LXI	A,0		;R - A is not a legal register pair
	MVI	A,100H		;V - value will not fit 8 bits
	DB	100H		;D - data value will not fit a byte
	MACRO			;N - recognized but not implemented
DUP:	NOP
DUP:	NOP			;L - duplicate label
	DB	2*		;E - ill-formed expression
	DB	NOSUCH		;U - undefined symbol referenced
	AND			;S - operator word used as an operation
	IF	0		;B - IF runs to end-of-file with no ENDIF
