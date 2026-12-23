#pragma once

// Holds a bounded list of raw JPEG photos. Arduino-free so it can be unit-tested
// on the host (see tests/host/run.sh). On the ESP32 the copies go to PSRAM.

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

#ifdef ARDUINO
#include <Arduino.h>
#include <esp_heap_caps.h>
#endif

class PhotoBatch {
public:
    // Returns a buffer of n bytes or nullptr; released with free().
    using Allocator = uint8_t *(*)(size_t);

    explicit PhotoBatch(size_t maxPhotos, Allocator alloc = &defaultAllocator)
        : max_(maxPhotos), alloc_(alloc) {}
    ~PhotoBatch() { clear(); }
    PhotoBatch(const PhotoBatch &) = delete;
    PhotoBatch &operator=(const PhotoBatch &) = delete;

    // Copies the JPEG. Returns the new count, -1 when full, -2 when len == 0
    // or the allocation fails (the batch is left unchanged).
    int add(const uint8_t *jpeg, size_t len) {
        if (!jpeg || len == 0) return -2;
        if (items_.size() >= max_) return -1;
        uint8_t *copy = alloc_(len);
        if (!copy) return -2;
        memcpy(copy, jpeg, len);
        items_.push_back({copy, len});
        return static_cast<int>(items_.size());
    }

    size_t count() const { return items_.size(); }
    size_t maxPhotos() const { return max_; }
    const uint8_t *data(size_t i) const { return items_[i].buf; }
    size_t size(size_t i) const { return items_[i].len; }

    void clear() {
        for (const Item &item : items_) free(item.buf);
        items_.clear();
    }

private:
    struct Item {
        uint8_t *buf;
        size_t len;
    };

public:
    // Default policy. On the ESP32 photos live ONLY in PSRAM (never silently in the
    // internal RAM that TLS and task stacks need) and ~1 MB of PSRAM stays free for
    // the camera frame buffers. On the host it is plain malloc.
    static uint8_t *defaultAllocator(size_t n) {
#ifdef ARDUINO
        constexpr size_t kPsramReserveBytes = 1024 * 1024;
        if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < n + kPsramReserveBytes) return nullptr;
        return static_cast<uint8_t *>(heap_caps_malloc(n, MALLOC_CAP_SPIRAM));
#else
        return static_cast<uint8_t *>(malloc(n));
#endif
    }

private:
    size_t max_;
    Allocator alloc_;
    std::vector<Item> items_;
};
