#pragma once
// Minimal test harness: TEST(name) registers a case, CHECK / CHECK_NEAR record failures.
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace blktest {
struct Case { const char* name; std::function<void()> fn; };
inline std::vector<Case>& registry() { static std::vector<Case> r; return r; }
inline int& failures() { static int f = 0; return f; }
struct Registrar { Registrar(const char* n, std::function<void()> f) { registry().push_back({n, std::move(f)}); } };
inline void fail(const char* file, int line, const std::string& msg) {
    std::printf("  FAIL %s:%d: %s\n", file, line, msg.c_str());
    ++failures();
}
} // namespace blktest

#define BLK_CAT2(a, b) a##b
#define BLK_CAT(a, b) BLK_CAT2(a, b)
#define TEST(name) \
    static void name(); \
    static blktest::Registrar BLK_CAT(reg_, name)(#name, name); \
    static void name()
#define CHECK(cond) \
    do { if (!(cond)) blktest::fail(__FILE__, __LINE__, #cond); } while (0)
#define CHECK_NEAR(a, b, tol) \
    do { double _a = (a), _b = (b); \
         if (!(std::fabs(_a - _b) <= (tol))) \
             blktest::fail(__FILE__, __LINE__, std::string(#a " = ") + std::to_string(_a) + \
                           " expected " + std::to_string(_b) + " ±" + std::to_string(tol)); } while (0)
