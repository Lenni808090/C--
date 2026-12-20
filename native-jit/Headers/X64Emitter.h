//
// Created by leona on 26.06.2026.
//

#ifndef CMINUSRUNTIME_X64EMITTER_H
#define CMINUSRUNTIME_X64EMITTER_H

#include "JitMemory.h"

// Values follow the x64 hardware register numbers.
typedef enum {
    X64_RAX = 0,
    X64_RCX,
    X64_RDX,
    X64_RBX,
    X64_RSP,
    X64_RBP,
    X64_RSI,
    X64_RDI,
    X64_R8,
    X64_R9,
    X64_R10,
    X64_R11,
    X64_R12,
    X64_R13,
    X64_R14,
    X64_R15,
} X64_REGS;

void EmitMoveRegImm64(JitMemBuffer* buffer, X64_REGS reg, i64 immediate);
void EmitReturn(JitMemBuffer* buffer);
#endif //CMINUSRUNTIME_X64EMITTER_H
