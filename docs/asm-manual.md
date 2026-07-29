<div class="cover">
<div class="cover-pub">DELTEC ENTERPRISES LLC</div>
<div class="cover-title">CP/M ASSEMBLER (ASM)<br>USER'S GUIDE</div>
<div class="cover-copy">COPYRIGHT (c) 2026<br>DELTEC ENTERPRISES LLC</div>
</div>

<div class="notice">

Copyright (c) 2026 by Deltec Enterprises LLC. All rights reserved. No part of
this publication may be reproduced, transmitted, transcribed, stored in a
retrieval system, or translated into any language or computer language, in any
form or by any means, electronic, mechanical, magnetic, optical, chemical,
manual, or otherwise, without the prior written permission of Deltec
Enterprises LLC.

<div class="notice-head">Disclaimer</div>

Deltec Enterprises LLC makes no representations or warranties with respect to
the contents hereof and specifically disclaims any implied warranties of
merchantability or fitness for any particular purpose. Further, Deltec
Enterprises LLC reserves the right to revise this publication and to make
changes from time to time in the content hereof without obligation to notify
any person of such revision or changes.

<div class="notice-head">Compatibility</div>

ASM assembles Intel 8080 source programs into Intel HEX object files and is
designed to reproduce the behavior of the CP/M assembler, version 2.0, exactly.
Except for the way the assembler is started on a modern operating system
(Section 1 and Appendix A), the language, the listing, and the object output
described in this guide are those of ASM version 2.0.

</div>

<div class="toc">

<div class="toc-title">Table of Contents</div>

<div class="toc-cols"><span class="toc-h">Section</span><span class="toc-h">Page</span></div>

<div class="toc-line l0"><span>1.  INTRODUCTION</span><span class="pg">1</span></div>
<div class="toc-line l0"><span>2.  PROGRAM FORMAT</span><span class="pg">3</span></div>
<div class="toc-line l0"><span>3.  FORMING THE OPERAND</span><span class="pg">5</span></div>
<div class="toc-line l1"><span>3.1.  Labels</span><span class="pg">5</span></div>
<div class="toc-line l1"><span>3.2.  Numeric Constants</span><span class="pg">5</span></div>
<div class="toc-line l1"><span>3.3.  Reserved Words</span><span class="pg">6</span></div>
<div class="toc-line l1"><span>3.4.  String Constants</span><span class="pg">6</span></div>
<div class="toc-line l1"><span>3.5.  Arithmetic and Logical Operators</span><span class="pg">7</span></div>
<div class="toc-line l1"><span>3.6.  Precedence of Operators</span><span class="pg">8</span></div>
<div class="toc-line l0"><span>4.  ASSEMBLER DIRECTIVES</span><span class="pg">9</span></div>
<div class="toc-line l1"><span>4.1.  The ORG Directive</span><span class="pg">9</span></div>
<div class="toc-line l1"><span>4.2.  The END Directive</span><span class="pg">9</span></div>
<div class="toc-line l1"><span>4.3.  The EQU Directive</span><span class="pg">10</span></div>
<div class="toc-line l1"><span>4.4.  The SET Directive</span><span class="pg">10</span></div>
<div class="toc-line l1"><span>4.5.  The IF and ENDIF Directives</span><span class="pg">10</span></div>
<div class="toc-line l1"><span>4.6.  The DB Directive</span><span class="pg">11</span></div>
<div class="toc-line l1"><span>4.7.  The DW Directive</span><span class="pg">12</span></div>
<div class="toc-line l1"><span>4.8.  The DS Directive</span><span class="pg">12</span></div>
<div class="toc-line l0"><span>5.  OPERATION CODES</span><span class="pg">13</span></div>
<div class="toc-line l1"><span>5.1.  Jumps, Calls, and Returns</span><span class="pg">13</span></div>
<div class="toc-line l1"><span>5.2.  Immediate Operand Instructions</span><span class="pg">15</span></div>
<div class="toc-line l1"><span>5.3.  Increment and Decrement Instructions</span><span class="pg">15</span></div>
<div class="toc-line l1"><span>5.4.  Data Movement Instructions</span><span class="pg">15</span></div>
<div class="toc-line l1"><span>5.5.  Arithmetic Logic Unit Operations</span><span class="pg">16</span></div>
<div class="toc-line l1"><span>5.6.  Control Instructions</span><span class="pg">17</span></div>
<div class="toc-line l0"><span>6.  ERROR MESSAGES</span><span class="pg">18</span></div>
<div class="toc-line l0"><span>7.  A SAMPLE SESSION</span><span class="pg">20</span></div>
<div class="toc-line l0"><span>APPENDIX A.  INVOCATION ON A MODERN HOST</span><span class="pg">23</span></div>

</div>

<div class="body">

# 1. INTRODUCTION

ASM reads an 8080 assembly language source file and produces 8080 machine code
in Intel HEX format together with an annotated program listing. The assembler is
started from the command line by typing

```
asm SOURCE
```

where `SOURCE` names a source file. If no file type is given, the type `.ASM` is
assumed, so `asm SORT` and `asm SORT.ASM` name the same source file. The source
file contains an 8080 assembly language program written in a format compatible
with the Intel 8080 assembler and the Processor Technology Software Package #1
assembler; ASM accepts either form.

When it starts, the assembler prints the message

```
CP/M ASSEMBLER - VER 2.0
```

and, unless output is suppressed, creates two files beside the source:

```
SOURCE.HEX
SOURCE.PRN
```

The `.HEX` file holds the machine code produced for the program in Intel HEX
format. The `.PRN` file holds an annotated listing that shows, for each source
line, the address and the generated machine code, an error flag when a line is
in error, and the original source text. Any errors detected during assembly are
also written to the console so that the listing need not be examined to discover
whether errors are present.

The destinations of the two output files can be controlled with command line
options:

```
asm SOURCE[.asm] [-o OUT.hex] [-l OUT.prn | --list-console]
                 [--no-hex] [--no-list] [--syntax-only] [--asm21]
```

| Option | Effect |
|--------|--------|
| `-o OUT.hex` | write the HEX file to `OUT.hex` instead of `SOURCE.HEX` |
| `-l OUT.prn` | write the listing to `OUT.prn` instead of `SOURCE.PRN` |
| `--list-console` | send the listing to the console instead of to a file |
| `--no-hex` | do not generate the HEX file |
| `--no-list` | do not generate the listing file |
| `--syntax-only` | generate neither output file (a fast check of program syntax) |
| `--asm21` | apply the ASM 2.1 corrections to the `IF` and `SET` directives (see Sections 4.4 and 4.5) |

> **The one difference from CP/M ASM 2.0 is here.** Under CP/M the assembler was
> started as `ASM filename.p1p2p3`, where the three-letter group named the disk
> drives holding the source, HEX, and listing files. A modern operating system
> has no CP/M drives, so ASM replaces that group with the file options shown
> above. For compatibility the original three-letter form is still accepted; it
> is described in Appendix A. Everything else in this guide -- the source
> language, the listing, and the object file -- is identical to CP/M ASM 2.0.

# 2. PROGRAM FORMAT

An assembly language program acceptable to ASM is a sequence of statements of the
form

```
line#   label   operation   operand   ;comment
```

where any or all of the fields may be absent in a particular statement. A
statement is terminated by a carriage return and line feed, or by the character
`!`, which the assembler treats as an end of line. Because `!` acts as a logical
end of line, several statements may be written on one physical line by
separating them with `!` characters.

The **line#** is an optional decimal integer that represents the source line
number. It is allowed for compatibility with the Processor Technology format and
is ignored by the assembler wherever it appears.

The **label** field takes the form

```
identifier
```

or

```
identifier:
```

and is optional except where a particular statement requires it. An identifier
is a sequence of alphanumeric characters whose first character is alphabetic.
Identifiers may be up to sixteen characters long; characters beyond the
sixteenth are not significant. Upper and lower case are equivalent: lower case
letters are treated as upper case. The dollar sign `$` may be embedded in an
identifier to improve readability and is ignored, so that `long$name` and
`longname` denote the same identifier. The colon following the identifier in a
label is optional, for compatibility between the Intel and Processor Technology
conventions. The following are all valid labels:

```
x      xy     long$name
x:     yx1:   longer$named$data:
X1Y2   X1x2   x234$567$8901$23456:
```

The **operation** field contains either an assembler directive (a pseudo
operation) or an 8080 machine operation code. The directives and machine
operation codes are described in Sections 4 and 5.

The **operand** field generally contains an expression formed from constants and
labels combined by arithmetic and logical operators. Expressions are described
in full in Section 3.

The **comment** field contains arbitrary text following a `;` character and
continues to the next real or logical end of line. Comments are read, listed,
and otherwise ignored by the assembler. For compatibility with the Processor
Technology assembler, a statement that begins with `*` in column one is also
treated as a comment; it is listed and ignored. (The Processor Technology
assembler ignored characters following the operand field, which is ambiguous
under the Intel convention because arbitrary expressions are permitted there. A
program that relied on that behavior to introduce comments must be edited to
place a `;` before such text.)

An assembly language program is a sequence of statements of the form above,
terminated optionally by an `END` statement. All statements following `END` are
ignored by the assembler.

# 3. FORMING THE OPERAND

The operand field is used by nearly every statement, so its form is described
before the directives and operation codes that consume it. Expressions in the
operand field are built from simple operands -- labels, numeric constants,
reserved words, and one- or two-character string constants -- combined by
arithmetic and logical operators and by parentheses. The assembler evaluates
each expression as assembly proceeds.

All expression arithmetic is performed at assembly time as sixteen-bit unsigned
computation. Thus `-1` is computed as `0 - 1`, producing `0FFFFH` (all ones). An
expression must produce a value that fits the operation code in which it is used.
If a value is required to fit in a single byte -- for example, in an immediate
add -- the high-order eight bits of the expression must be zero. As a result
`ADI -1` produces an error, because `-1` becomes `0FFFFH`, which cannot be
represented in eight bits, while `ADI (-1) AND 0FFH` is accepted, because the
`AND` clears the high-order bits. The restrictions on each value are given with
the individual instructions.

## 3.1. Labels

A label is an identifier that appears on a statement. The value assigned to a
label depends on the kind of statement it precedes. If the label occurs on a
statement that generates machine code or reserves storage -- for example, a `MOV`
instruction or a `DS` directive -- the label is given the value of the program
address it labels. If the label precedes an `EQU` or `SET` directive, it is
given the value that results from evaluating the operand field. Except for a
label defined by `SET`, an identifier may label only one statement.

When a label appears in an operand field, the assembler substitutes its value.
That value may then be combined with other operands and operators to form the
complete operand.

## 3.2. Numeric Constants

A numeric constant is a sixteen-bit value in one of several bases. The base, or
radix, of the constant is given by a trailing radix indicator:

| Indicator | Radix |
|-----------|-------|
| `B` | binary (base 2) |
| `O` | octal (base 8) |
| `Q` | octal (base 8) |
| `D` | decimal (base 10) |
| `H` | hexadecimal (base 16) |

`Q` is an alternate indicator for octal, because the letter `O` is easily
confused with the digit `0`. A numeric constant that ends without a radix
indicator is taken to be decimal.

A constant is a sequence of digits valid for its radix, followed by an optional
radix indicator. Binary constants contain the digits `0` and `1`; octal
constants contain the digits `0` through `7`; decimal constants contain the
decimal digits; and hexadecimal constants contain the decimal digits together
with the letters `A` (10), `B` (11), `C` (12), `D` (13), `E` (14), and `F` (15).
A hexadecimal constant must begin with a decimal digit so that it is not
mistaken for an identifier; a leading `0` always suffices. A constant must fit
in sixteen bits; a longer value is truncated on the right. As with identifiers,
an embedded `$` is permitted for readability, and a lower-case radix letter is
translated to upper case. The following are all valid numeric constants:

```
1234    1234D   1100B   1111$0000$1111$0000B
1234H   0FFEH   3377O   33$77$22Q
3377o   0fe3h   1234d   0ffffh
```

## 3.3. Reserved Words

Several character sequences have predefined meanings in the operand field. The
names of the 8080 registers, when encountered, produce the values shown:

| Name | Value | | Name | Value |
|:----:|:-----:|-|:----:|:-----:|
| A | 7 | | L | 5 |
| B | 0 | | M | 6 |
| C | 1 | | SP | 6 |
| D | 2 | | PSW | 6 |
| E | 3 | | | |
| H | 4 | | | |

As with identifiers, lower-case names have the same values as their upper-case
equivalents. A machine instruction mnemonic may also be used in the operand
field, where it evaluates to its internal opcode. For an instruction whose
operand becomes part of its bit pattern -- for example, `MOV A,B` -- the value of
the mnemonic is the bit pattern of the instruction with zeros in the optional
fields, so that `MOV` produces `40H`.

When the symbol `$` occurs in the operand field on its own -- that is, not
embedded within an identifier or numeric constant -- its value is the address of
the next instruction to be generated, not counting the instruction in the
current logical line.

## 3.4. String Constants

A string constant is a sequence of ASCII characters enclosed in apostrophes.
A string must lie entirely within one physical line, so `!` may appear within a
string, and may be up to sixty-four characters long. An apostrophe is included
in a string by writing it twice; the two apostrophes become one when read by the
assembler. In most contexts a string is restricted to one or two characters --
the `DB` directive (Section 4.6) is the exception, where a full string may be
used. A one-character string has the value of the ASCII code of its character.

For a two-character string, the first character becomes the low-order byte and
the second character becomes the high-order byte, so that `'AB'` has the value
`4241H`. The value of a character is its ASCII code; there is no case
translation within a string, so both upper- and lower-case characters may be
represented, but only graphic (printing) ASCII characters are allowed. The
following are valid strings:

```
'A'     'AB'    'ab'    'c'
''''    'a'''   ''''''  '"'
'Walla Walla Wash.'
'She said ''Hello'' to me.'
'I said "Hello" to her.'
```

## 3.5. Arithmetic and Logical Operators

Simple operands may be combined in ordinary algebraic notation using any
combination of properly formed operands, operators, and parenthesized
subexpressions. The operators recognized in the operand field are:

| Operator | Meaning |
|----------|---------|
| `a + b` | unsigned arithmetic sum of `a` and `b` |
| `a - b` | unsigned arithmetic difference of `a` and `b` |
| `+ b` | unary plus (produces `b`) |
| `- b` | unary minus (identical to `0 - b`) |
| `a * b` | unsigned magnitude multiplication of `a` and `b` |
| `a / b` | unsigned magnitude division of `a` by `b` |
| `a MOD b` | remainder after `a / b` |
| `NOT b` | logical inverse of `b` (each bit is complemented), a sixteen-bit value |
| `a AND b` | bit-by-bit logical AND of `a` and `b` |
| `a OR b` | bit-by-bit logical OR of `a` and `b` |
| `a XOR b` | bit-by-bit logical exclusive OR of `a` and `b` |
| `a SHL b` | the value of `a` shifted left by `b` bits, with zero fill |
| `a SHR b` | the value of `a` shifted right by `b` bits, with zero fill |

In each case, `a` and `b` are simple operands -- labels, numeric constants,
reserved words, and one- or two-character strings -- or fully parenthesized
subexpressions such as

```
10+20        10h+37Q      L1 /3        (L2+4) SHR 3
('a' and 5fh) + '0'       ('B'+B) OR (PSW+M)
(1+(2+c)) shr (A-(B+1))
```

All computation is performed as sixteen-bit unsigned arithmetic, so `-1` is
computed as `0 - 1`, yielding `0FFFFH`. The result of an expression must fit the
operation code in which it is used. If `ADI -1` is written, the high-order bits
of `-1` (which is `0FFFFH`) are not zero, so an error is reported; `ADI (-1) AND
0FFH` is accepted because `AND` zeroes the high-order bits.

## 3.6. Precedence of Operators

As a convenience, ASM assumes that operators have a relative precedence of
application, so that expressions may be written without nested parentheses. The
resulting expression has assumed parentheses defined by that precedence. The
groups below are listed from highest precedence to lowest; operators applied
first appear first. Operators in the same group have equal precedence and are
applied from left to right as they are encountered:

```
*  /  MOD  SHL  SHR
-  +
NOT
AND
OR  XOR
```

Thus the expressions on the left below are interpreted by the assembler as the
fully parenthesized expressions on the right:

```
a * b + c                    (a * b) + c
a + b * c                    a + (b * c)
a MOD b * c SHL d            ((a MOD b) * c) SHL d
a OR b AND NOT c + d SHL e   a OR (b AND (NOT (c + (d SHL e))))
```

Balanced parenthesized subexpressions may always be used to override the assumed
parentheses. An unparenthesized expression is well formed only if the expression
that results from inserting the assumed parentheses is well formed.

# 4. ASSEMBLER DIRECTIVES

Assembler directives set labels to particular values during the assembly,
control conditional assembly, reserve storage, and specify starting addresses in
the program. Each directive is written as a pseudo operation in the operation
field of a statement. The directives are:

| Directive | Purpose |
|-----------|---------|
| `ORG` | set the program or data origin |
| `END` | end the program, with an optional start address |
| `EQU` | numeric equate (permanent) |
| `SET` | numeric set (reassignable) |
| `IF` | begin conditional assembly |
| `ENDIF` | end conditional assembly |
| `DB` | define data bytes |
| `DW` | define data words |
| `DS` | define storage area |

## 4.1. The ORG Directive

The `ORG` statement takes the form

```
label   ORG   expression
```

where `label` is an optional program label and `expression` is a sixteen-bit
value formed from operands defined before the `ORG`. The assembler begins
generating machine code at the location given by the expression. Any number of
`ORG` statements may appear in a program; the assembler does not check that
`ORG` regions do not overlap. An optional label is given the value of the `ORG`
expression. Most programs written for the CP/M system begin with

```
ORG   100H
```

which causes code generation to begin at the base of the transient program area.

## 4.2. The END Directive

The `END` statement is optional. If present, it must be the last statement of
the program; all subsequent statements are ignored. The two forms are

```
label   END
label   END   expression
```

where the label is again optional. In the first form the assembly stops and the
default program start address is taken to be `0000`. In the second form the
expression is evaluated and becomes the program start address, which is recorded
in the final record of the HEX file. Most CP/M programs therefore end with

```
END   100H
```

giving a start address of `100H`, the base of the transient program area.

## 4.3. The EQU Directive

The `EQU` (equate) statement is used to define a name for a particular value.
Its form is

```
label   EQU   expression
```

where the label must be present and must not label any other statement. The
assembler evaluates the expression and assigns its value to the identifier in
the label field. The name is usually chosen to describe the value in a more
readable way, and it is then used throughout the program to parameterize a
function. Suppose, for example, that a Teletype receives data on one input port
and sends data on the next port in sequence. The equates

```
TTYBASE EQU 10H     ;BASE PORT NUMBER FOR TTY
TTYIN   EQU TTYBASE ;TTY DATA IN
TTYOUT  EQU TTYBASE+1 ;TTY DATA OUT
```

let the program access the Teletype as

```
IN  TTYIN   ;READ TTY DATA TO REG-A
...
OUT TTYOUT  ;WRITE DATA TO TTY FROM REG-A
```

which is more readable than using absolute port numbers. If the ports later move
to `7FH`, only the first statement need change to

```
TTYBASE EQU 7FH     ;BASE PORT NUMBER FOR TTY
```

and the program can be reassembled with no other change.

## 4.4. The SET Directive

The `SET` statement is similar to `EQU` and takes the form

```
label   SET   expression
```

except that the label may occur on other `SET` statements in the program. The
expression is evaluated and becomes the current value associated with the label.
An `EQU` defines a label with a single, permanent value, while a `SET` defines a
value that is valid from the current `SET` statement to the next `SET` of the
same label. `SET` is most often used to control conditional assembly.

> **ASM 2.0 note.** Genuine ASM 2.0 has a defect in the `SET` directive: the
> *first* time a symbol is assigned with `SET`, the assembler stores the value 0
> rather than the value of the expression. Every later `SET` of that symbol
> stores the correct value. If such a symbol is used in a conditional assembly
> expression before it is assigned a second time, the first and second passes can
> disagree and a phase error results. ASM faithfully reproduces this behavior by
> default; the `--asm21` option corrects it so that the first `SET` stores the
> proper value.

## 4.5. The IF and ENDIF Directives

The `IF` and `ENDIF` statements delimit a range of statements that are to be
included in or excluded from the assembly. The form is

```
IF  expression
    statement#1
    statement#2
    ...
    statement#n
ENDIF
```

When the `IF` statement is encountered, the assembler evaluates the expression
following `IF`; all operands in the expression must be defined ahead of the `IF`
statement. If the expression is non-zero, statements 1 through *n* are assembled;
if the expression is zero, the statements are listed but not assembled.
Conditional assembly is often used to write a single generic program that
includes several run-time environments, with only the relevant portion selected
for a particular assembly. The following segment, for example, assembles for
either a Teletype or a CRT console by choosing a value for `TTY` before the
assembly begins:

```
TRUE    EQU 0FFFFH  ;DEFINE VALUE OF TRUE
FALSE   EQU NOT TRUE ;DEFINE VALUE OF FALSE
;
TTY     EQU TRUE    ;TRUE IF TTY, FALSE IF CRT
;
TTYBASE EQU 10H     ;BASE OF TTY I/O PORTS
CRTBASE EQU 20H     ;BASE OF CRT I/O PORTS
        IF  TTY     ;ASSEMBLE RELATIVE TO TTYBASE
CONIN   EQU TTYBASE ;CONSOLE INPUT
CONOUT  EQU TTYBASE+1 ;CONSOLE OUTPUT
        ENDIF
;
        IF  NOT TTY ;ASSEMBLE RELATIVE TO CRTBASE
CONIN   EQU CRTBASE ;CONSOLE INPUT
CONOUT  EQU CRTBASE+1 ;CONSOLE OUTPUT
        ENDIF
        ...
        IN  CONIN   ;READ CONSOLE DATA
        ...
        OUT CONOUT  ;WRITE CONSOLE DATA
```

Here the program assembles for a Teletype based at port `10H`. Changing the one
statement to `TTY EQU FALSE` assembles instead for a CRT based at port `20H`.

> **ASM 2.0 note.** Although this manual describes the `IF` expression as
> non-zero for true, genuine ASM 2.0 in fact tests only the least significant bit
> of the expression: a value is true when bit 0 is one and false when bit 0 is
> zero, ignoring the upper fifteen bits. An even, non-zero condition such as
> `IF 2` is therefore treated as false. ASM reproduces this behavior by default;
> the `--asm21` option performs the full sixteen-bit test described above, so any
> non-zero value is true.

## 4.6. The DB Directive

The `DB` directive defines and initializes storage in single-precision (byte)
units. Its form is

```
label   DB   e#1, e#2, ..., e#n
```

where each `e` is either an expression that evaluates to an eight-bit value (the
high-order eight bits must be zero) or an ASCII string of length no greater than
sixty-four characters. There is no practical limit on the number of items on a
single source line. The expressions are evaluated and placed sequentially into
the machine code file following the last program address. The characters of a
string are placed into memory beginning with the first and ending with the last.
A string of more than two characters may not be used as an operand in a larger
expression; such strings must stand alone between the commas. There is no case
translation within a string. An optional label references the data area. Valid
`DB` statements are

```
data:   DB  0,1,2,3,4,5
        DB  data and 0ffh,5,377Q,1+2+3+4
signon: DB  'please type your name',cr,lf,0
        DB  'AB' SHR 8, 'C', 'DE' AND 7FH
```

## 4.7. The DW Directive

The `DW` directive is like `DB` except that it initializes storage in
double-precision (two-byte) words. Its form is

```
label   DW   e#1, e#2, ..., e#n
```

where each `e` is an expression that evaluates to a sixteen-bit result. Strings
of one or two characters are allowed, but longer strings are not. In every case
the storage is laid out in the order used by the 8080 processor: the least
significant byte of the value is stored first, followed by the most significant
byte. Examples are

```
doub:   DW  0ffefh, doub+4, signon-$, 255+255
        DW  'a', 5, 'ab', 'CD', 6 shl 8 or 11b
```

## 4.8. The DS Directive

The `DS` directive reserves an area of uninitialized memory. Its form is

```
label   DS   expression
```

where the label is optional. The assembler resumes code generation after the
area reserved by the `DS`, so the statement above has the same effect as

```
label:  EQU $              ;LABEL VALUE IS CURRENT CODE LOCATION
        ORG $+expression   ;MOVE PAST RESERVED AREA
```

# 5. OPERATION CODES

Operation codes form the principal part of an assembly language program and
appear in the operation field of a statement. ASM accepts all of the standard
Intel 8080 mnemonics; the exact encodings are given in the Intel *8080 Assembly
Language Programming Manual*. A label is optional on each instruction and, if
present, takes the value of the instruction address immediately before the
instruction is issued. The individual operators are listed briefly in the
sections that follow. In each case:

| Notation | Meaning |
|----------|---------|
| `e3` | a three-bit value in the range 0-7, which may be one of the predefined registers A, B, C, D, E, H, L, M, SP, or PSW |
| `e8` | an eight-bit value in the range 0-255 |
| `e16` | a sixteen-bit value in the range 0-65535 |

Each of `e3`, `e8`, and `e16` may itself be formed from an arbitrary combination
of operands and operators. In some cases the operand is restricted to particular
values within the allowable range; these cases are noted as they occur. Each
operation code is listed below in its most general form, with a specific example,
a short explanation, and any special restrictions.

## 5.1. Jumps, Calls, and Returns

The jump, call, and return instructions have several forms that test the
condition flags of the 8080 CPU:

| General form | Example | Explanation |
|--------------|---------|-------------|
| `JMP e16` | `JMP L1` | Jump unconditionally to label |
| `JNZ e16` | `JNZ L2` | Jump on non-zero condition |
| `JZ e16` | `JZ 100H` | Jump on zero condition |
| `JNC e16` | `JNC L1+4` | Jump on no carry |
| `JC e16` | `JC L3` | Jump on carry |
| `JPO e16` | `JPO $+8` | Jump on parity odd |
| `JPE e16` | `JPE L4` | Jump on parity even |
| `JP e16` | `JP GAMMA` | Jump on positive result |
| `JM e16` | `JM A1` | Jump on minus |
| `CALL e16` | `CALL S1` | Call subroutine unconditionally |
| `CNZ e16` | `CNZ S2` | Call on non-zero flag |
| `CZ e16` | `CZ 100H` | Call on zero flag |
| `CNC e16` | `CNC S1+4` | Call on no carry |
| `CC e16` | `CC S3` | Call on carry set |
| `CPO e16` | `CPO $+8` | Call on parity odd |
| `CPE e16` | `CPE S4` | Call on parity even |
| `CP e16` | `CP GAMMA` | Call on positive result |
| `CM e16` | `CM B1$C2` | Call on minus flag |
| `RST e3` | `RST 0` | Programmed restart, equivalent to `CALL 8*e3` but a one-byte call |
| `RET` | `RET` | Return from subroutine |
| `RNZ` | `RNZ` | Return on non-zero flag |
| `RZ` | `RZ` | Return on zero flag |
| `RNC` | `RNC` | Return on no carry |
| `RC` | `RC` | Return on carry set |
| `RPO` | `RPO` | Return on parity odd |
| `RPE` | `RPE` | Return on parity even |
| `RP` | `RP` | Return on positive result |
| `RM` | `RM` | Return on minus flag |

## 5.2. Immediate Operand Instructions

These instructions load registers or memory with constant values, or perform
immediate arithmetic and logical operations on the accumulator (register A):

| General form | Example | Explanation |
|--------------|---------|-------------|
| `MVI e3,e8` | `MVI B,255` | Move immediate data to A, B, C, D, E, H, L, or M (memory) |
| `ADI e8` | `ADI 1` | Add immediate operand to A without carry |
| `ACI e8` | `ACI 0FFH` | Add immediate operand to A with carry |
| `SUI e8` | `SUI L+3` | Subtract from A without borrow |
| `SBI e8` | `SBI L AND 11B` | Subtract from A with borrow |
| `ANI e8` | `ANI $ AND 7FH` | Logical AND of A with immediate data |
| `XRI e8` | `XRI 1111$0000B` | Logical exclusive OR of A with immediate data |
| `ORI e8` | `ORI L AND 1+1` | Logical OR of A with immediate data |
| `CPI e8` | `CPI 'a'` | Compare A with immediate data (like `SUI`, but A is not changed) |
| `LXI e3,e16` | `LXI B,100H` | Load extended immediate to a register pair (`e3` is B, D, H, or SP) |

## 5.3. Increment and Decrement Instructions

These instructions increment or decrement single- and double-precision
registers:

| General form | Example | Explanation |
|--------------|---------|-------------|
| `INR e3` | `INR E` | Single-precision increment of A, B, C, D, E, H, L, or M |
| `DCR e3` | `DCR A` | Single-precision decrement of A, B, C, D, E, H, L, or M |
| `INX e3` | `INX SP` | Double-precision increment of a register pair (B, D, H, or SP) |
| `DCX e3` | `DCX B` | Double-precision decrement of a register pair (B, D, H, or SP) |

## 5.4. Data Movement Instructions

These instructions move data between the CPU and memory:

| General form | Example | Explanation |
|--------------|---------|-------------|
| `MOV e3,e3` | `MOV A,B` | Move data to the left register from the right register (one of A, B, C, D, E, H, L, or M); `MOV M,M` is not allowed |
| `LDAX e3` | `LDAX B` | Load A from the address in a register pair (`e3` is B or D) |
| `STAX e3` | `STAX D` | Store A at the address in a register pair (`e3` is B or D) |
| `LHLD e16` | `LHLD L1` | Load H and L directly from location `e16` |
| `SHLD e16` | `SHLD L5+x` | Store H and L directly to location `e16` |
| `LDA e16` | `LDA GAMMA` | Load A from address `e16` |
| `STA e16` | `STA X3-5` | Store A at address `e16` |
| `POP e3` | `POP PSW` | Load a register pair from the stack (B, D, H, or PSW) |
| `PUSH e3` | `PUSH B` | Store a register pair onto the stack (B, D, H, or PSW) |
| `IN e8` | `IN 0` | Load A from input port `e8` |
| `OUT e8` | `OUT 255` | Send data from A to output port `e8` |
| `XTHL` | `XTHL` | Exchange the top of the stack with H and L |
| `PCHL` | `PCHL` | Fill the program counter with H and L |
| `SPHL` | `SPHL` | Fill the stack pointer with H and L |
| `XCHG` | `XCHG` | Exchange the D and E pair with the H and L pair |

## 5.5. Arithmetic Logic Unit Operations

These instructions act on the accumulator to perform arithmetic and logical
operations:

| General form | Example | Explanation |
|--------------|---------|-------------|
| `ADD e3` | `ADD B` | Add the register given by `e3` to A without carry |
| `ADC e3` | `ADC L` | Add the register to A with carry |
| `SUB e3` | `SUB H` | Subtract the register from A without carry |
| `SBB e3` | `SBB 2` | Subtract the register from A with carry |
| `ANA e3` | `ANA 1+1` | Logical AND of the register with A |
| `XRA e3` | `XRA A` | Logical exclusive OR of the register with A |
| `ORA e3` | `ORA B` | Logical OR of the register with A |
| `CMP e3` | `CMP H` | Compare the register with A |
| `DAA` | `DAA` | Decimal adjust A after an arithmetic operation |
| `CMA` | `CMA` | Complement the bits of A |
| `STC` | `STC` | Set the carry flag to 1 |
| `CMC` | `CMC` | Complement the carry flag |
| `RLC` | `RLC` | Rotate A left, setting carry from the high-order bit |
| `RRC` | `RRC` | Rotate A right, setting carry from the low-order bit |
| `RAL` | `RAL` | Rotate A left through the carry |
| `RAR` | `RAR` | Rotate A right through the carry |
| `DAD e3` | `DAD B` | Double-precision add a register pair to H and L (B, D, H, or SP) |

## 5.6. Control Instructions

The four remaining instructions control the processor:

| General form | Example | Explanation |
|--------------|---------|-------------|
| `HLT` | `HLT` | Halt the 8080 processor |
| `DI` | `DI` | Disable the interrupt system |
| `EI` | `EI` | Enable the interrupt system |
| `NOP` | `NOP` | No operation |

# 6. ERROR MESSAGES

When ASM detects an error in a statement, it places a single-character flag in
the leftmost position of that line in the listing. The line in error is also
echoed to the console, so the listing need not be examined to learn whether
errors are present. Only the first error found on a line is flagged. The error
codes are:

| Code | Meaning |
|:----:|---------|
| `D` | Data error: an element in a data statement cannot be placed in the specified data area |
| `E` | Expression error: the expression is ill formed and cannot be computed at assembly time |
| `L` | Label error: a label cannot appear in this context (it may be a duplicate label) |
| `N` | Not implemented: a feature reserved for a future assembler (for example, macros) is recognized but flagged |
| `O` | Overflow: the expression is too complicated -- too many pending operators -- to compute; simplify it |
| `P` | Phase error: a label does not have the same value on two successive passes through the program |
| `R` | Register error: the value given as a register is not compatible with the operation code |
| `V` | Value error: an operand in the expression is improperly formed |
| `C` | Comma error: a comma expected between operands is missing |
| `S` | Statement error: the statement or its operand field is not correctly structured |
| `B` | Balance error: an `IF` reached the end of the file with no matching `ENDIF` |
| `U` | Undefined symbol: a symbol referenced in an expression is not defined |

Several messages are printed on the console for terminal error conditions:

| Message | Cause |
|---------|-------|
| `NO SOURCE FILE PRESENT` | the named source file does not exist |
| `NO DIRECTORY SPACE` | an output file could not be created |
| `SOURCE FILE NAME ERROR` | the source file name is improperly formed |
| `SOURCE FILE READ ERROR` | the source file cannot be read properly |
| `OUTPUT FILE WRITE ERROR` | an output file cannot be written (most likely the disk is full) |
| `CANNOT CLOSE FILES` | an output file cannot be closed (the medium may be write protected) |
| `SYMBOL TABLE OVERFLOW` | the program defines more symbols than the assembler can hold |

# 7. A SAMPLE SESSION

This section shows a complete assembly of a small program. The source file
`SORT.ASM` implements a simple exchange sort. It is assembled by typing

```
asm SORT.ASM
```

The assembler prints its banner and, on completion, the next free address, the
symbol-table use factor, and a message reporting the end of the assembly:

```
CP/M ASSEMBLER - VER 2.0
017A
000H USE FACTOR
END OF ASSEMBLY
```

The use factor reports symbol-table occupancy as a fraction of the space
available for symbols. Under CP/M that space ran from the end of the assembler
image up to the base of the operating system, so the figure depended on how much
memory the machine had. A modern host has no such fixed memory map, so the
metric has no meaning and the use factor is always reported as `000H` (see
Appendix A). The next free address and the end-of-assembly message are
unaffected.

Two files are produced beside the source: the listing `SORT.PRN` and the object
file `SORT.HEX`. The listing shows, for each source line, the machine-code
location, the generated machine code, and the original source line. Where a
label is defined by `EQU`, the computed value appears in the address field
followed by `=`. The `DS` and `END` lines show an address but generate no code
bytes.

```
                ;	SORT PROGRAM IN CP/M ASSEMBLY LANGUAGE
                ;	START AT THE BEGINNING OF THE TRANSIENT PROGRAM AREA
 0100           	ORG	100H
                ;
 0100 216401    SORT:	LXI	H,SW		;ADDRESS SWITCH TOGGLE
 0103 3601      	MVI	M,1		;SET TO 1 FOR FIRST ITERATION
 0105 216501    	LXI	H,I		;ADDRESS INDEX
 0108 3600      	MVI	M,0		;I = 0
                ;
                ;	COMPARE I WITH ARRAY SIZE
 010A 216501    COMP:	LXI	H,I		;ADDRESS INDEX
 010D 7E        	MOV	A,M		;A REGISTER = I
 010E FE09      	CPI	N-1		;CY SET IF I < (N-1)
 0110 DA2601    	JC	CONT		;CONTINUE THIS PASS IF I < N-1
                ;
                ;	END OF ONE PASS THROUGH DATA
 0113 216401    	LXI	H,SW		;CHECK FOR ZERO SWITCHES
 0116 7EB7CA2501	MOV	A,M! ORA A! JZ DONE	;STOP IF NO SWITCHES THIS PASS
 011B 3600      	MVI	M,0		;CLEAR SWITCH COUNT FOR NEXT PASS
 011D 2165013600	LXI	H,I! MVI M,0		;I = 0 AND START THE PASS OVER
 0122 C30A01    	JMP	COMP
 0125 FF        DONE:	RST	7		;GO TO THE DEBUGGER INSTEAD OF RETURN
                ;
                ;	CONTINUE THIS PASS: FORM AV(I) - AV(I+1)
 0126 216501    CONT:	LXI	H,I		;GET INDEX
 0129 5E1600    	MOV	E,M! MVI D,0		;DE = I
 012C 216601    	LXI	H,AV		;BASE OF ARRAY
 012F 1919      	DAD	D! DAD D		;HL -> AV(I) LOW BYTE
 0131 4E2346    	MOV	C,M! INX H! MOV B,M	;BC = AV(I)  (C LOW, B HIGH)
 0134 23        	INX	H		;HL -> LOW BYTE OF AV(I+1)
 0135 7996      	MOV	A,C! SUB M		;LOW ORDER SUBTRACT
 0137 23        	INX	H		;HL -> HIGH BYTE OF AV(I+1)
 0138 789E      	MOV	A,B! SBB M		;HIGH ORDER SUBTRACT WITH BORROW
 013A FA5D01    	JM	INCI		;AV(I) < AV(I+1): ALREADY IN ORDER
 013D CA5D01    	JZ	INCI		;AV(I) = AV(I+1): NO SWAP NEEDED
                ;	FALL THROUGH TO SWAP WHEN AV(I) > AV(I+1)
                ;
                ;	SWAP AV(I) AND AV(I+1); COUNT ONE SWITCH
 0140 216501    SWAP:	LXI	H,I		;RECOMPUTE ADDRESS OF AV(I)
 0143 5E1600    	MOV	E,M! MVI D,0		;DE = I
 0146 2166011919	LXI	H,AV! DAD D! DAD D	;HL -> AV(I) LOW BYTE
 014B 4E2346    	MOV	C,M! INX H! MOV B,M	;BC = AV(I)
 014E 23        	INX	H		;HL -> AV(I+1) LOW BYTE
 014F 5E2356    	MOV	E,M! INX H! MOV D,M	;DE = AV(I+1)
 0152 702B71    	MOV	M,B! DCX H! MOV M,C	;AV(I+1) := OLD AV(I)
 0155 2B72      	DCX	H! MOV M,D		;HL -> AV(I) HIGH; AV(I) := OLD AV(I+1)
 0157 2B73      	DCX	H! MOV M,E
 0159 21640134  	LXI	H,SW! INR M		;COUNT THE SWITCH
                ;
 015D 21650134  INCI:	LXI	H,I! INR M		;I = I + 1
 0161 C30A01    	JMP	COMP
                ;
                ;	DATA DEFINITION SECTION
 0164 00        SW:	DB	0		;RESERVE SPACE FOR SWITCH COUNT
 0165           I:	DS	1		;SPACE FOR INDEX
 0166 050064001EAV:	DW	5,100,30,50,20,7,1000,300,100,-32767
 000A =         N	EQU	($-AV)/2	;COMPUTE N INSTEAD OF PREDEFINING
 017A           	END
```

The object file `SORT.HEX` contains the machine code in Intel HEX format. Each
record begins with `:`, followed by the record length, the load address, the
record type, the data bytes, and a checksum. The final record is a zero-length
record whose address field carries the program start address from the `END`
statement (here `0000`, since `END` has no operand):

```
:10010000216401360121650136002165017EFE0969
:10011000DA26012164017EB7CA2501360021650176
:100120003600C30A01FF2165015E16002166011930
:10013000194E234623799623789EFA5D01CA5D0104
:100140002165015E160021660119194E2346235EC2
:100150002356702B712B722B73216401342165019E
:0501600034C30A010098
:10016600050064001E00320014000700E8032C019D
:0401760064000180A0
:0000000000
```

# APPENDIX A. INVOCATION ON A MODERN HOST

Under CP/M the assembler was started with a command of the form

```
ASM filename.p1p2p3
```

in which `filename.ASM` was the source file and the three letters `p1`, `p2`,
and `p3` named the disk drives that held the source file, received the HEX file,
and received the listing file, respectively. A modern operating system has no
CP/M drives, so ASM replaces the drive-letter group with ordinary file
arguments and options. This is the only difference between ASM and CP/M ASM 2.0;
the source language, the listing, and the object file are unchanged.

The everyday command line is

```
asm SOURCE[.asm] [-o OUT.hex] [-l OUT.prn | --list-console]
                 [--no-hex] [--no-list] [--syntax-only]
```

Assembling `asm foo.asm` writes `foo.HEX` and `foo.PRN` beside the source. The
options were listed in Section 1.

For compatibility, the original three-letter parameter form is still accepted:

```
asm NAME[.pbz]
```

Because a modern host has no drives, the drive letters `p1` and the drive
letters of `p2` and `p3` are accepted but ignored; only the special letters
retain meaning. In the original notation:

| Parameter | Original values | Handling by ASM |
|-----------|-----------------|-----------------|
| `p1` | `A`..`Y` | drive holding the source; accepted and ignored |
| `p2` | `A`..`Y` | drive to receive the HEX file; accepted and ignored |
| `p2` | `Z` | skip generation of the HEX file (as `--no-hex`) |
| `p3` | `A`..`Y` | drive to receive the listing; accepted and ignored |
| `p3` | `X` | send the listing to the console (as `--list-console`) |
| `p3` | `Z` | skip generation of the listing file (as `--no-list`) |

Thus the original `ASM X.BZZ`, which took the source from drive B and skipped
both output files for a fast syntax check, corresponds to `--syntax-only`.

One console figure also loses its meaning on a modern host. The `USE FACTOR`
line reported the symbol table's size as a fraction of the memory between the
end of the assembler and the base of CP/M, so its value tracked the machine's
RAM size. With no CP/M memory map to measure against, ASM reports the use factor
as `000H`. The end-of-assembly address and message are computed exactly as
before.

</div>
