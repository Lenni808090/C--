# GC free-list reuse regression

Run from the repository root using PowerShell:

```powershell
./src/tests/run-gc-free-list-reuse.ps1
```

The runner builds the C# compiler and the current native interpreter, compiles
`gc-free-list-reuse.cminus`, and runs it with a five-second timeout. The unfinished
JIT emitter is excluded from this interpreter-only build. The test uses the
current runtime sources and the normal 1 MiB heap. Build products and logs go into
`obj/gc-free-list-reuse/`; the root `output.cmm` is not overwritten.

Expected correct result: `returned value 43`. A timeout, crash, or different
result fails the test. A timeout alone is not a diagnosis of the underlying cause.

The runner also executes `native-jit/tests/heap_reuse_test.c`, covering exact
fits, splitting at the head and middle of the free list, remainders too small
for a free-list node, and repeated GC walks after array initialization.

Before the fix, this program hung during the second GC. On the current Windows
x64 layout, an array uses 24 bytes of header/length plus 16 bytes per element:

1. `prefix` occupies 40 bytes and `large` occupies 960,024 bytes, leaving 88,512
   bytes in the 1,048,576-byte heap.
2. Neither is live when `small` is allocated. `small` needs 96,024 bytes, so
   allocation triggers GC, merges the dead arrays into a 960,064-byte free block,
   and reuses that block.
3. The old runtime overwrote its size with 96,024 without making a valid
   free block from the 864,040-byte remainder.
4. In the old runtime, allocating `next` needed 800,024 bytes and triggered
   another GC. `small` is still
   live because the return expression uses it. The sweep advances by its new
   size into the old array payload. It interprets element data as a block header
   with size zero, preventing the sweep from advancing. The initial `prefix`
   allocation puts this bogus size field inside a zero-initialized integer
   payload, so the failure does not depend on uninitialized struct padding.

This program does not call GC directly or change heap limits. All four arrays
fit individually, and the live arrays together fit within the heap. After the
allocator correctly splits free blocks, `next` fits into the 864,040-byte
remainder. Retain this test as a regression check.

The repaired allocator keeps smaller-than-node remainders in the allocated block;
array initialization preserves that full size, rather than shrinking the header
back to the requested size.

The compiler also accepts a source file as its first argument:

```powershell
dotnet run --project ./C--.csproj -- ./src/tests/gc-free-list-reuse.cminus
```

That command compiles only, writing `output.cmm` in the current working directory.

## Language tutorial regression

Build the compiler and native runtime as described in the root README, then run:

```powershell
./src/tests/run-language-examples.ps1
```

The runner compiles all eight documented programs in separate ignored build directories, checks their exact final output (including all ordered character comparison operators), and confirms that immutable reassignment is rejected with BND014. It never overwrites the root output.cmm.
