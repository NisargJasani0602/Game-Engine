#ifndef CUSTOM_ALLOCATOR_H
#define CUSTOM_ALLOCATOR_H

#include <cstddef>
#include <new>
#include <utility>

/**
 * CustomAllocator: A fixed-size memory pool allocator
 */
class CustomAllocator {
public:
    /**
     * Constructor: Allocates the entire memory pool upfront
     * @param slotSize - Size in bytes of each slot
     * @param slotCount - Total number of slots to allocate
     */
    CustomAllocator(int slotSize, int slotCount);
    
    /**
     * Destructor: Frees the memory pool
     */
    ~CustomAllocator();

    // Prevent copying
    CustomAllocator(const CustomAllocator&) = delete;
    CustomAllocator& operator=(const CustomAllocator&) = delete;

    /**
     * Allocate a slot from the pool
     * @return Slot ID (index) on success, -1 if pool is full
     */
    int alloc();

    /**
     * Free a previously allocated slot
     * @param id - The slot ID returned from alloc()
     */
    void freeSlot(int id);

    /**
     * Get a raw pointer to the memory at a given slot
     * @param id - The slot ID
     * @return Raw pointer to the slot's memory
     */
    void* getPtr(int id) const;

    /**
     * Type-safe placement-new helper.
     * Returns nullptr if the pool is full or the slot size is too small.
     */
    template <typename T, typename... Args>
    T* construct(int& outId, Args&&... args);

    /**
     * Destroy an object allocated from the pool and free the slot.
     */
    template <typename T>
    void destroy(int id, T* object);

    /**
     * Check whether the allocator can fit the requested type.
     */
    template <typename T>
    bool canHold() const { return sizeof(T) <= static_cast<std::size_t>(slotSize); }

    /**
     * Get allocation statistics
     */
    int getUsedCount() const { return usedCount; }
    int getTotalCount() const { return slotCount; }
    float getUsagePercent() const;

private:
    int slotSize;
    int slotCount;
    char* memory;
    bool* used;
    int usedCount; // Efficiently track usage
};

template <typename T, typename... Args>
T* CustomAllocator::construct(int& outId, Args&&... args)
{
    if (!canHold<T>()) {
        outId = -1;
        return nullptr;
    }

    const int id = alloc();
    if (id < 0) {
        outId = -1;
        return nullptr;
    }

    void* slot = getPtr(id);
    if (!slot) {
        outId = -1;
        freeSlot(id);
        return nullptr;
    }

    outId = id;
    return new (slot) T(std::forward<Args>(args)...);
}

template <typename T>
void CustomAllocator::destroy(int id, T* object)
{
    if (object) {
        object->~T();
    }
    freeSlot(id);
}

#endif // CUSTOM_ALLOCATOR_H
