# C-- – Language guide

C-- is a statically typed experimental language. Its C# compiler generates bytecode; the C runtime interprets that bytecode. The x64 emitter is experimental and does not yet execute whole C-- programs as machine code.

## 1. Run your first program

Follow the compiler and native runtime build instructions in [README.md](README.md) (Windows: .NET 10 SDK, CMake and the MSYS2 clang64 toolchain). From the repository root:

```powershell
dotnet run --no-build -- examples/hello.cminus
.\native-jit\cmake-build-clang64-debug\cmm_runtime.exe output.cmm
```

[hello.cminus](examples/hello.cminus) contains two functions:

```c
meth Add(a: int, b: int) -> int {
    return a + b;
}
meth Main() {
    print_int(Add(19, 23));
    print_newline();
    print_bool(true);
    print_newline();
    print_char('A');
    print_newline();
}
```

The program prints 42, true and A on separate lines, then the runtime reports `returned value 0`. Compiler and runtime diagnostic dumps precede the output. The compiler overwrites `output.cmm` on successful compilation; do not execute an older file after a compiler error.

## 2. Variables and types

Declare a binding using `name: type = expression;`. Bindings are immutable unless marked `mut`.

```c
limit: int = 10;
mut count: int = 0;
count += 1;
ready: bool = count < limit;
letter: char = 'A';
```

| Type | Meaning | Example |
| --- | --- | --- |
| int | Integer | 42 |
| bool | Boolean | true |
| char | Character | 'A' |
| int[] | Array of integers | new int[4] |
| bool[] / char[] | Typed arrays | new bool[2] |

A missing function return annotation means no return value. The binder requires an explicitly typed initializer and matching operand/argument types. There is no implicit numeric-to-boolean conversion. A binding's immutability does not make its array elements immutable.

## 3. Operators and control flow

Arithmetic: `+ - * / %` on integers. Comparisons: `< <= > >=` on integers or characters of the same type; `== !=` on matching int, bool or char values. Boolean operators: `&& || !`. Unary minus negates an integer. Assignments: `= += -= *= /= %=` (numeric compound assignments require compatible operands and a mutable local, or an array element).

```c
meth Main() {
    mut n: int = 0;
    while (n < 5) {
        n += 1;
        if (n == 2) {
            continue;
        } else if (n == 4) {
            break;
        }
        print_int(n);
        print_newline();
    }
}
```

[control.cminus](examples/control.cminus) illustrates conditions, loops, continue and break; the verified output is 1 then 3. A for loop has initializer, boolean condition and update separated by semicolons.

## 4. Arrays: a complete exercise

[sum.cminus](examples/sum.cminus) creates an array, writes four elements and sums them. Compile and run it using the same two commands from section 1, replacing the source path.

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

Arrays are allocated on the managed heap and indexed from zero. The result is 20 and the runtime reports `returned value 20`, not OS exit code 20. Try changing the last element to 10: the expected result becomes 22.

## 5. Native functions

| Signature | Effect |
| --- | --- |
| print_int(int) | Prints an integer |
| print_bool(bool) | Prints true or false |
| print_char(char) | Prints a character |
| print_newline() | Prints a newline |

The printing functions do not automatically add line breaks. They are registered in [BoundNativeFunctions.cs](src/C--Compiler/binder/BoundNativeFunctions.cs) and implemented in [natives.c](native-jit/natives.c).

## 6. How compilation works

```text
source -> lexer -> parser (AST) -> binder (typed tree)
       -> IR builder -> control-flow analysis -> stack maps
       -> bytecode generator -> output.cmm -> C VM
```

- Lexer and parser: [src/C--Compiler](src/C--Compiler); syntax errors originate here.
- Binder: resolves locals, function signatures, types and mutability.
- IR and control flow: [lowering](src/C--Compiler/lowering); represent instructions and basic blocks.
- Stack maps identify live references for the garbage collector at relevant instructions.
- Code generator and serializer: [src/C--CodeGen](src/C--CodeGen), [src/C--Serialization](src/C--Serialization).
- Loader, VM, heap, GC and emitter: [native-jit](native-jit).

## 7. Current boundaries and verification

The public entry point is named Main (case sensitive), with no parameters. Do not assume C-compatible syntax: C-- uses meth, name-first declarations and explicit mutability. Strings, floating-point literals and comment syntax are not implemented by the current lexer; do not paste C/C# comments into these programs. Consult [ROADMAP.md](ROADMAP.md) for native runtime plans.

The root README now contains the complete language tutorial, including more runnable examples and a precedence reference. Use the script below to check all eight examples and an invalid immutable assignment.

For the GC regression, see [src/tests/README.md](src/tests/README.md). Run `./src/tests/run-language-examples.ps1` from the repository root to verify the documented examples. Native emitter tests use the CTest command in the root README.
