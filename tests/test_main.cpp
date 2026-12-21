// Test runner: executes every registered TEST and prints a summary.
// Usage: ercs_tests [filter]   (filter = substring of "Suite.Name")
#include <chrono>
#include <cstdio>
#include <iostream>
#include <string>

#include "TestFramework.hpp"

int main(int argc, char** argv) {
    std::string filter = argc > 1 ? argv[1] : "";
    int passed = 0, failed = 0;
    std::string lastSuite;
    auto start = std::chrono::steady_clock::now();
    std::cout << "Smart City Emergency Response System - test suite\n";
    std::cout << "==================================================\n";
    for (auto& t : testfw::registry()) {
        std::string full = t.suite + "." + t.name;
        if (!filter.empty() && full.find(filter) == std::string::npos) continue;
        if (t.suite != lastSuite) {
            std::cout << "\n[" << t.suite << "]\n";
            lastSuite = t.suite;
        }
        try {
            t.fn();
            ++passed;
            std::cout << "  PASS  " << t.name << "\n";
        } catch (const testfw::Failure& f) {
            ++failed;
            std::cout << "  FAIL  " << t.name << "\n        " << f.message << "\n";
        } catch (const std::exception& e) {
            ++failed;
            std::cout << "  FAIL  " << t.name << "\n        unexpected exception: " << e.what() << "\n";
        }
    }
    double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::cout << "\n==================================================\n";
    std::printf("%d passed, %d failed, %d checks, %.2fs\n", passed, failed, testfw::currentChecks(), secs);
    std::cout << (failed == 0 ? "ALL TESTS PASSED\n" : "SOME TESTS FAILED\n");
    return failed == 0 ? 0 : 1;
}
