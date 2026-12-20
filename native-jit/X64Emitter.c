//
// Created by leona on 26.06.2026.
//

#include "Headers/X64Emitter.h"

#include <stdio.h>
#include <stdlib.h>

enum {
    REX_W = 0x48,
    REX_B = 0x01,
    MOV_REG_IMM = 0xB8,
    RET = 0xC3,
};

void EmitMoveRegImm64(JitMemBuffer* buffer, X64_REGS reg, i64 immediate) {
    if ((u32)reg > X64_R15) {
        fprintf(stderr, "invalid x64 register\n");
        exit(1);
    }

    // The opcode holds the low three register bits. REX.B selects R8-R15.
    EmitByte(buffer, (u8)(REX_W | (reg >= X64_R8 ? REX_B : 0)));
    EmitByte(buffer, (u8)(MOV_REG_IMM + (reg & 7)));

    // Emit the full 64-bit bit pattern, least significant byte first.
    u64 bits = (u64)immediate;
    for (u32 i = 0; i < sizeof(bits); i++) {
        EmitByte(buffer, (u8)bits);
        bits >>= 8;
    }
}

void EmitReturn(JitMemBuffer* buffer) {
    EmitByte(buffer, RET);
}
