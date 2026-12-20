// Exercises the real export emitter (src/library_export.h) against the real
// Library struct, so a punctuation or escaping mistake fails on the host rather
// than producing an unparseable backup file on the device.

#include <unity.h>

#include <memory>
#include <string>

#include "library_export.h"
#include "model.h"

namespace {

struct StringSink {
    std::string text;
    void write(const char* data, size_t length) { text.append(data, length); }
};

std::string emit(const Library& library) {
    StringSink sink;
    library_export::write_library(sink, library);
    return sink.text;
}

std::string escape(const char* value) {
    StringSink sink;
    library_export::write_escaped_string(sink, value);
    return sink.text;
}

void set_str(char* destination, size_t capacity, const char* value) {
    snprintf(destination, capacity, "%s", value);
}

// A minimal recursive-descent JSON validator. It does not build a tree; it only
// answers "is this document well formed", which is exactly the property the
// emitter has to guarantee.
class JsonValidator {
public:
    explicit JsonValidator(const std::string& text) : text_(text) {}

    bool valid() {
        skip_space();
        if (!value()) return false;
        skip_space();
        return position_ == text_.size();
    }

private:
    const std::string& text_;
    size_t position_ = 0;

    bool at_end() const { return position_ >= text_.size(); }
    char peek() const { return at_end() ? '\0' : text_[position_]; }

    void skip_space() {
        while (!at_end() && (text_[position_] == ' ' || text_[position_] == '\n' ||
                             text_[position_] == '\r' || text_[position_] == '\t')) {
            ++position_;
        }
    }

    bool literal(const char* word) {
        const size_t length = strlen(word);
        if (text_.compare(position_, length, word) != 0) return false;
        position_ += length;
        return true;
    }

    bool string_value() {
        if (peek() != '"') return false;
        ++position_;
        while (!at_end()) {
            const unsigned char byte = static_cast<unsigned char>(text_[position_]);
            if (byte == '"') {
                ++position_;
                return true;
            }
            if (byte == '\\') {
                ++position_;
                if (at_end()) return false;
                const char escaped = text_[position_++];
                if (escaped == 'u') {
                    for (int i = 0; i < 4; ++i) {
                        if (at_end() || !isxdigit(static_cast<unsigned char>(
                                            text_[position_]))) {
                            return false;
                        }
                        ++position_;
                    }
                } else if (strchr("\"\\/bfnrt", escaped) == nullptr) {
                    return false;
                }
                continue;
            }
            // A raw control character inside a string is invalid JSON.
            if (byte < 0x20) return false;
            ++position_;
        }
        return false;
    }

    bool number_value() {
        const size_t start = position_;
        if (peek() == '-') ++position_;
        while (!at_end() && isdigit(static_cast<unsigned char>(text_[position_]))) {
            ++position_;
        }
        return position_ > start;
    }

    bool array_value() {
        ++position_;  // consume '['
        skip_space();
        if (peek() == ']') {
            ++position_;
            return true;
        }
        while (true) {
            skip_space();
            if (!value()) return false;
            skip_space();
            if (peek() == ',') {
                ++position_;
                continue;
            }
            if (peek() == ']') {
                ++position_;
                return true;
            }
            return false;
        }
    }

    bool object_value() {
        ++position_;  // consume '{'
        skip_space();
        if (peek() == '}') {
            ++position_;
            return true;
        }
        while (true) {
            skip_space();
            if (!string_value()) return false;
            skip_space();
            if (peek() != ':') return false;
            ++position_;
            skip_space();
            if (!value()) return false;
            skip_space();
            if (peek() == ',') {
                ++position_;
                continue;
            }
            if (peek() == '}') {
                ++position_;
                return true;
            }
            return false;
        }
    }

    bool value() {
        if (at_end()) return false;
        switch (peek()) {
            case '{': return object_value();
            case '[': return array_value();
            case '"': return string_value();
            case 't': return literal("true");
            case 'f': return literal("false");
            case 'n': return literal("null");
            default: return number_value();
        }
    }
};

std::unique_ptr<Library> make_library() {
    // ~4 MB on the device this lives in PSRAM; on the host the heap is fine,
    // but it must not go on the stack.
    std::unique_ptr<Library> library(new Library());
    memset(library.get(), 0, sizeof(Library));
    library->schema = 1;
    return library;
}

void expect_valid_json(const std::string& text, const char* label) {
    JsonValidator validator(text);
    if (!validator.valid()) {
        TEST_FAIL_MESSAGE(label);
    }
}

}  // namespace

void setUp() {}
void tearDown() {}

void test_empty_library_is_valid_json() {
    auto library = make_library();
    const std::string json = emit(*library);
    TEST_ASSERT_EQUAL_STRING("{\"schema\":1,\"sections\":[]}", json.c_str());
    expect_valid_json(json, "empty library is not valid JSON");
}

void test_multi_section_multi_item_is_valid_json() {
    auto library = make_library();
    library->section_count = 3;
    for (uint8_t s = 0; s < 3; ++s) {
        Section& section = library->sections[s];
        set_str(section.id, SECTION_ID_MAX, "sec01");
        set_str(section.name, SECTION_NAME_MAX, "Günlük Kelimeler");
        section.order = (s == 1) ? ORDER_SHUFFLE : ORDER_SEQUENTIAL;
        section.reveal = (s == 2) ? REVEAL_TAP : REVEAL_ALWAYS;
        section.transition = static_cast<TransitionType>(s);
        section.dwell_mode = (s == 1) ? DWELL_FIXED : DWELL_AUTO;
        section.fixed_dwell_s = 12;
        section.study_mode = static_cast<StudyMode>(s);
        section.item_count = 4;
        for (uint16_t i = 0; i < 4; ++i) {
            Item& item = section.items[i];
            set_str(item.id, ITEM_ID_MAX, "itm001");
            set_str(item.top, ITEM_TEXT_MAX, "Üşengeç");
            set_str(item.bottom, ITEM_TEXT_MAX, "ıspanak / ÇĞİÖŞÜ");
            item.enabled = (i % 2) == 0;
            item.starred = (i % 3) == 0;
            item.difficulty = static_cast<uint8_t>(i % 3);
            item.order = i;
        }
    }

    const std::string json = emit(*library);
    expect_valid_json(json, "multi-section library is not valid JSON");

    // dwell_s is emitted only for fixed-dwell sections, exactly once here.
    size_t dwell_occurrences = 0;
    for (size_t at = json.find("\"dwell_s\""); at != std::string::npos;
         at = json.find("\"dwell_s\"", at + 1)) {
        ++dwell_occurrences;
    }
    TEST_ASSERT_EQUAL_UINT32(1, dwell_occurrences);

    // Every enum spelling must be one deserialize_library() accepts.
    TEST_ASSERT_TRUE(json.find("\"order\":\"sequential\"") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("\"order\":\"shuffle\"") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("\"reveal\":\"tap\"") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("\"transition\":\"crossfade\"") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("\"transition\":\"slide\"") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("\"transition\":\"none\"") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("\"study_mode\":\"all\"") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("\"study_mode\":\"starred\"") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("\"study_mode\":\"weighted\"") != std::string::npos);
}

void test_hostile_text_stays_valid_json() {
    auto library = make_library();
    library->section_count = 1;
    Section& section = library->sections[0];
    set_str(section.id, SECTION_ID_MAX, "s\"1");
    set_str(section.name, SECTION_NAME_MAX, "Back\\slash \"quoted\"");
    section.item_count = 1;
    Item& item = section.items[0];
    set_str(item.id, ITEM_ID_MAX, "i1");
    set_str(item.top, ITEM_TEXT_MAX, "quote\" backslash\\ tab\t newline\n");
    set_str(item.bottom, ITEM_TEXT_MAX, "bell\x07 vertical\x0B unit\x1F");

    const std::string json = emit(*library);
    expect_valid_json(json, "hostile text broke the JSON stream");

    // Control characters must be escaped, never emitted raw.
    TEST_ASSERT_TRUE(json.find('\t') == std::string::npos);
    TEST_ASSERT_TRUE(json.find('\n') == std::string::npos);
    TEST_ASSERT_TRUE(json.find('\x07') == std::string::npos);
    TEST_ASSERT_TRUE(json.find("\\u0007") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("\\u001F") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("\\t") != std::string::npos);
    TEST_ASSERT_TRUE(json.find("\\\\") != std::string::npos);
}

void test_escaping_rules() {
    TEST_ASSERT_EQUAL_STRING("\"\"", escape("").c_str());
    TEST_ASSERT_EQUAL_STRING("\"\"", escape(nullptr).c_str());
    TEST_ASSERT_EQUAL_STRING("\"a\\\"b\"", escape("a\"b").c_str());
    TEST_ASSERT_EQUAL_STRING("\"a\\\\b\"", escape("a\\b").c_str());
    TEST_ASSERT_EQUAL_STRING("\"\\b\\f\\n\\r\\t\"", escape("\b\f\n\r\t").c_str());
    // Forward slash is legal unescaped and must not be touched.
    TEST_ASSERT_EQUAL_STRING("\"a/b\"", escape("a/b").c_str());
    // UTF-8 continuation bytes pass through so Turkish text survives.
    TEST_ASSERT_EQUAL_STRING("\"ÇĞİÖŞÜ\"", escape("ÇĞİÖŞÜ").c_str());
}

void test_full_library_streams_without_truncation() {
    auto library = make_library();
    library->section_count = MAX_SECTIONS;
    for (uint8_t s = 0; s < MAX_SECTIONS; ++s) {
        Section& section = library->sections[s];
        set_str(section.id, SECTION_ID_MAX, "sec");
        set_str(section.name, SECTION_NAME_MAX, "Deck");
        section.item_count = MAX_ITEMS;
        for (uint16_t i = 0; i < MAX_ITEMS; ++i) {
            Item& item = section.items[i];
            set_str(item.id, ITEM_ID_MAX, "id");
            memset(item.top, 'A', ITEM_TEXT_MAX - 1);
            item.top[ITEM_TEXT_MAX - 1] = '\0';
            memset(item.bottom, 'B', ITEM_TEXT_MAX - 1);
            item.bottom[ITEM_TEXT_MAX - 1] = '\0';
            item.order = i;
        }
    }

    const std::string json = emit(*library);
    expect_valid_json(json, "a full library does not emit valid JSON");
    // Sanity: a full library really is multi-megabyte, which is the whole
    // reason this path may not build one String first.
    TEST_ASSERT_TRUE(json.size() > 4u * 1024u * 1024u);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_empty_library_is_valid_json);
    RUN_TEST(test_multi_section_multi_item_is_valid_json);
    RUN_TEST(test_hostile_text_stays_valid_json);
    RUN_TEST(test_escaping_rules);
    RUN_TEST(test_full_library_streams_without_truncation);
    return UNITY_END();
}
