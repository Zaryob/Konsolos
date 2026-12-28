#include "rewind_buffer.h"

#include <cstring>
#include <utility>

namespace konsolos {

void RewindBuffer::clear()
{
    m_newest.clear();
    m_older.clear();
    m_bytes = 0;
    m_size = 0;
}

void RewindBuffer::push(const std::vector<uint8_t> &state)
{
    if (state.empty())
        return;
    if (state.size() != m_size)
        clear();
    m_size = state.size();

    const size_t words = (m_size + 7) / 8;
    m_incoming.resize(words);
    m_incoming.back() = 0;
    std::memcpy(m_incoming.data(), state.data(), m_size);

    if (!m_newest.empty()) {
        Delta delta;
        const uint64_t *a = m_newest.data();
        const uint64_t *b = m_incoming.data();
        size_t at = 0;
        size_t last = 0;   // end of the previous run
        while (at < words) {
            while (at < words && a[at] == b[at])
                ++at;
            if (at == words)
                break;
            const size_t start = at;
            // A single equal word costs as much as a new run.
            while (at < words && (a[at] != b[at] || (at + 1 < words && a[at + 1] != b[at + 1])))
                ++at;
            delta.push_back(uint64_t(start - last) << 32 | uint64_t(at - start));
            for (size_t i = start; i < at; ++i)
                delta.push_back(a[i] ^ b[i]);
            last = at;
        }
        delta.shrink_to_fit();
        m_bytes += delta.size() * sizeof(uint64_t);
        m_older.push_back(std::move(delta));
    }
    std::swap(m_newest, m_incoming);

    while (!m_older.empty() && bytes() > m_limit) {
        m_bytes -= m_older.front().size() * sizeof(uint64_t);
        m_older.pop_front();
    }
}

bool RewindBuffer::pop(std::vector<uint8_t> &state)
{
    if (m_newest.empty())
        return false;
    state.resize(m_size);
    std::memcpy(state.data(), m_newest.data(), m_size);
    if (m_older.empty()) {
        clear();
        return true;
    }
    const Delta &delta = m_older.back();
    size_t at = 0;
    for (size_t i = 0; i < delta.size();) {
        at += size_t(delta[i] >> 32);
        const size_t run = size_t(delta[i] & 0xffffffffu);
        ++i;
        for (size_t k = 0; k < run; ++k)
            m_newest[at++] ^= delta[i++];
    }
    m_bytes -= delta.size() * sizeof(uint64_t);
    m_older.pop_back();
    return true;
}

} // namespace konsolos
