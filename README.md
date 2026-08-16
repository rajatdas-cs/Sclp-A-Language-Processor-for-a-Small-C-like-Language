# SCLP — Simple C-Like Language Processor

A progressively built compiler for a subset of C, implemented in C++ using **Flex** (scanner) and **Bison** (parser). Developed across 6 assignments for CS306 (Compiler Design) at IIT Bombay, covering the full compilation pipeline from source text to MIPS/SPIM assembly.

<p align="center">
  <img src="docs/pipeline.svg" alt="The compilation pipeline, stage by stage, with the file and flag behind each" width="100%">
</p>

<sub>Editable source: [`docs/pipeline.excalidraw`](docs/pipeline.excalidraw) — open at [excalidraw.com](https://excalidraw.com)</sub>

---

## Language Levels

The source language is defined in 6 levels of increasing expressiveness.

<p align="center">
  <img src="docs/levels.svg" alt="Six language levels mapped to the six assignments" width="100%">
</p>

| Level | Feature additions |
|-------|-------------------|
| **L1** | Single `void main` procedure; local/global declarations; `assignment`, `print`, `read` statements only; RHS is a variable or constant |
| **L2** | Arithmetic expressions on RHS using `+`, `-`, `*`, `/`, unary `-` |
| **L3** | Comparison / relational expressions, logical expressions, and the ternary operator `e1 ? e2 : e3` |
| **L4** | Control flow — `if`, `if-else`, `while`, `do-while`; compound (block) statements |
| **L5** | Functions (including recursion), `return` statement, return types |
| **L6** | Arrays (using `[]`) and pointers (using `*` and `&`) as in C; arrays and pointers cannot be mixed; formal parameters remain basic types |

---

## Assignments

### A1 — Scanner & Parser (L2)
Implements a scanner (Flex) and parser (Bison) for Level 2 of the language. Validates syntactically correct programs involving arithmetic expressions.

**Pipeline:** Source → Tokens → Parse

### A2 — AST Generation (L3)
Extends A1 to support Level 3 (relational, logical, and ternary expressions) and additionally produces the **Abstract Syntax Tree (AST)** of the input program.

**Pipeline:** Source → Tokens → Parse → **AST**

### A3 — TAC IR Generation (L3)
Extends A2 to additionally emit **Three-Address Code (TAC)** intermediate representation from the AST.

**Pipeline:** Source → Tokens → Parse → AST → **TAC**

### A4 — Control Flow & RTL (L4)
Extends A3 to support Level 4 control flow (`if`, `if-else`, `while`, `do-while`) and generates **Register Transfer Language (RTL)** from the TAC.

**Pipeline:** Source → Tokens → Parse → AST → TAC → **RTL**

### A5 — RTL IR Output (L4)
Extends A4 to explicitly emit the **RTL IR** as a textual output alongside TAC.

**Pipeline:** Source → Tokens → Parse → AST → TAC → **RTL (printed)**

### A6 — Functions & Assembly (L5)
Extends A5 to support Level 5 (functions, recursion, `return`) and produces **MIPS/SPIM assembly** as the final output.

**Pipeline:** Source → Tokens → Parse → AST → TAC → RTL → **SPIM Assembly**

---

## Build

```bash
make
```

This produces the `sclp` binary.

---

## Usage

```bash
# Parse only
./sclp input.c

# Show AST
./sclp --show-ast input.c

# Show TAC
./sclp --show-tac input.c

# Show RTL
./sclp --show-rtl input.c

# Show SPIM assembly (written to input.c.spim)
./sclp --show-asm input.c
```

Flags can be combined:

```bash
./sclp --show-tac --show-rtl --show-asm input.c
```

---

## Repository Structure

```
.
├── scanner.l          # Flex scanner rules
├── parser.y           # Bison grammar
├── ast.hh / ast.cc    # AST node definitions
├── tac.hh / tac.cc    # TAC IR generation
├── rtl.hh / rtl.cc    # RTL generation
├── asm.hh / asm.cc    # SPIM assembly emission
├── symbol-table.*     # Symbol table
├── types.*            # Type system
├── Makefile
├── docs/              # README diagrams (.svg) + editable Excalidraw sources
└── test/              # Test programs (valid and invalid, per level)
```

---

## IR Representations

### TAC (Three-Address Code)
Flat sequence of instructions with temporaries (`t0`, `t1`, …), labels, and gotos. Example for `x = a + b * c`:

```
t0 = b * c
t1 = a + t0
x  = t1
```

### RTL (Register Transfer Language)
Lower-level than TAC; makes register usage and memory addressing explicit. Closer to the target architecture.

### SPIM Assembly
Final output targeting the MIPS/SPIM simulator. Handles:
- Frame layout (saved `$ra`, `$fp`, locals, temporaries)
- Row-major array indexing with stride computation (L6)
- Pointer dereference and address-of (L6)
- Syscall conventions for `print` and `read`
- Function call/return conventions (L5+)

---

## Notes

- Float and int types are both supported throughout.
- Arrays are stack- or globally-allocated; element size is 4 bytes (int) or 8 bytes (float).
- Pointer arithmetic is not supported — only simple dereference (`*p`) and address-of (`&x`).
- Arrays of pointers and pointers to arrays are excluded per the L6 spec.
