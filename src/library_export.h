#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

#include "model.h"

// Header-only JSON emitter for the library export.
//
// Deliberately free of Arduino and ArduinoJson so the native test suite can
// exercise the real emitter against the real Library struct instead of a
// re-implementation. `library_store.cpp` adapts an Arduino `Print` to the Sink
// concept; the native test adapts a std::string.
//
// A Sink must provide:  void write(const char* data, size_t length);
namespace library_export {

template <typename Sink>
inline void put(Sink& out, const char* text) {
    size_t length = 0;
    while (text[length] != '\0') ++length;
    out.write(text, length);
}

template <typename Sink>
inline void put_char(Sink& out, char value) {
    out.write(&value, 1);
}

template <typename Sink>
inline void put_uint(Sink& out, uint32_t value) {
    char buffer[11];
    const int written = snprintf(buffer, sizeof(buffer), "%lu",
                                 static_cast<unsigned long>(value));
    if (written > 0) out.write(buffer, static_cast<size_t>(written));
}

// Writes `value` as a complete JSON string, quotes included.
//
// Escapes exactly what RFC 8259 requires: the quote, the backslash, and every
// control character below 0x20. Bytes at or above 0x80 are passed through
// untouched so Turkish text stays valid UTF-8 rather than being mangled into
// \u escapes.
template <typename Sink>
inline void write_escaped_string(Sink& out, const char* value) {
    put_char(out, '"');
    if (value != nullptr) {
        for (const char* cursor = value; *cursor != '\0'; ++cursor) {
            const unsigned char byte = static_cast<unsigned char>(*cursor);
            switch (byte) {
                case '"':  put(out, "\\\""); continue;
                case '\\': put(out, "\\\\"); continue;
                case '\b': put(out, "\\b"); continue;
                case '\f': put(out, "\\f"); continue;
                case '\n': put(out, "\\n"); continue;
                case '\r': put(out, "\\r"); continue;
                case '\t': put(out, "\\t"); continue;
                default: break;
            }
            if (byte < 0x20) {
                char escape[7];
                const int written =
                    snprintf(escape, sizeof(escape), "\\u%04X", byte);
                if (written > 0) out.write(escape, static_cast<size_t>(written));
                continue;
            }
            put_char(out, static_cast<char>(byte));
        }
    }
    put_char(out, '"');
}

// Field order and naming mirror serialize_library() in library_store.cpp, so an
// exported file can be fed straight back into library_store_import_json().
// Callers hold the model mutex for the duration.
template <typename Sink>
inline void write_library(Sink& out, const Library& library) {
    put(out, "{\"schema\":");
    put_uint(out, library.schema);
    put(out, ",\"sections\":[");

    for (size_t s = 0; s < library.section_count; ++s) {
        const Section& section = library.sections[s];
        if (s > 0) put_char(out, ',');

        put(out, "{\"id\":");
        write_escaped_string(out, section.id);
        put(out, ",\"name\":");
        write_escaped_string(out, section.name);
        put(out, ",\"order\":\"");
        put(out, (section.order == ORDER_SHUFFLE) ? "shuffle" : "sequential");
        put(out, "\",\"reveal\":\"");
        put(out, (section.reveal == REVEAL_TAP) ? "tap" : "always");
        put(out, "\",\"transition\":\"");
        put(out, (section.transition == TRANSITION_SLIDE)
                     ? "slide"
                     : (section.transition == TRANSITION_NONE ? "none"
                                                              : "crossfade"));
        put(out, "\",\"dwell\":\"");
        put(out, (section.dwell_mode == DWELL_AUTO) ? "auto" : "fixed");
        put_char(out, '"');
        if (section.dwell_mode == DWELL_FIXED) {
            put(out, ",\"dwell_s\":");
            put_uint(out, section.fixed_dwell_s);
        }
        put(out, ",\"study_mode\":\"");
        put(out, (section.study_mode == STUDY_STARRED_ONLY)
                     ? "starred"
                     : ((section.study_mode == STUDY_WEIGHTED_SRS) ? "weighted"
                                                                   : "all"));
        put(out, "\",\"items\":[");

        for (size_t i = 0; i < section.item_count; ++i) {
            const Item& item = section.items[i];
            if (i > 0) put_char(out, ',');
            put(out, "{\"id\":");
            write_escaped_string(out, item.id);
            put(out, ",\"top\":");
            write_escaped_string(out, item.top);
            put(out, ",\"bottom\":");
            write_escaped_string(out, item.bottom);
            put(out, ",\"enabled\":");
            put(out, item.enabled ? "true" : "false");
            put(out, ",\"starred\":");
            put(out, item.starred ? "true" : "false");
            put(out, ",\"difficulty\":");
            put_uint(out, item.difficulty);
            put(out, ",\"order\":");
            put_uint(out, item.order);
            put_char(out, '}');
        }

        put(out, "]}");
    }

    put(out, "]}");
}

}  // namespace library_export
