# drasm — Digital Research CP/M Assembler (ASM) Build Specification

A cross-platform (macOS / Linux) reimplementation of the Digital Research CP/M
assembler (`ASM`) as documented in **Chapter 4 of the CP/M Reference Manual**
(Digital Research, 1976–1978). Source manual: `SC-CPM.pdf` (in this directory),
Chapter 4 = internal pages 3-97 through 3-122.

The assembler translates 8080 assembly source into 8080 machine code in **Intel
HEX** format, plus an annotated listing. Source format is compatible with the
Intel 8080 assembler and the Processor Technology Software Package #1 assembler.

> **Authoritative source available.** The original Digital Research `ASM`
> assembler source (8080 assembly, **VER 1.4**) is at
> `/Users/patrick/iCloud/AltairGIT/cpm22src/cpm2/AS*.ASM`, with the linked
> binary `ASM.COM` alongside. Where the manual is ambiguous or informal, **the
> source is authoritative** and `ASM.COM` (run under an 8080/CP/M emulator) is
> the golden reference for byte-exact output. §§10–16 below document everything
> extracted from that source — the exact opcode bytes, operator priorities,
> error codes, HEX/PRN formats, and the two-pass architecture — and note where
> the source disagrees with the manual. **Build against §§10–16; use §§1–9 for
> narrative context.**

---

## 1. Invocation & Command Line

Original CP/M usage:

```
ASM filename            ; assembles filename.ASM
ASM filename.parms      ; assembles with 3-letter parameter control
```

- The assembler assumes a source file `filename.ASM` on disk.
- On start it prints: `CP/M ASSEMBLER VER n.n`
- Two output files are produced:
  - `filename.HEX` — machine code in **Intel HEX** format.
  - `filename.PRN` — annotated listing: generated machine code, error flags,
    and source lines. Errors also go to the console.

### The `parms` field — `filename.p1p2p3`

Three single-letter drive/destination controls:

| Param | Values | Meaning |
|-------|--------|---------|
| `p1`  | `A`..`Y` | disk holding the source file |
| `p2`  | `A`..`Y` | disk to receive the `.HEX` file |
|       | `Z`      | **skip** generation of the HEX file |
| `p3`  | `A`..`Y` | disk to receive the `.PRN` file |
|       | `X`      | send listing to the console |
|       | `Z`      | **skip** generation of the PRN file |

Examples:
- `ASM X.AAA` — source, hex, print all on disk A (equivalent to `ASM X`).
- `ASM X.ABX` — source from A, hex to B, listing to console.
- `ASM X.BZZ` — source from B, skip hex and print (fast syntax check).

### drasm CLI mapping (recommendation)

Modern host has no CP/M drives. Map to conventional flags while preserving
semantics:

```
drasm SOURCE.asm [-o OUT.hex] [-l OUT.prn | --list-console] [--no-hex] [--no-list] [--syntax-only]
```

- Default outputs: `SOURCE.hex` and `SOURCE.prn` next to the source.
- `--no-hex` ≙ `p2=Z`; `--no-list` ≙ `p3=Z`; `--list-console` ≙ `p3=X`.
- `--syntax-only` ≙ `.BZZ` (skip both outputs).
- Accept `.ASM`/`.asm`; default extension `.ASM` if none given.

---

## 2. Statement / Program Format

A program is a sequence of statements:

```
line#   label   operation   operand   ;comment
```

Any or all fields may be absent. Rules:

- Each statement is terminated by CR/LF **or** by the character `!` (treated as
  an end-of-line), so multiple statements may share one physical line.
- **`line#`** — optional decimal integer (Processor Technology compatibility).
  ASM **ignores** it if present.
- **`label`** — form `identifier` or `identifier:` (trailing colon optional).
  Optional except where a directive requires it (EQU, SET, MACRO-N/A).
- **`operation`** — an assembler directive (pseudo-op) or an 8080 opcode.
- **`operand`** — an expression (see §3). Present as required by the operation.
- **`comment`** — begins with `;`, runs to the next real/logical end-of-line;
  read, listed, otherwise ignored.
- Statements end optionally with an `END` statement; anything after `END` is
  ignored.

### Processor Technology `*` comments (compatibility quirk)

A statement beginning with `*` in **column one** is treated as a comment
(listed and ignored). The Processor Technology assembler ignored characters
after the operand field was scanned — because Intel allows arbitrary
expressions there, ASM is ambiguous in that case; programs relying on that
side effect must be edited to put a `;` before such trailing fields.

### Labels / identifiers

- Sequence of alphanumerics; **first character must be alphabetic**.
- Max **16 characters** significant.
- Embedded `$` is allowed and **ignored** (readability only), e.g.
  `long$named$data` == `longnameddata`.
- **Case-insensitive**: lower case is treated as upper case.
- Trailing `:` in the label position is optional.

Valid labels (all equivalent groupings shown in manual):
`x`, `x:`, `xy`, `yx1:`, `X1Y2`, `X1x2`, `long$name`, `longer$named$data:`,
`x234$567$8901$23456:`.

Label value assignment:
- Label on a code-generating statement (e.g. `MOV`) or `DS` → gets the current
  **program address** (location counter).
- Label on `EQU`/`SET` → gets the **evaluated operand value**.
- Except for `SET`, an identifier may label **only one** statement.

---

## 3. Forming the Operand (Expressions)

Expressions consist of simple operands (labels, numeric constants, reserved
words, 1–2 char string constants) combined with arithmetic/logical operators
and parentheses.

- **All computation is 16-bit unsigned, at assembly time.** e.g. `-1` = `0-1`
  = `0FFFFH`.
- The result must fit the operation code that uses it. For a byte-immediate
  (e.g. `ADI`), the high 8 bits must be zero → `ADI -1` is an **error** (V),
  but `ADI (-1) AND 0FFH` is accepted.
- When a label appears in an operand its value is substituted.

### Numeric constants

16-bit value with a trailing **radix indicator**:

| Suffix | Radix |
|--------|-------|
| `B` | binary (base 2) |
| `O` or `Q` | octal (base 8) — `Q` preferred (O vs 0 confusion) |
| `D` | decimal (base 10) |
| `H` | hexadecimal (base 16) |

- No suffix → **decimal**.
- Hex constants **must begin with a decimal digit** (leading `0` if needed) to
  disambiguate from identifiers, e.g. `0FFEH`, `0FE3H`.
- Digits must be valid for the radix; `$` may be embedded for readability.
- Radix letter is upcased if given in lower case.
- Must fit 16 bits, else truncated on the right.

Valid: `1234  1234D  1100B  1111$0000$1111$0000B  1234H  0FFEH  3377O
33$77$22Q  3377o  0fe3h  1234d  0ffffh`.

### Reserved words (register/operand names)

When encountered in an operand these produce fixed values:

| Name | Value | | Name | Value |
|------|-------|-|------|-------|
| A | 7 | | H | 4 |
| B | 0 | | L | 5 |
| C | 1 | | M | 6 |
| D | 2 | | SP | 6 |
| E | 3 | | PSW | 6 |

- Case-insensitive.
- Machine instruction mnemonics used in an operand evaluate to their **internal
  opcode**: e.g. `MOV` in operand context = the instruction bit pattern with
  zeros in the optional fields → `MOV` produces `40H`.
- **`$`** in the operand (not embedded in an identifier/number) = the **address
  of the next instruction to generate**, not counting the instruction in the
  current logical line.

### String constants

- Sequence of ASCII chars enclosed in apostrophes `'...'`.
- Must fit within the current physical line (so `!` can appear inside strings).
- Max **64 characters**.
- A literal apostrophe = **two** apostrophes `''` → one `'`.
- In expression context, string length is restricted to **1 or 2 chars**
  (DB is the exception, allowing full strings):
  - 1 char → 8-bit value = ASCII code.
  - 2 chars → 16-bit value; **first char = high byte, second = low byte**.
- No case translation inside strings. Only graphic (printing) ASCII allowed.
- Parity bit is reset (0) for stored string characters.

Valid: `'A'  'AB'  'ab'  'c'  ''''  'a'''  ''''''  'Walla Walla Wash.'
'She said "Hello" to me.'`

### Arithmetic & logical operators

| Operator | Meaning |
|----------|---------|
| `a + b` | unsigned sum |
| `a - b` | unsigned difference |
| `+ b` | unary plus |
| `- b` | unary minus (`0 - b`) |
| `a * b` | unsigned multiply |
| `a / b` | unsigned integer divide |
| `a MOD b` | remainder of `a / b` |
| `NOT b` | 16-bit bitwise complement |
| `a AND b` | bitwise AND |
| `a OR b` | bitwise OR |
| `a XOR b` | bitwise XOR |
| `a SHL b` | shift `a` left by `b`, zero fill |
| `a SHR b` | shift `a` right by `b`, zero fill |

Operands are simple operands or fully-parenthesized subexpressions. Examples:
`10+20`, `10h+37Q`, `L1 / 3`, `(L2+4) SHR 3`, `('a' and 5fh) + '0'`,
`('B'+B) OR (PSW+M)`, `(1+(2+c)) shr (A-(B+1))`.

### Precedence (highest first)

```
*  /  MOD  SHL  SHR
-  +                     (binary)
NOT
AND
OR  XOR
```

Same-line operators are equal precedence, applied **left to right**. Unary
`+`/`-` bind as shown. Parentheses override. Examples:

```
a * b + c              → (a * b) + c
a + b * c              → a + (b * c)
a MOD b * c SHL d      → ((a MOD b) * c) SHL d
a OR b AND NOT c + d SHL e → a OR (b AND (NOT (c + (d SHL e))))
```

---

## 4. Assembler Directives (Pseudo-Ops)

| Directive | Purpose |
|-----------|---------|
| `ORG` | set program/data origin |
| `END` | end of program, optional start address |
| `EQU` | numeric equate (permanent) |
| `SET` | numeric set (reassignable) |
| `IF` | begin conditional assembly |
| `ENDIF` | end conditional assembly |
| `DB` | define data bytes |
| `DW` | define data words |
| `DS` | define storage (reserve) |

### ORG — `label ORG expression`

- `expression` is a 16-bit value from operands defined **prior** to the ORG.
- Sets the location counter; code generation continues there.
- Any number of ORGs allowed; overlap is **not** checked.
- Optional label gets the ORG expression value.
- Typical: `ORG 100H` (base of CP/M transient program area).

### END — `label END` or `label END expression`

- Optional; if present must be the **last** statement (rest ignored).
- No expression → default start address `0000`.
- With expression → that becomes the program **start address**, written into
  the last record of the Intel HEX file.
- Typical: `END 100H`.

### EQU — `label EQU expression`

- Label **required**, must not label any other statement.
- Assigns evaluated expression to the identifier (single, permanent value).
- Operand must be defined before use.
- **Redefinition (write-once violation):** re-`EQU`-ing a symbol is last-wins on
  value; the earlier line is flagged `P` and 2.0 prints a **fixed constant**
  `010CH` (an internal artifact, constant across ORG/value) in that line's
  address field instead of its computed value. The final definition prints its
  real value. (Golden `EQUREDEF`; milestone-8 finding.)

### SET — `label SET expression`

- Like EQU but the label **may be reassigned** on later SET statements.
- Value is valid from this SET until the next SET of that label.
- Commonly used to control conditional assembly.
- **2.0 SET bug (reproduced by default; fixed under `--asm21`)**: the *first*
  assignment of a symbol via SET stores **0** instead of the evaluated
  expression, because the "already a SET?" type check fails while the type is
  still undefined and the value-expression path is bypassed. Later SETs (and the
  output pass, where the type is already SET) store the correct value — so a
  SET referenced by a conditional before its second assignment yields a phase
  error. Mike Douglas's ASM 2.1 patch NOPs the offending call (`1DB2h C4→3A`);
  `--asm21` selects the fixed behavior. See `do_set` in `src/assembler.c` and
  golden `SETFIRST`.

### IF / ENDIF

```
IF expression
  statement#1
  ...
  statement#n
ENDIF
```

- `expression` operands must all be defined ahead of the IF.
- Non-zero → statements 1..n are **assembled**.
- Zero → statements are **listed but not assembled**.
- **2.0 IF bug (reproduced by default; fixed under `--asm21`)**: genuine 2.0
  tests only **bit 0** of the expression (an 8080 `RAR`/`JC`), so the upper 15
  bits are ignored and an even non-zero condition such as `IF 2` is treated as
  false. Mike Douglas's ASM 2.1 patch replaces the test with a full 16-bit
  non-zero test (`1D4Fh 1F DA → B4 C2`, i.e. `ORA H`/`JNZ`); `--asm21` selects
  it. See `do_if` in `src/assembler.c` and golden `IFEVEN`.
- Used for "generic" programs selecting run-time variants. IFs may be used with
  EQU/SET-defined flags (e.g. `TRUE EQU 0FFFFH`, `FALSE EQU NOT TRUE`).
- (Nesting behavior not explicitly specified in Ch.4; implement single-level as
  documented, and treat nesting conservatively — see §8.)

### DB — `label DB e#1, e#2, ..., e#n`

- Each `e` is either an 8-bit expression (**high 8 bits must be 0**) or an
  ASCII string (≤ 64 chars).
- Unlimited number of expressions per (logical) line; placed sequentially into
  code following the last program address.
- Strings > 2 chars cannot be operands in complex expressions — they must stand
  alone between commas.
- No lower→upper translation in strings; parity bit reset.
- Optional label references the data area.

Examples:
```
data:   DB  0,1,2,3,4,5
        DB  data and 0ffh,5,377Q,1+2+3+4
signon: DB  'please type your name',cr,lf,0
        DB  'AB' SHR 8, 'C', 'DE' AND 7FH
```

### DW — `label DW e#1, ..., e#n`

- Double-precision (2-byte) words. Each expression → 16-bit result.
- Strings limited to 1–2 chars (longer disallowed).
- **Little-endian**: least significant byte stored first, then most significant
  (consistent with 8080).

Examples:
```
doub:   DW  0ffefh, doub+4, signon-$, 255+255
        DW  'a', 5, 'ab', 'CD', 6 shl 8 or 11b
```

### DS — `label DS expression`

- Reserves an uninitialized area of `expression` bytes.
- Code generation resumes **after** the reserved area.
- Equivalent to:
  ```
  label: EQU $              ; label = current location
         ORG  $ + expression ; move past reserved area
  ```

---

## 5. 8080 Operation Codes

ASM accepts all standard Intel 8080 mnemonics (see *Intel 8080 Assembly Language
Programming Manual* for exact encodings). Operand notation used below:

- `e3` — 3-bit register/operand value 0–7 (one of A,B,C,D,E,H,L,M,SP,PSW).
- `e8` — 8-bit value 0–255.
- `e16` — 16-bit value 0–65535.

Labels on any instruction take the instruction's address.

### Jumps, Calls, Returns (condition-flag forms)

```
JMP  e16     JNZ  e16     JZ   e16     JNC  e16     JC   e16
JPO  e16     JPE  e16     JP   e16     JM   e16
CALL e16     CNZ  e16     CZ   e16     CNC  e16     CC   e16
CPO  e16     CPE  e16     CP   e16     CM   e16
RST  e3      (= CALL 8*e3, one-byte call)
RET  RNZ  RZ  RNC  RC  RPO  RPE  RP  RM
```

### Immediate operand instructions

```
MVI  e3,e8   ; move immediate to A,B,C,D,E,H,L, or M(memory)
ADI  e8      ACI  e8      SUI  e8      SBI  e8
ANI  e8      XRI  e8      ORI  e8      CPI  e8
LXI  e3,e16  ; e3 ∈ {B,D,H,SP}
```

### Increment / decrement

```
INR  e3   ; e3 ∈ {A,B,C,D,E,H,L,M}
DCR  e3   ; e3 ∈ {A,B,C,D,E,H,L,M}
INX  e3   ; e3 ∈ {B,D,H,SP}
DCX  e3   ; e3 ∈ {B,D,H,SP}
```

### Data movement

```
MOV  e3,e3   ; MOV M,M disallowed
LDAX e3      ; e3 ∈ {B,D}
STAX e3      ; e3 ∈ {B,D}
LHLD e16     SHLD e16     LDA  e16     STA  e16
POP  e3      ; e3 ∈ {B,D,H,PSW}
PUSH e3      ; e3 ∈ {B,D,H,PSW}
IN   e8      OUT  e8
XTHL  PCHL  SPHL  XCHG
```

### Arithmetic-Logic Unit (accumulator) ops

```
ADD e3   ADC e3   SUB e3   SBB e3   ANA e3   XRA e3   ORA e3   CMP e3
         ; e3 ∈ {A,B,C,D,E,H,L}  (M allowed per 8080 too — verify vs Intel manual)
DAA  CMA  STC  CMC
RLC  RRC  RAL  RAR
DAD e3   ; e3 ∈ {B,D,H,SP}
```

### Control instructions

```
HLT   DI   EI   NOP
```

> Implementation note: encode all opcodes from the authoritative Intel 8080
> opcode table. The manual lists forms/restrictions but defers exact bit
> patterns to the Intel manual. Build a complete mnemonic → (opcode, operand
> template) table. `M` = register code 6 (memory via HL); restrictions above
> (e.g. `MOV M,M` illegal, register-pair subsets for LXI/INX/DCX/DAD/PUSH/POP)
> must be enforced with an `R` (register) error.

---

## 6. Error Messages

Single-character flags placed in the **leftmost position** of the offending
source line in the listing; the line is echoed to the console.

| Code | Meaning |
|------|---------|
| `D` | Data error — element in data statement can't be placed in the specified data area |
| `E` | Expression error — expression ill-formed, not computable at assembly time |
| `L` | Label error — label can't appear in this context (e.g. duplicate label) |
| `N` | Not implemented — recognized feature reserved for future ASM (e.g. macros), flagged |
| `O` | Overflow — expression too complicated (too many pending operators); simplify |
| `P` | Phase error — label has different values on two passes |
| `R` | Register error — value given as a register is incompatible with the opcode |
| `V` | Value error — operand in expression improperly formed |

Terminal (fatal) error messages:

| Message | Cause |
|---------|-------|
| `NO SOURCE FILE PRESENT` | source file does not exist |
| `NO DIRECTORY SPACE` | directory full (host: disk full / cannot create) |
| `SOURCE FILE NAME ERROR` | improperly formed ASM file name (e.g. `?` fields) |
| `SOURCE FILE READ ERROR` | source can't be read properly |
| `OUTPUT FILE WRITE ERROR` | output can't be written (full disk) |
| `CANNOT CLOSE FILE` | output file can't be closed (write protected) |

---

## 7. Output File Formats

### `.HEX` — Intel HEX

Standard Intel HEX records. From the sample session, data records look like:

```
:10010000214601360121470136007EFE09D2190140
:100110002146017EB7C20001FF5F16002148011979
...
:0000000000
```

Record structure: `:` `LL` `AAAA` `TT` `<data bytes>` `CC`
- `LL` = byte count, `AAAA` = load address, `TT` = record type
  (`00` data, `01` end-of-file), `CC` = two's-complement checksum.
- The **start address** from `END expression` is reflected in the final record.

### `.PRN` — annotated listing

Each line: `<addr> <generated bytes>  <original source line>`, with an error
flag column at the left when errors occur. Header/footer info observed in the
sample session:

```
CP/M ASSEMBLER - VER 1.4
<addr>  next free address / next address to assemble
<nn>H USE FACTOR   ; % of symbol/table space used, 00–FF hex (see §14)
END OF ASSEMBLY
```

- The PRN file preserves source **tab characters**.
- Machine-code location and generated bytes are shown to the left of each
  source line.

Example listing fragment (from manual sample `SORT.ASM`):

```
0100                    SORT:   ORG 100H
0100 214601     SORT:   LXI  H,SW      ;ADDRESS SWITCH TOGGLE
0103 3601               MVI  M,1       ;SET TO 1 FOR FIRST ITERATION
...
015C            N       EQU  ($-AV)/2  ;COMPUTE N INSTEAD OF PRE...
                        END
```

---

## 8. Implementation Plan (drasm)

Recommended architecture for a faithful, testable build:

1. **Two-pass assembler** (the `P` phase-error code implies at least two passes
   with a consistent symbol table).
   - Pass 1: build symbol table, resolve labels/EQU/SET, compute location
     counter, size DB/DW/DS, evaluate IF conditions.
   - Pass 2: emit bytes, produce HEX + PRN, detect phase errors (label value
     changed between passes).

2. **Lexer/tokenizer**
   - Fields: optional line#, label(:), operation, operand list, comment.
   - Statement separators: CR/LF and `!`.
   - Strings with `''` escaping; `$` stripping in identifiers/numbers; `*` in
     col 1 and `;` comments.

3. **Expression evaluator**
   - 16-bit unsigned modular arithmetic.
   - Operator precedence per §3; parentheses; unary +/-.
   - Reserved-word/register value table; mnemonic-as-value (`MOV` → 40H); `$`
     = next instruction address.
   - Range checks per consumer (e8 needs high byte 0, etc.).

4. **Directive handlers**: ORG, END, EQU, SET, IF/ENDIF, DB, DW, DS.

5. **Opcode table**: full 8080 mnemonic set with operand templates and register
   subset restrictions; enforce `R`/`V` errors.

6. **Emitters**: Intel HEX writer (records + checksum + start address) and PRN
   listing writer (address, bytes, error column, source, USE FACTOR footer).

7. **Error reporting**: single-char flags in listing + console echo; terminal
   errors for I/O.

### Deliberate limitations to preserve compatibility

- **No macros** — `MACRO`/`ENDM`/`TITLE` recognized but flagged `N` (matches
  original VER 1.4).
- Identifier significance capped at 16 chars.
- All-uppercase folding of identifiers, radix letters, register names.
- Overlap of ORG regions **not** checked (as documented).

### Questions now answered by the original source (see §§10–16)

- **ALU-op register set** — `e3` is `EXP3` (0–7), so `M` (6) is accepted; no
  register-set restriction on ADD/ADC/…/CMP. (§12, category O11.)
- **Nested `IF`** — the source does **not** track nesting depth: on a false
  `IF`, it scans forward to the **first** `ENDIF` (or EOF → `B` error). Nested
  `IF`s inside a false block are skipped as text but their `ENDIF`s are not
  counted — effectively single-level. (§13.)
- **USE FACTOR** — `(SYTOP-SYBAS) / ((SYMAX-SYBAS)/256)`, printed as 2 hex
  digits + `H USE FACTOR`. (§14.)
- **HEX record length** — up to **16** data bytes/record; a record is flushed
  early when the next byte's address is non-sequential. (§14.)

---

## 9. Reference

- `SC-CPM.pdf` in this directory — CP/M Reference Manual. Chapter 4 "CP/M
  Assembler" is internal pages **3-97 to 3-122** (PDF pages 103–129); the
  sample `SORT.ASM` session is a full worked example of source → HEX/PRN → DDT.
- Intel *8080 Assembly Language Programming Manual* — authoritative opcode
  encodings.
- **`/Users/patrick/iCloud/AltairGIT/cpm22src/cpm2/AS*.ASM`** — the original
  DRI `ASM` VER 1.4 source (7 modules) + `ASM.COM` binary. The basis for §§10–16.

---

## 10. Original Source Architecture (ASM VER 1.4)

The real assembler is 7 separately-ORG'd 8080 modules loaded contiguously from
0100H, communicating through a fixed common data area and fixed jump-table entry
points. drasm need not replicate this layout, but the module boundaries map
cleanly to components you should build.

| Module | ORG | Role |
|--------|-----|------|
| `AS0COM.ASM` | 0100H | Common data area (buffers, pointers, symbol-table anchors) + startup |
| `AS1IO.ASM` | 0200H | File I/O, source buffering, PRN writer, **Intel HEX writer** |
| `AS2SCAN.ASM` | 1100H | Lexer/scanner: tokenize, number conversion, `$` stripping, comments |
| `AS3SYM.ASM` | 1340H | Symbol table (hash chains), type/value get/set |
| `AS4SEAR.ASM` | 15A0H | Binary search of the **reserved-word / opcode tables** |
| `AS5OPER.ASM` | 1860H | **Operand expression evaluator** (operator + value stacks) |
| `AS6MAIN.ASM` | 1BA0H | Main pass loop, **directive + opcode code-generation** handlers |

**Token types** (`TOKEN`): `IDEN=1`, `NUMB=2`, `STRNG=3`, `SPECL=4`.

### Global constants worth reusing

- `ACMAX = 64` — accumulator (max token/string) length.
- Identifier significance = **16 chars** (names truncated on entry).
- Print buffer content starts at column **16** (`NBMAX`), leaving room for the
  address + machine-code columns.
- Version string emitted: `CP/M ASSEMBLER - VER 1.4`.

---

## 11. Scanner / Lexer — Authoritative Rules (`AS2SCAN`)

1. **Case folding**: every non-string char is translated to upper case on input
   (`TRANS`: `a`–`z` → `A`–`Z`). Identifiers, radix letters, register names all
   fold. **Inside string quotes, no folding.**
2. **`$` stripping**: `$` embedded in an identifier or number is silently
   dropped (`TDOLL`) — `FO$O` == `FOO`, `12$34H` == `1234H`. (A standalone `$`
   in the operand field is the location counter — handled in the evaluator.)
3. **Token start decides type**: first char a **letter** → `IDEN`; a **digit** →
   `NUMB`; an apostrophe → `STRNG`; else `SPECL`. This is exactly why a hex
   constant must start with a decimal digit (`0FFEH`, not `FFEH` → identifier).
4. **Whitespace / separators**: space and **TAB** deblank between tokens (tab
   treated as blank *outside* strings, but is still echoed into the PRN buffer,
   so listings keep tabs).
5. **Comments**: `;` to end-of-line; and `*` **only in column 1** (i.e. when the
   previous char was LF) starts a Processor-Technology comment.
6. **End-of-line**: CR, `!` (logical EOL), or EOF (`1AH`) all terminate a
   statement. LF triggers the print-buffer flush.
7. **Number conversion** (`NCON`): accumulate digits, determine radix, then
   multiply-accumulate. Radix detection:
   - Trailing `H` → hex (16); trailing `O` or `Q` → octal (8) — these are
     look-ahead chars, consumed.
   - Trailing `B` → binary (2); trailing `D` → decimal (10) — these come from
     the **last accumulated char** and the radix letter is removed from the
     accumulator.
   - No suffix → decimal (10).
   - **Any digit ≥ radix → `V` (value) error.** Overflow of 16 bits is silently
     truncated (mod 65536).
8. **String scanning**: `''` inside a string collapses to one `'`; an
   unterminated string at CR raises `O`. Max length `ACMAX` (64).
9. Scanner errors: `V` (value) and `O` (overflow) originate here.

---

## 12. Opcode & Reserved-Word Tables (authoritative, from `AS4SEAR`)

Names are looked up by a **binary search within length-buckets** (1–5 chars).
Each match yields a `(type, value)` pair. `type` selects a code-generation
category; `value` is the **base opcode byte** (or register number / operator id).

### Registers (`type = RT`, value = encoding)

| A | B | C | D | E | H | L | M | SP | PSW |
|---|---|---|---|---|---|---|---|----|-----|
| 7 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 6  | 6   |

### Instruction categories (`type = O1..O15`) and their handlers

| Cat | Handler | Form | Encoding rule |
|-----|---------|------|---------------|
| O1  | simple | no operand | emit base byte as-is |
| O2  | `LXI`  | `rp,e16` | base + (rp<<4); rp∈{B,D,H,SP}; then 2-byte addr |
| O3  | `DAD`  | `rp` | base + (rp<<4); rp∈{B,D,H,SP} |
| O4  | `PUSH`/`POP` | `rp` | base + (rp<<4); rp∈{B,D,H,PSW} |
| O5  | `JMP`/`CALL` | `e16` | emit base, then 2-byte addr |
| O6  | `MOV`  | `r,r` | base(40H) + (dst<<3) + src; `MOV M,M` illegal |
| O7  | `MVI`  | `r,e8` | base(06H) + (r<<3); then 1 byte |
| O8  | acc-immediate | `e8` | emit base, then 1 byte |
| O9  | `LDAX`/`STAX` | `rp` | base + (rp<<4); rp∈{B,D} |
| O10 | `LHLD`/`SHLD`/`LDA`/`STA` | `e16` | emit base, then 2-byte addr |
| O11 | acc-register ALU | `r` | base + r; r is any 0–7 (**incl. M**) |
| O12 | `INR`/`DCR` | `r` | base + (r<<3); r 0–7 |
| O13 | `INX`/`DCX` | `rp` | base + (rp<<4); rp∈{B,D,H,SP} |
| O14 | `RST`  | `e3` | valid: `C7H \| (n<<3)`, n 0–7. Out-of-range (n≥8, flags `V`): 2.0 emits an error-path artifact `056H \| ((n&1)<<3) \| ((n&4)<<3)` — see §16 note. |
| O15 | `IN`/`OUT` | `e8` | emit base, then 1 byte |

Register-pair operands go through `SHREG` (value×8) then are masked: pairs use
bits 5–4 (`110000B`), and an invalid pair raises `R` (register error) but is
coerced to a legal value so assembly continues.

### Base opcode bytes (extracted verbatim from `TV2`–`TV5`)

```
Simple (O1, no operand):
  NOP=00 RLC=07 RRC=0F RAL=17 RAR=1F DAA=27 CMA=2F STC=37 CMC=3F
  HLT=76 RET=C9 XCHG=EB XTHL=E3 SPHL=F9 PCHL=E9 DI=F3 EI=FB
LXI  (O2)=01   DAD (O3)=09   INX/DCX (O13): INX=03 DCX=0B
PUSH (O4)=C5   POP (O4)=C1
JMP  (O5)=C3   CALL (O5)=CD
MOV  (O6)=40   MVI (O7)=06
Acc-immediate (O8): ADI=C6 ACI=CE SUI=D6 SBI=DE ANI=E6 XRI=EE ORI=F6 CPI=FE
LDAX (O9)=0A   STAX (O9)=02
LHLD (O10)=2A  SHLD=22  LDA=3A  STA=32
Acc-register (O11): ADD=80 ADC=88 SUB=90 SBB=98 ANA=A0 XRA=A8 ORA=B0 CMP=B8
INR (O12)=04   DCR (O12)=05
RST (O14)=C7
IN  (O15)=DB   OUT=D3
```

### Conditional Jump / Call / Return — synthesized, not table entries

`Jcc`, `Ccc`, `Rcc` are recognized by a **prefix + suffix** mechanism
(`PREFIX`/`SUFFIX`). Base bytes: `JNZ=C2`, `CNZ=C4`, `RNZ=C0`. The condition
suffix contributes `index<<3`:

| Suffix | NZ | Z | NC | C | PO | PE | P | M |
|--------|----|----|----|----|----|----|----|----|
| index  | 0  | 1 | 2  | 3 | 4  | 5  | 6 | 7 |

Yielding the standard set, e.g. `JZ=CA JNC=D2 JC=DA JPO=E2 JPE=EA JP=F2 JM=FA`;
`CZ=CC … CM=FC`; `RZ=C8 … RM=F8`. Plain `JMP`/`CALL`/`RET` are the O5/O1 table
entries above.

### Pseudo-ops (`type = PT`, value = case index into `PTTAB`)

`DB=1 DS=2 DW=3 END=4 ENDIF=5 ENDM=6 EQU=7 IF=8 MACRO=9 ORG=10 SET=11 TITLE=12`.
Of these, **`MACRO`, `ENDM`, `TITLE` are recognized but emit `N`
(not-implemented)** — matching VER 1.4. Implement `DB DS DW END ENDIF EQU IF ORG
SET`; stub the other three with an `N` flag.

---

## 13. Operators & Expression Evaluator (authoritative, from `AS5OPER`)

Two-stack shunting-yard evaluator (operator stack `OPERV`+priority `HIERV`,
value stack `VSTACK`). Operator ids and **priority numbers** (higher binds
tighter) come straight from the tables:

| Operator | id | priority |
|----------|----|----------|
| `*` | X1 | 80 |
| `/` | X2 | 80 |
| `MOD` | X3 | 80 |
| `SHL` | X4 | 80 |
| `SHR` | X5 | 80 |
| `+` (binary) | X6 | 70 |
| `-` (binary) | X7 | 70 |
| unary `-` | X8 | 70 |
| `NOT` | X9 | 60 |
| `AND` | X10 | 50 |
| `OR` | X11 | 40 |
| `XOR` | X12 | 40 |
| `(` | X13 | 20 |
| `)` | X14 | 30 |
| `,` | X15 | 10 |
| CR | X16 | 10 |

This reproduces the manual's precedence tiers exactly: `* / MOD SHL SHR` (80) >
binary `± ` (70) > `NOT` (60) > `AND` (50) > `OR XOR` (40), left-to-right within
a tier. Note the priorities are the **actual comparison keys** — implement the
stack discipline (pop while `top_priority >= incoming_priority`) rather than a
hand-rolled precedence climber to stay bit-compatible.

### Evaluator specifics

- **All arithmetic is 16-bit unsigned mod 65536.** Unary `-x` = `0-x`;
  `NOT x` = `65535-(x)` (implemented as `-(x+1)`); `SHL/SHR` shift counts are
  validated to 0–16 (else `E`).
- **Division/`MOD`** use a dedicated 16-bit restoring-division routine
  (`DIVE`) also exposed to the main module (for USE FACTOR).
- **`$`** in the operand field (special char, not embedded) evaluates to the
  current `ASPC` (address of the instruction being assembled).
- **Undefined identifier** used in an expression → `U` flag (on the referencing
  pass); an identifier not present at all is entered and flagged `P` on the
  first pass.
- **Two-character string in an expression** (`OPAND`): the source sets
  **E = first char (low byte), D = second char (high byte)** — i.e. `'AB'`
  evaluates to `('B'<<8)|'A' = 4241H`, first char in the **low** byte.
  > ⚠️ **Discrepancy vs manual.** The manual (§3, "String Constants") states the
  > *first* char is the *high* byte. The source does the opposite. Treat the
  > **source as authoritative** but confirm against `ASM.COM` before locking it
  > in, and cover it with a golden test. One-char strings → low byte, high=0.
- **Errors from this module**: `E` (ill-formed expression / stack under-overflow
  / unbalanced parens), plus it forwards `V`/`O`.

---

## 14. Output Formats — Authoritative (from `AS1IO`, `AS6MAIN`)

### Intel HEX writer (`WHEX`, `DHEX`)

- Bytes accumulate into a 16-byte record buffer (`DBUFF`). A record is flushed
  when it reaches **16 bytes** *or* when the next byte's target address is **not
  sequential** with the current record's base+length (`DHEX` compares `FPC` to
  `BPC+DBL`).
- Record layout: `:` · `LL` · `AAAA` (base addr, hi then lo) · `00` (type) ·
  data… · `CC` · CRLF. `CC` = `(-sum) & 0FFH` (two's-complement of the sum of
  LL, addr bytes, type, and data).
- **Terminating record**: after the last data record, ASM emits a **zero-length
  record whose address field = the `END` expression value** (`EPC`, default
  0000): `:00` · `AAAA` · `00` · `CC`. This is how the program **start address**
  is carried — there is *no* classic `:00000001FF` EOF record. Reproduce this
  exactly.
- If `p2=Z` (no hex), the whole HEX path is skipped.

### PRN listing writer (`AS6MAIN` print helpers)

Per-line layout in the 120-col print buffer:

```
col 0        : error flag (space if none; only the FIRST error on a line sticks)
cols 1–4     : address (4 hex digits, from PADDR)  — present when code/addr emitted
col ~6+      : up to 16 columns of generated machine-code bytes (hex);
               code beyond NBMAX(16) columns is TRUNCATED on the listing line
col 16+      : echoed source text (tabs preserved)
```

- `EQU` lines print the **computed value** in the address columns followed by
  `=` at buffer offset 6 (matches the manual's `nnnn =` listing style).
- Only **one** error character is retained per line (`PERR` won't overwrite a
  non-blank flag). On error, the flagged line is also echoed to the console.
- **End-of-assembly footer is CONSOLE-ONLY — NOT in the `.PRN` file.** Verbatim
  console format (via `PCON`):
  ```
  <last-addr>            ; next free address, 4 hex digits
  <nn>H USE FACTOR       ; nn = (SYTOP-SYBAS)/((SYMAX-SYBAS)/256), 2 hex digits
  END OF ASSEMBLY
  ```
  The banner `CP/M ASSEMBLER - VER 2.0` is likewise console-only.
- If `p3=Z` skip PRN entirely; `p3=X` sends the listing to the console instead
  of a file.

> **Empirically verified against 2.0 `ASM.COM` (golden smoke test), corrections
> to the above:**
> - Footer/banner are **console-only**; the `.PRN` holds only listing lines
>   (listing uses `PNC`=print-file, the footer uses `PCON`=console).
> - The `.PRN` **starts with two blank lines** (`\r\n\r\n`).
> - Verified line layout — `col0` error/space, `col1–4` 4-hex address, then a
>   space + machine-code hex at `col6`, padded to `col16`, then the **verbatim
>   source (tabs preserved)** + `\r\n`:
>   ```
>   ` 0100 3E05      START:\tMVI\tA,5`
>   ` 0103           \tEND`
>   ```
> - HEX verified: `:030100003E05C9F0` + `:0000000000` (zero-length terminating
>   record at the `END` address, default `0000`).
>
> **Primary acceptance case — real 2.0 `BIOS.ASM` (1876 lines).** Genuine 2.0
> `ASM.COM` output (`BIOS.ASM`/`.HEX`/`.PRN`, from `AltairGIT/cpm22/8mb-serial/`)
> is checked into the golden corpus. It independently confirms:
> - `.PRN` opens with `\r\n\r\n`; **no** footer/banner in the file.
> - `end` (lowercase, no operand) → terminator `:0000000000` (`EPC=0000`).
> - **Lowercase mnemonics** are matched case-insensitively but **echoed verbatim**
>   in the listing (`equ`/`db`/`jnz`/`end` appear as-is at col16).
> - **High-bit / UTF-8 bytes inside comments pass through untouched** on echo (no
>   7-bit masking) — the `.PRN` is byte-identical UTF-8 to the source.
> - `EQU` listing: ` 0030 =         MEMSIZE...` (col0 space, cols1–4 value, `=` at
>   col6, source at col16).
> - `END` listing line prints the **current location counter** in the address
>   field (` BE16           \tend`), emitting no machine-code bytes.
> - `$` resolves to the current PC in expressions (`ACTLEN equ $-BIOSBAS`).
> - Multi-`ORG` file → non-sequential HEX records flushed at each `ORG` boundary
>   (102 records: 97 full 16-byte + 4 partial + terminator).

---

## 15. Symbol Table (from `AS3SYM`)

- **Hash table** of 128 entry-head pointers; hash = `(Σ printname bytes) AND
  127`. Collisions chain through a 2-byte link in each entry.
- **Entry layout**: `[2B collision link][1B type:len][N printname bytes]
  [2B value]`, where the type/len byte packs `type` in the high nibble and
  `length-1` in the low nibble (so max name = 16 chars).
- **Type nibble values**: `0000` undefined, `0001` program label, `0010` data
  label, `0100` EQU, `0101` SET, `0110` MACRO (+ external/global variants
  unused by ASM). drasm can use a simpler map but must distinguish
  undefined / label / EQU / SET to reproduce `L`, `P`, `U` errors.
- Table overflow → fatal `SYMBOL TABLE OVERFLOW` message and termination.
- Label rules enforced here + in `FILAB`/`SETSY`:
  - A statement may carry **only one** label (`L` error otherwise).
  - `EQU` label must not already be defined as another type (`L`).
  - `SET` label must be undefined or already a `SET` (`L` otherwise); its type is
    (re)written to SET each time.
  - On pass 1, a label whose stored value ≠ current `ASPC` → **`P` phase error**.

---

## 16. Complete Error-Code Set (authoritative)

The manual lists 8 flags; the **source emits 12** single-char flags. Implement
all of them:

| Flag | Origin | Meaning |
|------|--------|---------|
| `D` | `ERRD` | Data error — value can't be placed in the data area (e.g. DB byte > 8 bits) or bad DB/DW delimiter |
| `E` | `ERREX` | Expression error — ill-formed expression, stack under/overflow, unbalanced parens |
| `L` | `ERRL` | Label error — illegal/duplicate label context |
| `N` | `ERRN` | Not implemented — `MACRO`/`ENDM`/`TITLE` recognized but unsupported |
| `O` | `ERRO` | Overflow — token/expression too long/complex |
| `P` | `ERRP` | Phase error — label value differs between passes (or forward-ref newly entered) |
| `R` | `ERRR` | Register error — operand not a legal register for the opcode |
| `V` | `ERRV` | Value error — digit ≥ radix, or value out of range for its field (e8/e3) |
| `C` | `CHCOM` | **Comma error** — expected comma between operands missing *(not in manual)* |
| `S` | `STERR` | **Statement error** — unrecognized/mis-structured statement or operand field *(not in manual)* |
| `B` | `SIF`/`SENDM` | **Balance error** — `IF` reached EOF without `ENDIF` (or `ENDM` mismatch) *(not in manual)* |
| `U` | `OP7`/`FIDENT` | **Undefined symbol** referenced in an expression *(not in manual)* |

**Error-path output artifacts (2.0, milestone-8 findings).** On some invalid
inputs the flag is emitted normally but the accompanying byte/value in the
listing is an internal 2.0 artifact rather than a clean masked result. Reproduced
for byte-for-byte fidelity:
- **`RST n`, n≥8** (`V`): byte is `056H | ((n&1)<<3) | ((n&4)<<3)` — a
  `MOV r,M`-shaped opcode depending only on bits 0 and 2 of `n`, not
  `C7H|((n&7)<<3)`. (Golden `RSTPROBE`.)
- **`EQU` redefinition** (`P` on the earlier line): the address field shows a
  fixed `010CH`, constant across ORG and operand value. (Golden `EQUREDEF`; see
  §4 EQU.)

Fatal (terminal) messages — exact text from the source:

```
CP/M ASSEMBLER - VER 1.4     (banner)
NO SOURCE FILE PRESENT        (open failed)
NO DIRECTORY SPACE            (make/create failed)
SOURCE FILE NAME ERROR        (name has '?' / missing)
SOURCE FILE READ ERROR
OUTPUT FILE WRITE ERROR
CANNOT CLOSE FILES
SYMBOL TABLE OVERFLOW
END OF ASSEMBLY               (normal completion)
```

---

## 17. Recommended Build & Test Strategy

1. Build the components in dependency order: scanner → expression evaluator →
   symbol table → opcode/directive tables → code generators → HEX/PRN emitters.
2. Drive **two passes** exactly as the source: pass 0 defines symbols (no
   output); pass 1 emits HEX+PRN and detects phase errors.
3. **Golden-file testing against `ASM.COM`**: run the original under an
   8080/CP/M emulator (e.g. `z80pack`, `RunCPM`, or an Altair emulator — the
   source lives in an `AltairGIT` tree) on a corpus of `.ASM` inputs, capture
   its `.HEX` and `.PRN`, and assert drasm reproduces them **byte-for-byte**.
   Start with the manual's `SORT.ASM` sample. This is the ultimate arbiter for
   every ambiguity above (notably the 2-char-string byte order in §13).
4. Keep a fixtures matrix covering: each radix, `$` in numbers/identifiers, every
   operator + precedence tier, each directive, each opcode category, the
   synthesized `Jcc/Ccc/Rcc` set, `IF/ENDIF` (true/false/EOF), and each of the
   12 error flags.
