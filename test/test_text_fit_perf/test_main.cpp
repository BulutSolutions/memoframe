#include <unity.h>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>

static size_t utf8_char_count_baseline(const char* s) {
    if (!s) return 0;
    size_t count = 0;
    while (*s) {
        if ((*s & 0xC0) != 0x80) count++;
        s++;
    }
    return count;
}

static size_t utf8_char_count_fast(const char* s) {
    if (!s) return 0;
    size_t count = 0;
    const uint8_t* ptr = reinterpret_cast<const uint8_t*>(s);
    while (*ptr) {
        if ((reinterpret_cast<uintptr_t>(ptr) & 3U) == 0) {
            while (true) {
                uint32_t w = *reinterpret_cast<const uint32_t*>(ptr);
                if (((w - 0x01010101u) & ~w & 0x80808080u) != 0 || (w & 0x80808080u) != 0) {
                    break;
                }
                count += 4;
                ptr += 4;
            }
        }
        if (!*ptr) break;
        if ((*ptr & 0xC0) != 0x80) count++;
        ptr++;
    }
    return count;
}

void test_utf8_count_correctness() {
    TEST_ASSERT_EQUAL(0, utf8_char_count_fast(""));
    TEST_ASSERT_EQUAL(5, utf8_char_count_fast("Hello"));
    TEST_ASSERT_EQUAL(11, utf8_char_count_fast("Hello World"));
    TEST_ASSERT_EQUAL(6, utf8_char_count_fast("Türkçe")); // T, ü (2b), r, k, ç (2b), e = 6 chars
    TEST_ASSERT_EQUAL(11, utf8_char_count_fast("İstanbul ❤️"));
}

void test_benchmark_utf8_char_count() {
    std::string test_str = "The quick brown fox jumps over the lazy dog. Continuous improvement and rapid optimization for embedded microcontrollers!";
    constexpr int kIters = 100000;

    const auto start1 = std::chrono::high_resolution_clock::now();
    size_t c1 = 0;
    for (int i = 0; i < kIters; ++i) {
        c1 += utf8_char_count_baseline(test_str.c_str());
    }
    const auto end1 = std::chrono::high_resolution_clock::now();
    const auto elapsed1_us = std::chrono::duration_cast<std::chrono::microseconds>(end1 - start1).count();

    const auto start2 = std::chrono::high_resolution_clock::now();
    size_t c2 = 0;
    for (int i = 0; i < kIters; ++i) {
        c2 += utf8_char_count_fast(test_str.c_str());
    }
    const auto end2 = std::chrono::high_resolution_clock::now();
    const auto elapsed2_us = std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count();

    TEST_ASSERT_EQUAL(c1, c2);

    std::printf("\n[BENCHMARK] UTF-8 Count Baseline (%d ops): %lld us (%.2f ns/op)\n",
                kIters, static_cast<long long>(elapsed1_us), (elapsed1_us * 1000.0) / kIters);
    std::printf("[BENCHMARK] UTF-8 Count SWAR Fast (%d ops): %lld us (%.2f ns/op) -> %.2fx speedup\n",
                kIters, static_cast<long long>(elapsed2_us), (elapsed2_us * 1000.0) / kIters,
                static_cast<double>(elapsed1_us) / elapsed2_us);
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_utf8_count_correctness);
    RUN_TEST(test_benchmark_utf8_char_count);
    return UNITY_END();
}
