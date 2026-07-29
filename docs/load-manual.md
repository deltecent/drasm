<div class="cover">
<div class="cover-pub">DELTEC ENTERPRISES LLC</div>
<div class="cover-title">CP/M LOAD UTILITY<br>USER'S GUIDE</div>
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

LOAD converts an Intel HEX object file into an executable command file and is
designed to reproduce the behavior of the CP/M loader exactly. Except for the
way the utility is started on a modern operating system (Section 1 and Appendix
A), the input it reads, the file it writes, and the statistics it reports are
those of the original CP/M LOAD.

</div>

<div class="toc">

<div class="toc-title">Table of Contents</div>

<div class="toc-cols"><span class="toc-h">Section</span><span class="toc-h">Page</span></div>

<div class="toc-line l0"><span>1.  INTRODUCTION</span><span class="pg">1</span></div>
<div class="toc-line l0"><span>2.  THE INPUT FILE</span><span class="pg">2</span></div>
<div class="toc-line l0"><span>3.  THE OUTPUT FILE</span><span class="pg">3</span></div>
<div class="toc-line l0"><span>4.  LOADING STATISTICS</span><span class="pg">4</span></div>
<div class="toc-line l0"><span>5.  ERROR MESSAGES</span><span class="pg">5</span></div>
<div class="toc-line l0"><span>6.  A SAMPLE SESSION</span><span class="pg">6</span></div>
<div class="toc-line l0"><span>APPENDIX A.  INVOCATION ON A MODERN HOST</span><span class="pg">7</span></div>

</div>

<div class="body">

# 1. INTRODUCTION

LOAD reads an Intel HEX object file, such as the one produced by the assembler
ASM, and writes an executable command file that can be run directly. The utility
is started from the command line by typing

```
load NAME
```

where `NAME` names the object file. The file type `.HEX` is assumed, so `load
SORT` reads the file `SORT.HEX`. LOAD writes its result to a file of the same
name with the type `.COM`; the command above therefore produces `SORT.COM`.

The HEX file holds machine code as lines of printable text (Section 2). A command
file, by contrast, holds the same machine code as raw bytes, positioned so that
the operating system can bring the program directly into memory and run it. LOAD
performs that conversion: it reads the addressed data records of the HEX file and
lays their bytes down in a memory image beginning at location `0100H`, the base
of the transient program area, then writes that image to the `.COM` file.

The everyday reason to use LOAD is to make a program written in assembly language
runnable. The assembler turns the source into a HEX file; LOAD turns the HEX file
into a command file. The two steps together are

```
asm SORT
load SORT
```

after which `SORT` names a command that can be run. LOAD prints no startup
banner. On completion it reports four statistics describing what it loaded
(Section 4); if it cannot proceed it prints a diagnostic message instead
(Section 5).

The name of the output file can be directed elsewhere with a command line
option:

```
load INPUT[.hex] [-o OUT.com]
```

| Option | Effect |
|--------|--------|
| `-o OUT.com` | write the command file to `OUT.com` instead of `NAME.COM` |

> **The one difference from CP/M LOAD is here.** Under CP/M the loader was
> started as `LOAD d:filename`, where the optional drive letter named the disk
> that held the HEX file and received the command file. A modern operating
> system has no CP/M drives, so LOAD accepts an ordinary file name and the option
> shown above. For compatibility the original name form is still accepted; it is
> described in Appendix A. Everything else in this guide -- the input file, the
> command file, and the statistics -- is identical to CP/M LOAD.

# 2. THE INPUT FILE

The input to LOAD is an Intel HEX file: a sequence of lines, each of which is a
record describing a block of machine code and the address at which it belongs.
Every record begins with a colon and is written entirely in printable
characters, so a HEX file may be listed, typed, or transmitted as ordinary text.
A record has the form

```
: LL AAAA TT dd dd ... dd CC
```

with no spaces between the fields; the spaces above are only for description. The
fields are:

| Field | Width | Meaning |
|-------|-------|---------|
| `:` | 1 character | the record mark that begins every record |
| `LL` | 2 digits | the number of data bytes in the record |
| `AAAA` | 4 digits | the address of the first data byte, high byte first |
| `TT` | 2 digits | the record type |
| `dd` | 2 digits each | the data bytes, `LL` of them |
| `CC` | 2 digits | the record checksum |

Each pair of digits is a hexadecimal byte, most significant digit first, written
with the upper-case letters `A` through `F`. The address `AAAA` is a sixteen-bit
value written high byte first. The record type `TT` is read and ignored. The
checksum `CC` is chosen so that the sum of every byte in the record -- the count,
both address bytes, the type, all the data bytes, and the checksum itself --
is zero in the low-order eight bits.

LOAD reads records until it reaches a record whose data count `LL` is zero. That
zero-length record ends the file; any address it carries is the program start
address recorded by the assembler, and LOAD does not require the presence of any
other end record. Text appearing between records -- the carriage return and line
feed that end each line, for example -- is skipped: LOAD searches for the next
colon and resumes.

# 3. THE OUTPUT FILE

LOAD builds the command file in a memory image that begins at location `0100H`,
the base of the transient program area, where every command file is loaded and
begins execution. As each data record is read, its bytes are placed into the
image at the address the record carries. Addresses within a program normally
ascend; where one record leaves a gap before the next -- a storage reservation
in the middle of the code, for example -- the bytes spanned by the gap are set
to zero, so the image is always filled solidly from `0100H` to the last byte
loaded.

> **A note on gap bytes.** The original CP/M loader did not zero these gaps; it
> left them holding whatever remained in its internal buffer, so their value was
> undefined and could differ from one run or one machine to the next. Because
> such bytes belong to reserved storage that a program fills at run time, their
> loaded value never mattered. This loader sets them to zero instead, so the
> command file is identical every time the same object file is loaded. For an
> object file whose records are contiguous -- the usual output of the assembler
> -- there are no gaps and the two loaders produce the same bytes.

The command file is written in units of 128 bytes, the size of one disk record,
and the last unit is padded with zeros to a full 128 bytes. The length of the
`.COM` file is therefore always a multiple of 128. A program that occupies a
single byte and a program that occupies 128 bytes both produce a command file of
128 bytes; a program of 129 bytes produces one of 256.

Because the image is built from the base of the transient program area upward, a
record that addresses memory below the portion already written cannot be honored:
the earlier bytes have been committed to the file and the address cannot move
backward. LOAD reports such a record as an `INVERTED LOAD ADDRESS` and stops
(Section 5). Object files produced by the assembler ascend through memory and do
not provoke this condition.

# 4. LOADING STATISTICS

When LOAD finishes successfully it reports four figures describing what it
loaded:

```
FIRST ADDRESS 0100
LAST  ADDRESS 0179
BYTES READ    0079
RECORDS WRITTEN 01
```

| Statistic | Meaning |
|-----------|---------|
| `FIRST ADDRESS` | the address of the first data record, four hexadecimal digits |
| `LAST  ADDRESS` | the address of the last byte loaded, four hexadecimal digits |
| `BYTES READ` | the total number of data bytes read from all records, four hexadecimal digits |
| `RECORDS WRITTEN` | the number of 128-byte records written to the command file, two hexadecimal digits |

The first two figures give the span of memory the program occupies. `BYTES READ`
counts the data bytes that actually appeared in records; where the program leaves
a gap that LOAD zero-fills, the gap is part of the span but not part of the byte
count, so `BYTES READ` may be smaller than the difference between the last and
first addresses. `RECORDS WRITTEN` multiplied by 128 is the length of the command
file.

# 5. ERROR MESSAGES

LOAD stops and prints a message when it cannot proceed. Two of the conditions
concern the files themselves:

| Message | Cause |
|---------|-------|
| `CANNOT OPEN SOURCE` | the named HEX file does not exist or cannot be read |
| `NO MORE DIRECTORY SPACE` | the command file could not be created |
| `CANNOT CLOSE FILE` | the command file could not be closed (the medium may be write protected) |

The remaining conditions concern the content of the HEX file. When LOAD detects
one of these, it prints the message together with a short diagnosis showing the
address at which the current record began, the address at which the fault
occurred, and the bytes read so far for that record:

| Message | Cause |
|---------|-------|
| `INVALID HEX DIGIT` | a character that is not a hexadecimal digit appeared where a digit was required |
| `CHECK SUM ERROR` | the bytes of a record did not sum to zero, indicating corrupted input |
| `INVERTED LOAD ADDRESS` | a record addressed memory below the part already written (Section 3) |

A HEX file produced by the assembler and transferred without corruption does not
provoke any of the content errors; they indicate that the input has been damaged
or was not a valid HEX file to begin with.

# 6. A SAMPLE SESSION

This section shows a program being made runnable. The source file `SORT.ASM`
implements a simple exchange sort. It is first assembled,

```
asm SORT
```

which writes the object file `SORT.HEX`. That file contains the machine code in
Intel HEX format: a run of data records followed by the zero-length record that
ends the file.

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

The HEX file is then loaded,

```
load SORT
```

which reads `SORT.HEX` and writes the command file `SORT.COM`. On completion
LOAD reports:

```
FIRST ADDRESS 0100
LAST  ADDRESS 0179
BYTES READ    0079
RECORDS WRITTEN 01
```

The program begins at `0100H` and its last byte is at `0179H`. The records
supplied 79H (121) data bytes; the one-byte gap between the two data areas near
`0165H` is zero-filled and so is not counted, which is why `BYTES READ` is one
less than the span. One 128-byte record was written, so `SORT.COM` is 128 bytes
long. The command `SORT` now runs the program.

# APPENDIX A. INVOCATION ON A MODERN HOST

Under CP/M the loader was started with a command of the form

```
LOAD d:filename
```

in which `filename.HEX` was the object file and the optional drive letter `d`
named the disk that held the HEX file and received the command file. A modern
operating system has no CP/M drives, so LOAD replaces the drive letter with an
ordinary file name and a single option. This is the only difference between LOAD
and CP/M LOAD; the input file, the command file, and the statistics are
unchanged.

The everyday command line is

```
load NAME
```

which reads `NAME.HEX` and writes `NAME.COM` beside it. When the input is named
with an explicit file type, that name is used as given and the command file
takes the same base name with the type `.COM`:

```
load INPUT[.hex] [-o OUT.com]
```

The `-o` option directs the command file to a name of your choosing instead of
the default. A drive letter written as part of the name, as in the original CP/M
form, has no meaning on a modern host; supply an ordinary path instead.

</div>
