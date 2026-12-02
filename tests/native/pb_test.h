// Minimal dependency-free test harness.
#pragma once

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace pbtest {

struct Case {
    const char* name;
    std::function<void()> fn;
};

inline std::vector<Case>& registry() {
    static std::vector<Case> r;
    return r;
}
inline int& failures() {
    static int f = 0;
    return f;
}
struct Registrar {
    Registrar(const char* name, std::function<void()> fn) { registry().push_back({name, std::move(fn)}); }
};

inline void fail(const char* file, int line, const std::string& what) {
    ++failures();
    std::printf("    FAIL %s:%d: %s\n", file, line, what.c_str());
}

}  // namespace pbtest

#define PB_TEST(name)                                              \
    static void pbtest_##name();                                   \
    static pbtest::Registrar pbtest_reg_##name(#name, pbtest_##name); \
    static void pbtest_##name()

#define PB_CHECK(cond) \
    do { if (!(cond)) pbtest::fail(__FILE__, __LINE__, #cond); } while (0)

#define PB_CHECK_NEAR(a, b, eps)                                                   \
    do {                                                                           \
        const double pb_a = static_cast<double>(a), pb_b = static_cast<double>(b); \
        if (!(std::fabs(pb_a - pb_b) <= (eps)))                                    \
            pbtest::fail(__FILE__, __LINE__,                                       \
                         std::string(#a " ~= " #b " (") + std::to_string(pb_a) +   \
                             " vs " + std::to_string(pb_b) + ")");                 \
    } while (0)
