#include "crashnote.h"

#include <csignal>
#include <cstring>
#include <initializer_list>

#ifdef __GLIBC__
#include <execinfo.h>
#include <unistd.h>

namespace {

// A stack of its own: an endless recursion has used up the normal one.
alignas(16) char alternateStack[64 * 1024];

void put(const char *text)
{
    [[maybe_unused]] const auto written = ::write(STDERR_FILENO, text, std::strlen(text));
}

// Only calls that are allowed in a signal handler.
void onCrash(int signal)
{
    char number[] = "00\n";
    number[0] = char('0' + signal / 10 % 10);
    number[1] = char('0' + signal % 10);
    put("konsolos-shell: crashed, signal ");
    put(number);
    void *frames[64];
    ::backtrace_symbols_fd(frames, ::backtrace(frames, 64), STDERR_FILENO);
    // SA_RESETHAND put the default action back; the signal arrives again after the return.
    ::raise(signal);
}

} // namespace

void installCrashNote()
{
    // The first call loads libgcc, which must not happen inside the handler.
    void *frame[1];
    ::backtrace(frame, 1);

    stack_t stack{};
    stack.ss_sp = alternateStack;
    stack.ss_size = sizeof(alternateStack);
    ::sigaltstack(&stack, nullptr);

    struct sigaction action{};
    action.sa_handler = onCrash;
    action.sa_flags = SA_ONSTACK | SA_RESETHAND;
    ::sigemptyset(&action.sa_mask);
    for (int signal : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT})
        ::sigaction(signal, &action, nullptr);
}
#else
void installCrashNote() {}
#endif
