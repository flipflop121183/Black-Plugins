#include "Check.h"

int main() {
    int run = 0;
    for (auto& c : blktest::registry()) {
        const int before = blktest::failures();
        c.fn();
        std::printf("%s %s\n", blktest::failures() == before ? "PASS" : "FAIL", c.name);
        ++run;
    }
    std::printf("%d tests, %d failed checks\n", run, blktest::failures());
    return blktest::failures() == 0 ? 0 : 1;
}
