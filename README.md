# C--

C-- is an experimental, statically typed programming language with a bytecode compiler written in C# and an interpreter written in C. It combines C-like control flow with name-first type annotations, immutable bindings by default and automatically managed arrays.

C-- is its own language, not a subset of C or C++. The native runtime already interprets bytecode and collects unreachable heap objects; the x64 machine-code emitter is experimental.

## Contents

- [Getting started](#getting-started)
- [The first program](#1-the-first-program)
- [Variables, types and scope](#2-variables-types-and-scope)
- [Operators and expressions](#3-operators-and-expressions)
- [Functions](#4-functions)
- [Control flow](#5-control-flow)
- [Arrays and references](#6-arrays-and-references)
- [Native functions](#7-native-functions)
- [Errors and limitations](#8-errors-and-limitations)
- [How the compiler works](#9-how-the-compiler-works)
- [Examples and tests](#10-examples-and-tests)

## Getting started

On Windows x64, install the .NET 10 SDK and the MSYS2 CLANG64 toolchain with Clang and Ninja. The CMake preset expects MSYS2 at `C:\msys64`.

From the repository root in PowerShell, build once:

```powershell
dotnet build
Push-Location native-jit
$env:PATH = 'C:\msys64\clang64\bin;C:\msys64\usr\bin;' + $env:PATH
cmake --preset clang64-debug
cmake --build --preset clang64-debug
Pop-Location
```

Compile and execute a program:

```powershell
dotnet run --no-build -- examples/hello.cminus
.\native-jit\cmake-build-clang64-debug\cmm_runtime.exe output.cmm
```

The first command translates the source into `output.cmm` in the current directory; the second runs the bytecode. Both programs print diagnostic dumps, so look for the actual program output near the end. With no source argument, the compiler uses the small built-in demo in [Program.cs](src/Program.cs), which prints 4 and returns 0.

**Important:** a failed compilation may leave an older output.cmm behind; do not run it unless the current compilation reports success.

## 1. The first program

```c
meth Main() {
    print_int(42);
    print_newline();
    print_bool(true);
    print_newline();
    print_char('A');
    print_newline();
}
```

Output:

```text
42
true
A
returned value 0
```

- `meth` declares a function. `Main` is the case-sensitive program entry point and must have no parameters.
- Braces delimit a block. End declarations, expression statements and return statements with semicolons.
- Statements execute in order. Top-level declarations must be functions.
- The printing functions print their values without an implicit line break.
- A function without a return annotation is a no-result function; the runtime prints 0 when Main finishes normally.

The runnable [hello.cminus](examples/hello.cminus) produces the same output through a call to Add.

## 2. Variables, types and scope

Unlike C, C-- places the name before the type. Each local declaration must have an explicit type and initializer.

```c
meth Main() {
    limit: int = 10;
    mut count: int = 0;
    count += 1;
    ready: bool = count < limit;
    letter: char = 'A';

    print_int(count);
    print_newline();
}
```

| Type | Meaning | Example |
| --- | --- | --- |
| int | Signed integer | `42`, `-7` |
| bool | Boolean | `true`, `false` |
| char | Single character | `'A'`, `'\n'` |
| int[] | Integer array | `new int[5]` |
| bool[] | Boolean array | `new bool[2]` |
| char[] | Character array | `new char[3]` |
| int[][] | Jagged array (array of arrays) | `new int[2][]` |

Numbers are parsed into a wider storage value, but current VM integer arithmetic reads signed 32-bit integers. Stay within the signed 32-bit range and avoid overflow; full 64-bit arithmetic is not a language guarantee.

### Mutability and scope

A binding declared without `mut` cannot be reassigned. Adding `mut` explicitly allows later assignment. There is no implicit conversion between int, char and bool.

```c
meth Main() {
    value: int = 5;
    {
        value: int = 100;
        print_int(value);
        print_newline();
    }
    print_int(value);
    print_newline();
}
```

The inner block has its own binding; output is 100 then 5. A name cannot be declared twice in the same scope. You may shadow it in an inner block. See [scope.cminus](examples/scope.cminus).

## 3. Operators and expressions

```c
meth Main() {
    mut total: int = 2 + 3 * 4;
    print_int(total);
    print_newline();
    total -= 4;
    print_int(total / 3);
    print_newline();
    print_int(total % 3);
    print_newline();
}
```

Output: 14, 3, 1. Integer division truncates toward zero.

| Operator | Operands | Result / meaning |
| --- | --- | --- |
| + - * / % | int, int | int; arithmetic |
| - (unary) | int | int; negate |
| < <= > >= | matching int or char | bool; ordered comparison |
| == != | matching int, bool or char | bool; equality |
| && &#124;&#124; | bool, bool | bool; short-circuit logic |
| ! | bool | bool; negation |
| = | assignable target, matching value | assignment |
| += -= *= /= %= | assignable int target, int | compound assignment |

Ordered character comparison uses the character code. Equality between arrays is not supported. Arithmetic involving char or bool is not supported.

### Precedence (highest first)

| Level | Operators |
| --- | --- |
| 1 | function calls, array indexing, parentheses |
| 2 | !, unary - |
| 3 | *, /, % |
| 4 | +, - |
| 5 | <, <=, >, >= |
| 6 | ==, != |
| 7 | && |
| 8 | &#124;&#124; |
| 9 | assignment and compound assignment |

Parentheses override the default order. Binary operators are left-associative; assignment is right-associative. `&&` and `||` evaluate their right operand only when necessary. [operators.cminus](examples/operators.cminus) demonstrates this with a function that would otherwise print an exclamation mark; it also exercises all four ordered character comparisons.

## 4. Functions

Functions use `meth name(parameter: type) -> returnType { ... }`. Multiple parameters are comma-separated. A typed function returns a value with `return expression;`. For a function that has no result, omit the arrow and return type; the current parser requires an expression after an explicit return, so simply let a no-result function finish.

```c
meth Main() {
    print_int(Factorial(5));
    print_newline();
}

meth Factorial(n: int) -> int {
    if (n <= 1) {
        return 1;
    }
    return n * Factorial(n - 1);
}
```

Output: 120. Functions can call functions declared later in the file. Recursive calls work because signatures are collected before the bodies are bound. All reachable exit paths of a value-returning function must return a matching value.

Parameter bindings are immutable by default. A parameter declared with `mut` can be reassigned in its own call frame:

```c
meth Increment(mut n: int) -> int {
    n += 1;
    return n;
}
```

Passing an integer into Increment does not change the caller's integer variable. Array arguments share a heap reference and can therefore mutate elements of the original array. See [functions.cminus](examples/functions.cminus).

## 5. Control flow

### Conditions

```c
meth Main() {
    score: int = 7;
    if (score >= 10) {
        print_char('A');
    } else if (score >= 5) {
        print_char('B');
    } else {
        print_char('C');
    }
    print_newline();
}
```

Conditions must be bool. Unlike C, `if (1)` is a type error.

### while / for

```c
meth Main() {
    mut i: int = 0;
    while (i < 3) {
        print_int(i);
        print_newline();
        i += 1;
    }

    for (mut j: int = 0; j < 3; j += 1) {
        print_int(j);
        print_newline();
    }
}
```

Each loop prints 0, 1, 2. A for loop needs an explicit declaration or assignment as initializer, a boolean condition, and an update expression. `j += 1` is the supported increment form, rather than `j++`.

- `break;` exits the innermost loop.
- `continue;` skips the remainder of the current iteration (then proceeds to the next iteration).
- Both are illegal outside a loop.

[control.cminus](examples/control.cminus) demonstrates both statements and produces 1 then 3.

## 6. Arrays and references

Arrays have a fixed length specified when allocated, zero-based indexing and a single element type. Allocate with `new type[length]` and access an element using square brackets.

```c
meth Main() -> int {
    values: int[] = new int[4];
    values[0] = 2;
    values[1] = 4;
    values[2] = 6;
    values[3] = 8;
    mut total: int = 0;

    for (mut i: int = 0; i < 4; i += 1) {
        total += values[i];
    }

    print_int(total);
    print_newline();
    return total;
}
```

This [sum.cminus](examples/sum.cminus) prints 20 and the VM reports returned value 20. The OS exit status is still 0 for a successfully executed program.

New elements receive default values: int = 0, bool = false, char = NUL. The binding itself can be immutable while elements remain writable. Assigning the array reference to another variable does not make a deep copy.

### Jagged arrays

```c
meth Main() {
    grid: int[][] = new int[2][];
    grid[0] = new int[2];
    grid[1] = new int[3];
    grid[0][1] = 9;
    grid[1][2] = 7;
    print_int(grid[0][1] + grid[1][2]);
    print_newline();
}
```

The outer array has two slots. Inner arrays must be allocated separately; uninitialized inner references are null. The syntax `new int[2][3]` is not supported. Index and length expressions must be int. Invalid indices and dereferencing an unallocated inner array produce runtime errors. There is not yet a user-facing length property or general array-literal syntax, so track the length yourself if needed.

[arrays.cminus](examples/arrays.cminus) demonstrates initialization, aliasing and nested arrays. Arrays are stored on the managed heap. A mark-and-sweep garbage collector uses compiler-generated stack maps to identify live references; users do not manually delete arrays.

## 7. Native functions

| Native signature | Description |
| --- | --- |
| print_int(int) | Prints an integer |
| print_bool(bool) | Prints true or false |
| print_char(char) | Prints a character (current console output is byte-oriented; ASCII is reliable) |
| print_newline() | Prints a newline |

The functions are registered by the binder in [BoundNativeFunctions.cs](src/C--Compiler/binder/BoundNativeFunctions.cs) and implemented in [natives.c](native-jit/natives.c).

## 8. Errors and limitations

C-- checks names, types, assignments, function calls and control flow before it generates bytecode.

For example, the following is intentionally invalid:

```c
meth Main() {
    value: int = 5;
    value = 6;
}
```

The compiler reports BND014 because value is immutable. Write `mut value: int = 5;` to make the reassignment valid.

Other common diagnostics:

| Invalid construct | Fix |
| --- | --- |
| `n: int = true;` | Initialize using an integer |
| `if (1) { ... }` | Use a boolean expression |
| Missing semicolon | End the statement with ; |
| `meth Main(n: int)` | Entry point cannot have parameters |
| Returning the wrong type | Match the declared return type |
| Access outside array bounds | Keep the index between 0 and length-1 |

Current boundaries: no strings, floating-point literals, comments, casts, user-defined structs/classes, modules, imports, function overloading, for-each, or source-level exception handling. The current lexer recognizes decimal numbers, character literals, keywords and identifiers beginning with a letter. Escape sequences supported for char include \n, \t, \r, \0, \\, \' and \". Avoid division/remainder by zero and integer overflow. Compiler diagnostics are still experimental and may not always set a nonzero process exit status.

See [LANGUAGE.md](LANGUAGE.md) for a compact additional reference and [ROADMAP.md](ROADMAP.md) for future work.

## 9. How the compiler works

```text
.cminus source
    -> Lexer (tokens)
    -> Parser (abstract syntax tree)
    -> Binder (typed expressions and resolved symbols)
    -> IR builder (basic blocks and virtual registers)
    -> Control-flow analysis
    -> Stack-map analysis (live references)
    -> Bytecode generator and serializer
    -> output.cmm
    -> Native loader and register-based interpreter
```

| Stage | Responsibility | Source |
| --- | --- | --- |
| Lexing | Identify keywords, literals, operators, locations | [lexer](src/C--Compiler/lexer) |
| Parsing | Construct the syntax tree using precedence | [parser](src/C--Compiler/parser) |
| Binding | Resolve scope, mutability, function and operand types | [binder](src/C--Compiler/binder) |
| Lowering | Construct IR, branches, control-flow and stack maps | [lowering](src/C--Compiler/lowering) |
| Bytecode | Emit instructions and metadata for virtual registers | [C--CodeGen](src/C--CodeGen) |
| Serialization | Write the bytecode container and its tables | [C--Serialization](src/C--Serialization) |
| Runtime | Load bytecode, execute calls/instructions, allocate and collect arrays | [native-jit](native-jit) |

The experimental x64 emitter generates individual machine-code instructions; it is not yet a complete execution backend for C-- programs. The current VM remains a bytecode interpreter.

## 10. Examples and tests

| Example | What it demonstrates | Expected output before VM's return message |
| --- | --- | --- |
| [hello.cminus](examples/hello.cminus) | Calls and native printing | 42, true, A |
| [functions.cminus](examples/functions.cminus) | Recursion, mutable parameters | 120, 8, 7 |
| [operators.cminus](examples/operators.cminus) | Precedence, division, remainder, short-circuit and char comparisons | 14, 3, 1, false, true, true, true, true, true |
| [scope.cminus](examples/scope.cminus) | Shadowing and an assignment-initialized for loop | 100, 5, 0, 1, 2 |
| [control.cminus](examples/control.cminus) | If / while / break / continue | 1, 3 |
| [sum.cminus](examples/sum.cminus) | Array accumulation | 20 |
| [arrays.cminus](examples/arrays.cminus) | Defaults, reference alias, jagged arrays | 0, 9, 16, false, true |
| [gc-stress.cminus](examples/gc-stress.cminus) | Reference survival during collection | 42, 99, 7, 13, 256 |

With compiler and runtime built, run all tutorial examples and verify their output:

```powershell
./src/tests/run-language-examples.ps1
ctest --test-dir native-jit/cmake-build-clang64-debug -V --no-tests=error
./src/tests/run-gc-free-list-reuse.ps1
```

The native emitter test checks instruction bytes for all 16 general-purpose registers and executes generated functions that return 64-bit constants. The GC regression checks allocation splitting and exact fits, expecting returned value 43. See [src/tests/README.md](src/tests/README.md).

### Build with sanitizers

After generating output.cmm, from the repository root:

```powershell
Push-Location native-jit
$env:PATH = 'C:\msys64\clang64\bin;C:\msys64\usr\bin;' + $env:PATH
cmake --preset clang64-asan
cmake --build --preset clang64-asan
.\cmake-build-clang64-asan\cmm_runtime.exe ..\output.cmm
Pop-Location
```
