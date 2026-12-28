// RewindBuffer: what goes in comes out backwards, in little memory (no Qt).
#include "rewind_buffer.h"

#include <chrono>
#include <cstdio>
#include <random>
#include <vector>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL: %s (line %d)\n", #c, __LINE__); return 1; } } while (0)

using State = std::vector<uint8_t>;

int main()
{
    // Odd sizes, runs at both ends, equal neighbours.
    for (const size_t size : {size_t(1), size_t(7), size_t(8), size_t(9), size_t(4096), size_t(100003)}) {
        std::mt19937 random{unsigned(size)};
        konsolos::RewindBuffer buffer;
        std::vector<State> all;
        State state(size, 0);
        for (int i = 0; i < 200; ++i) {
            for (size_t k = 0; k < size / 50 + 1; ++k)
                state[random() % size] = uint8_t(random());
            if (i % 7 == 0)
                state.front() = state.back() = uint8_t(i);
            if (i % 11 != 0 || all.empty())
                all.push_back(state);
            else
                all.push_back(all.back());   // nothing changed
            state = all.back();
            buffer.push(state);
        }
        CHECK(buffer.count() == all.size());
        State out;
        while (!all.empty()) {
            CHECK(buffer.pop(out));
            CHECK(out == all.back());
            all.pop_back();
        }
        CHECK(!buffer.pop(out));
        CHECK(buffer.count() == 0 && buffer.bytes() == 0);
    }

    // Over the limit the oldest go; what stays is still right.
    {
        konsolos::RewindBuffer buffer(64 * 1024);
        State state(16 * 1024, 0);
        for (int i = 0; i < 5000; ++i) {
            state[size_t(i * 37) % state.size()] = uint8_t(i);
            buffer.push(state);
            CHECK(buffer.bytes() <= 64 * 1024);
        }
        CHECK(buffer.count() > 1000);
        State out;
        CHECK(buffer.pop(out) && out == state);
        CHECK(buffer.pop(out) && out != state);
    }

    // Another size, as after a change of disc: a new beginning.
    {
        konsolos::RewindBuffer buffer;
        buffer.push(State(100, 1));
        buffer.push(State(100, 2));
        buffer.push(State(200, 3));
        CHECK(buffer.count() == 1);
        State out;
        CHECK(buffer.pop(out) && out == State(200, 3));
    }

    // As large as a PlayStation's: it has to fit into a frame many times over.
    {
        konsolos::RewindBuffer buffer;
        State state(4500000, 5);
        buffer.push(state);
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < 50; ++i) {
            for (size_t k = 0; k < 40000; ++k)
                state[(k * 97 + size_t(i)) % state.size()] ^= uint8_t(i + 1);
            buffer.push(state);
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / 50;
        std::printf("rewind_test: %.2f ms for a state of 4.5 MB, %zu kept in %zu KB\n", ms, buffer.count(),
                    buffer.bytes() / 1024);
    }
    std::printf("rewind_test: ok\n");
    return 0;
}
