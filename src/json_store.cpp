#include <esp_heap_caps.h>
#include <memory>
#include "json_store.h"

#include <Arduino.h>
#include <LittleFS.h>

#include <cstddef>
#include <cstring>


namespace {

constexpr std::size_t kJsonStoreBasePathMax = 128;
constexpr std::size_t kJsonStoreTxPathCapacity =
    kJsonStoreBasePathMax + sizeof(".part");

bool build_tx_path(char* output, std::size_t capacity, const char* path,
                   const char* suffix) {
    if (output == nullptr || path == nullptr || suffix == nullptr) {
        return false;
    }

    const std::size_t path_length = std::strlen(path);
    const std::size_t suffix_length = std::strlen(suffix);
    if (path[0] != '/' || path_length == 0 || path_length >= capacity ||
        suffix_length + 1 > capacity - path_length) {
        return false;
    }

    std::memcpy(output, path, path_length);
    std::memcpy(output + path_length, suffix, suffix_length + 1);
    return true;
}

bool build_transaction_paths(const char* path, char* part_path,
                             char* bak_path) {
    return build_tx_path(part_path, kJsonStoreTxPathCapacity, path, ".part") &&
           build_tx_path(bak_path, kJsonStoreTxPathCapacity, path, ".bak");
}

}  // namespace

bool json_store_recover(const char* path) {
    char part_path[kJsonStoreTxPathCapacity];
    char bak_path[kJsonStoreTxPathCapacity];
    if (!build_transaction_paths(path, part_path, bak_path)) {
        return false;
    }

    const bool final_exists = LittleFS.exists(path);
    const bool part_exists = LittleFS.exists(part_path);
    const bool bak_exists = LittleFS.exists(bak_path);

    // Recovery truth table (F = final, P = .part, B = .bak):
    // F=0 P=0 B=0: no transaction exists; leave the final absent.
    // F=1 P=0 B=0: the final is authoritative; nothing needs recovery.
    // F=1 P=1 B=0: the final wins; discard the uncommitted part.
    // F=1 P=0 B=1: commit landed; keep the final and discard stale backup.
    // F=1 P=1 B=1: final wins; discard part first, then stale backup.
    // F=0 P=0 B=1: commit did not land; roll the backup forward to final.
    // F=0 P=1 B=1: restore backup as final, then discard uncommitted part.
    // F=0 P=1 B=0: no success was claimed; discard the lone part.
    if (!part_exists && !bak_exists) {
        return true;
    }

    if (final_exists) {
        if (part_exists && !LittleFS.remove(part_path)) {
            return false;
        }
        if (bak_exists && !LittleFS.remove(bak_path)) {
            return false;
        }
        return true;
    }

    if (bak_exists) {
        // Keep the backup untouched if rename fails so boot recovery can retry.
        if (!LittleFS.rename(bak_path, path)) {
            return false;
        }
        if (part_exists && !LittleFS.remove(part_path)) {
            return false;
        }
        return true;
    }

    return LittleFS.remove(part_path);
}

bool json_store_write_atomic(const char* path, const JsonDocument& doc) {
    char part_path[kJsonStoreTxPathCapacity];
    char bak_path[kJsonStoreTxPathCapacity];
    if (!build_transaction_paths(path, part_path, bak_path)) {
        return false;
    }

    // Fail before touching the committed library if the full snapshot did not fit.
    if (doc.overflowed()) return false;
    const size_t serialized = measureJson(doc);
    if (!serialized) return false;
    std::unique_ptr<char, decltype(&heap_caps_free)> body(
        static_cast<char*>(heap_caps_malloc(serialized + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)),
        heap_caps_free);
    if (!body || serializeJson(doc, body.get(), serialized + 1) != serialized) return false;

    // Resolve an earlier interrupted transaction before creating a new part.
    if (!json_store_recover(path)) {
        return false;
    }

    File staged = LittleFS.open(part_path, FILE_WRITE);
    if (!staged) {
        return false;
    }

    const auto* data = reinterpret_cast<const uint8_t*>(body.get());
    std::size_t total_written = 0;
    while (total_written < serialized) {
        const std::size_t written =
            staged.write(data + total_written, serialized - total_written);
        if (written == 0) {
            break;
        }
        total_written += written;
    }

    // Arduino's File::flush() is void. Calling it before close still forces
    // LittleFS to synchronize the staged bytes before the commit rename.
    staged.flush();
    staged.close();

    bool size_verified = false;
    if (total_written == serialized) {
        File verify = LittleFS.open(part_path, FILE_READ);
        if (verify) {
            size_verified = verify.size() == serialized;
            verify.close();
        }
    }

    if (total_written != serialized || !size_verified) {
        LittleFS.remove(part_path);
        return false;
    }

    // Recovery must have resolved every old backup. Refuse to overwrite an
    // unexpected survivor because it may be the last known-good payload.
    if (LittleFS.exists(bak_path)) {
        LittleFS.remove(part_path);
        return false;
    }

    const bool had_final = LittleFS.exists(path);
    if (had_final && !LittleFS.rename(path, bak_path)) {
        LittleFS.remove(part_path);
        return false;
    }

    // This rename is the commit point: success is never reported unless the
    // staged payload has reached the final path.
    if (!LittleFS.rename(part_path, path)) {
        if (had_final) {
            // If rollback fails, preserve .bak for the next boot recovery.
            LittleFS.rename(bak_path, path);
        }
        LittleFS.remove(part_path);
        return false;
    }

    if (had_final) {
        // A cleanup failure does not undo a completed commit. Recovery treats
        // the final as authoritative and will remove this inert backup later.
        LittleFS.remove(bak_path);
    }
    return true;
}

bool json_store_read(const char* path, JsonDocument& doc) {
    // Reads first resolve crash artifacts so callers never observe a missing
    // final while a recoverable backup is available.
    if (!json_store_recover(path)) {
        return false;
    }

    return json_store_read_unrecovered(path, doc);
}

bool json_store_read_unrecovered(const char* path, JsonDocument& doc) {
    File file = LittleFS.open(path, FILE_READ);
    if (!file) {
        return false;
    }

    const DeserializationError error = deserializeJson(doc, file);
    file.close();
    return !error;
}
