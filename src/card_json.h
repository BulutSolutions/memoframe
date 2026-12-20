#pragma once

#include <ArduinoJson.h>
#include <esp_heap_caps.h>

// The display and Wi-Fi need internal RAM while a complete deck is in flight.
// Keep the document pools and copied card text in external memory.
class CardJsonAllocator final : public ArduinoJson::Allocator {
public:
    void* allocate(size_t bytes) override {
        return heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
    void* reallocate(void* data, size_t bytes) override {
        return heap_caps_realloc(data, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
    void deallocate(void* data) override { heap_caps_free(data); }
};

inline ArduinoJson::Allocator* card_json_allocator() {
    static CardJsonAllocator allocator;
    return &allocator;
}
