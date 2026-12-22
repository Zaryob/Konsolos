// konsolos-retro: durable file writes (does not depend on Qt).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace konsolos {

// Writes `size` bytes durably to `path`: a temporary file with the pid in the same
// directory, a loop for short writes and EINTR, fsync(file), close, rename over `path`
// and fsync of the directory. On an error the temporary file is deleted and false is
// returned; `path` is never left half-written.
bool writeFileAtomic(const std::string &path, const void *data, size_t size,
                     std::string *error = nullptr);

// Reads the whole file; on an error clears out and returns false.
bool readFile(const std::string &path, std::vector<uint8_t> &out,
              std::string *error = nullptr);

} // namespace konsolos
