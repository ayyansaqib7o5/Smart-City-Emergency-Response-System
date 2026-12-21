#pragma once
// Minimal self-contained unit test framework (no external dependency).
//   TEST(name) { CHECK(cond); CHECK_EQ(a, b); CHECK_THROWS(expr); }
#include <exception>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace testfw {

struct TestCase {
    std::string suite;
    std::string name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

struct Failure {
    std::string message;
};

inline int& currentChecks() {
    static int checks = 0;
    return checks;
}

struct Registrar {
    Registrar(const char* suite, const char* name, std::function<void()> fn) {
        registry().push_back({suite, name, std::move(fn)});
    }
};

template <typename A, typename B>
std::string describe(const A& a, const B& b) {
    std::ostringstream os;
    os << "expected [" << b << "] but got [" << a << "]";
    return os.str();
}

}  // namespace testfw

#define TF_CONCAT2(a, b) a##b
#define TF_CONCAT(a, b) TF_CONCAT2(a, b)

#define TEST(suite, name)                                                                    \
    static void TF_CONCAT(test_, TF_CONCAT(suite, name))();                                  \
    static testfw::Registrar TF_CONCAT(reg_, TF_CONCAT(suite, name))(                        \
        #suite, #name, &TF_CONCAT(test_, TF_CONCAT(suite, name)));                           \
    static void TF_CONCAT(test_, TF_CONCAT(suite, name))()

#define CHECK(cond)                                                                          \
    do {                                                                                     \
        ++testfw::currentChecks();                                                           \
        if (!(cond))                                                                         \
            throw testfw::Failure{std::string(__FILE__) + ":" + std::to_string(__LINE__) +   \
                                  "  CHECK(" #cond ") failed"};                              \
    } while (0)

#define CHECK_EQ(actual, expected)                                                           \
    do {                                                                                     \
        ++testfw::currentChecks();                                                           \
        auto&& tf_a = (actual);                                                              \
        auto&& tf_e = (expected);                                                            \
        if (!(tf_a == tf_e))                                                                 \
            throw testfw::Failure{std::string(__FILE__) + ":" + std::to_string(__LINE__) +   \
                                  "  CHECK_EQ(" #actual ", " #expected ") " +               \
                                  testfw::describe(tf_a, tf_e)};                             \
    } while (0)

#define CHECK_THROWS(expr)                                                                   \
    do {                                                                                     \
        ++testfw::currentChecks();                                                           \
        bool tf_threw = false;                                                               \
        try { (void)(expr); } catch (...) { tf_threw = true; }                               \
        if (!tf_threw)                                                                       \
            throw testfw::Failure{std::string(__FILE__) + ":" + std::to_string(__LINE__) +   \
                                  "  CHECK_THROWS(" #expr ") did not throw"};                \
    } while (0)
