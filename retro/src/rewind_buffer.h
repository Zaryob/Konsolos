// The last minutes of a game as save states, newest first (does not depend on Qt).
// The newest state is kept whole. Of each older one only the difference to the state after
// it is kept, which for most games is a few per cent of the whole.
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

namespace konsolos {

class RewindBuffer {
public:
    explicit RewindBuffer(size_t limitBytes = 64u * 1024 * 1024) : m_limit(limitBytes) {}

    // A state of another size than the last one starts over.
    void push(const std::vector<uint8_t> &state);
    // Hands out the newest state and forgets it; false if there is none.
    bool pop(std::vector<uint8_t> &state);
    void clear();

    size_t count() const { return m_newest.empty() ? 0 : m_older.size() + 1; }
    size_t bytes() const { return m_bytes + m_newest.size() * sizeof(uint64_t); }

private:
    // Pairs of "skip this many words, then this many follow" and the words that follow,
    // XORed with those of the newer state.
    using Delta = std::vector<uint64_t>;

    size_t m_limit;
    size_t m_size = 0;                // of a state, in bytes
    size_t m_bytes = 0;               // of all differences
    std::vector<uint64_t> m_newest;
    std::vector<uint64_t> m_incoming;
    std::deque<Delta> m_older;
};

} // namespace konsolos
