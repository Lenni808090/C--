#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "X64Emitter.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

// Check every destination as bytes. Executing a move into RSP, for example,
// would overwrite the stack pointer used by RET.
static int TestEncoding(void) {
    const X64_REGS registers[] = {
        X64_RAX, X64_RCX, X64_RDX, X64_RBX, X64_RSP, X64_RBP, X64_RSI, X64_RDI,
        X64_R8, X64_R9, X64_R10, X64_R11, X64_R12, X64_R13, X64_R14, X64_R15,
    };
    const u8 expected[][2] = {
        {0x48, 0xB8}, {0x48, 0xB9}, {0x48, 0xBA}, {0x48, 0xBB},
        {0x48, 0xBC}, {0x48, 0xBD}, {0x48, 0xBE}, {0x48, 0xBF},
        {0x49, 0xB8}, {0x49, 0xB9}, {0x49, 0xBA}, {0x49, 0xBB},
        {0x49, 0xBC}, {0x49, 0xBD}, {0x49, 0xBE}, {0x49, 0xBF},
    };
    const u8 immediateAndReturn[] = {0xEF, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0x01, 0xC3};
    for (size_t i = 0; i < sizeof(registers) / sizeof(registers[0]); i++) {
        u8 bytes[11];
        JitMemBuffer buffer = {bytes, bytes, bytes + sizeof(bytes)};
        EmitMoveRegImm64(&buffer, registers[i], INT64_C(0x0123456789ABCDEF));
        EmitReturn(&buffer);
        if (GetJitMemOffset(&buffer) != sizeof(bytes) ||
            memcmp(bytes, expected[i], 2) != 0 ||
            memcmp(bytes + 2, immediateAndReturn, sizeof(immediateAndReturn)) != 0) {
            fprintf(stderr, "Incorrect MOV/RET encoding for register %zu\n", i);
            return 1;
        }
    }
    return 0;
}

static int TestReturnValue(i64 expected) {
    typedef i64 (*GeneratedFunction)(void);
    GeneratedFunction function;
    JitMemBuffer buffer;
    InitJitMemBuffer(&buffer, 11);
    EmitMoveRegImm64(&buffer, X64_RAX, expected);
    EmitReturn(&buffer);
    if (!FlushInstructionCache(GetCurrentProcess(), buffer.start, GetJitMemOffset(&buffer))) {
        fprintf(stderr, "FlushInstructionCache failed\n");
        FreeJitMemBuffer(&buffer);
        return 1;
    }

    _Static_assert(sizeof(function) == sizeof(buffer.start), "Expected Windows x64 pointers");
    memcpy(&function, &buffer.start, sizeof(function));
    i64 result = function();
    FreeJitMemBuffer(&buffer);
    if (result != expected) {
        fprintf(stderr, "Expected %" PRId64 ", got %" PRId64 "\n", expected, result);
        return 1;
    }
    printf("Generated function returned %" PRId64 "\n", result);
    return 0;
}

int main(void) {
    if (TestEncoding()) {
        return 1;
    }
    const i64 values[] = {42, 0, -1, INT64_MIN, INT64_MAX, INT64_C(0x0123456789ABCDEF)};
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
        if (TestReturnValue(values[i])) {
            return 1;
        }
    }
    return 0;
}
