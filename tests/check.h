#pragma once

#include <atomic>
#include <cstdio>
#include <string>

inline std::atomic<int> failures{0};
inline std::atomic<int> checks{0};

inline void check(bool ok, const std::string& what) {
    ++checks;
    if (ok) return;
    ++failures;
    std::printf("FAILED: %s\n", what.c_str());
}

inline int finish(const char* name) {
    std::printf("%s: %d checks, %d failed\n", name, checks.load(), failures.load());
    return failures == 0 ? 0 : 1;
}
