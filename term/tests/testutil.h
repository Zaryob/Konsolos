#ifndef KONSOLOSTERM_TESTUTIL_H
#define KONSOLOSTERM_TESTUTIL_H

#include <cstdio>
#include <sstream>
#include <string>

namespace testutil {

inline int &failureCount() {
    static int count = 0;
    return count;
}

inline int &checkCount() {
    static int count = 0;
    return count;
}

inline void reportFailure(const char *file, int line, const std::string &message) {
    ++failureCount();
    std::fprintf(stderr, "%s:%d: %s\n", file, line, message.c_str());
}

inline void check(bool condition, const char *expression, const char *file, int line) {
    ++checkCount();
    if (!condition) reportFailure(file, line, std::string("CHECK failed: ") + expression);
}

template <typename A, typename B>
inline void checkEq(const A &actual, const B &expected,
                    const char *actualExpr, const char *expectedExpr,
                    const char *file, int line) {
    ++checkCount();
    if (actual == expected) return;

    std::ostringstream message;
    message << "CHECK_EQ failed: " << actualExpr << " == " << expectedExpr
            << " (actual=" << actual << ", expected=" << expected << ")";
    reportFailure(file, line, message.str());
}

inline int finish() {
    return failureCount() ? 1 : 0;
}

} // namespace testutil

#define CHECK(expression) ::testutil::check((expression), #expression, __FILE__, __LINE__)
#define CHECK_EQ(actual, expected) \
    ::testutil::checkEq((actual), (expected), #actual, #expected, __FILE__, __LINE__)

#endif
