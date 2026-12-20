#include "Headers/VM.h"
#include "Headers/Gc.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "FAIL at line %d: %s\n", __LINE__, #condition); \
        exit(1); \
    } \
} while (0)

static FreeBlock* AddFreeBlock(Vm* vm, u32 size) {
    FreeBlock* block = (FreeBlock*)TryBumpAlloc(vm, size);
    CHECK(block != NULL);
    block->base = (ObjHeader){.size = size, .kind = BlockFree};
    block->next = NULL;
    return block;
}

static void TestReuse(u32 blockSize, u32 requested, bool atHead) {
    Vm vm = {0};
    InitHeap(&vm);
    FreeBlock* prefix = atHead ? NULL : AddFreeBlock(&vm, 24);
    FreeBlock* block = AddFreeBlock(&vm, blockSize);
    FreeBlock* suffix = AddFreeBlock(&vm, 24);
    block->next = suffix;
    vm.heap.freeList = prefix != NULL ? prefix : block;
    if (prefix != NULL) { prefix->next = block; }

    CHECK(TryFeeListAlloc(&vm, blockSize + 24) == NULL);
    CHECK(block->next == suffix);

    ObjHeader* allocated = TryFeeListAlloc(&vm, requested);
    CHECK(allocated == &block->base);
    CHECK(vm.heap.freeList == (prefix != NULL ? prefix :
        (blockSize - requested >= sizeof(FreeBlock) ?
            (FreeBlock*)((u8*)block + requested) : suffix)));
    FreeBlock* following = prefix != NULL ? prefix->next : vm.heap.freeList;
    if (blockSize - requested >= sizeof(FreeBlock)) {
        CHECK(allocated->size == requested);
        CHECK((u8*)following == (u8*)block + requested);
        CHECK(following->base.size == blockSize - requested);
        CHECK(following->base.kind == BlockFree);
        CHECK(!following->base.mark);
        CHECK(following->next == suffix);
    } else {
        CHECK(allocated->size == blockSize);
        CHECK(following == suffix);
    }
    FreeHeap(&vm);
}

static void TestArrayPreservesSmallRemainder(u32 blockSize) {
    RuntimeTypeDesc types[2] = {
        {.kind = TYPE_INT},
        {.kind = TYPE_ARRAY, .elementTypeId = 0, .hasElementTypeId = true},
    };
    Program program = {.typeTable = types, .typeTableLength = 2};
    Vm vm = {.program = &program, .depth = -1};
    InitHeap(&vm);
    FreeBlock* block = AddFreeBlock(&vm, blockSize);
    vm.heap.freeList = block;
    // Exhaust fresh space using the allocator, so array creation uses the list.
    // This filler is a valid free block for the subsequent sweep.
    u32 tailSize = (u32)(vm.heap.end - vm.heap.current);
    FreeBlock* tail = AddFreeBlock(&vm, tailSize);

    ArrayObject* array = AllocateArrayObject(&vm, 1, 1);
    CHECK((void*)array == (void*)block);
    CHECK(array->header.size == blockSize);
    CHECK(array->header.kind == BlockObject);
    CHECK(array->length == 1);
    CHECK(array->elements[0].type == VAL_INT);
    CHECK(array->elements[0].rawData == 0);

    // Retain the object during this sweep and check the next block boundary.
    array->header.mark = true;
    MarkAndSweep(&vm);
    CHECK(vm.heap.freeList == tail);
    CHECK(tail->base.size == tailSize);
    CHECK(!array->header.mark);
    // Now reclaim it too: the walk must still terminate on a second sweep.
    MarkAndSweep(&vm);
    CHECK(block->base.kind == BlockFree);
    CHECK(block->base.size == blockSize);
    FreeHeap(&vm);
}

int main(void) {
    Vm vm = {.depth = -1};
    InitHeap(&vm);
    ObjHeader* tiny = AllocHeapObject(&vm, 1);
    CHECK(tiny != NULL);
    CHECK(tiny->size >= sizeof(FreeBlock));
    tiny->kind = BlockObject;
    tiny->mark = false;
    MarkAndSweep(&vm);
    CHECK(vm.heap.freeList == (FreeBlock*)tiny);
    FreeHeap(&vm);

    for (int atHead = 0; atHead <= 1; atHead++) {
        TestReuse(40, 40, atHead != 0);   // Exact fit.
        TestReuse(48, 40, atHead != 0);   // Eight-byte remainder: consume whole.
        TestReuse(56, 40, atHead != 0);   // Sixteen-byte remainder: consume whole.
        TestReuse(64, 40, atHead != 0);   // Smallest usable remainder.
        TestReuse(184, 40, atHead != 0);  // Large split.
    }
    TestArrayPreservesSmallRemainder(48);
    TestArrayPreservesSmallRemainder(56);
    printf("PASS: heap splitting, exact fits, small remainders and GC walks\n");
    return 0;
}
