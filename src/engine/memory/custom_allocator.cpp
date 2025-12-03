#include "custom_allocator.h"

#include <cstring>

CustomAllocator::CustomAllocator(int slotSize, int slotCount)
    : slotSize(slotSize)
    , slotCount(slotCount)
    , memory(nullptr)
    , used(nullptr)
    , usedCount(0)
{
    if (slotSize <= 0 || slotCount <= 0) {
        this->slotSize = 0;
        this->slotCount = 0;
        return;
    }

    // Allocate one large contiguous block of memory
    memory = new char[static_cast<std::size_t>(slotSize) * static_cast<std::size_t>(slotCount)];
    // Track which slots are used
    used = new bool[slotCount];
    std::memset(used, 0, static_cast<std::size_t>(slotCount) * sizeof(bool));
}

CustomAllocator::~CustomAllocator() {
    delete[] memory;
    delete[] used;
}

int CustomAllocator::alloc() {
    // First-fit: find the first free slot
    if (!used || !memory || slotCount == 0) {
        return -1;
    }

    for (int i = 0; i < slotCount; i++) {
        if (!used[i]) {
            used[i] = true;
            usedCount++;
            return i;  // Return the slot ID
        }
    }
    return -1; // Pool is full
}

void CustomAllocator::freeSlot(int id) {
    // Bounds checking and ensure it was actually used
    if (id >= 0 && id < slotCount && used && used[id]) {
        used[id] = false;
        usedCount--;
    }
}

void* CustomAllocator::getPtr(int id) const {
    // Convert slot ID to memory address
    if (!memory || id < 0 || id >= slotCount) {
        return nullptr;
    }
    return memory + (static_cast<std::size_t>(id) * slotSize);
}

float CustomAllocator::getUsagePercent() const {
    if (slotCount == 0) {
        return 0.0f;
    }
    // Calculate percentage of pool in use
    return static_cast<float>(usedCount) / static_cast<float>(slotCount) * 100.0f;
}
