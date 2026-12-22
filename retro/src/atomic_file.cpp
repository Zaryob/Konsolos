#include "atomic_file.h"

#include <fcntl.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>

namespace konsolos {
namespace {

void setError(std::string *error, const char *what, int err)
{
    if (error)
        *error = std::string(what) + ": " + std::strerror(err);
}

bool writeAll(int fd, const uint8_t *data, size_t left)
{
    while (left > 0) {
        const ssize_t n = ::write(fd, data, left);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            return false;
        }
        if (n == 0)
            return false;
        data += n;
        left -= size_t(n);
    }
    return true;
}

std::string parentDirectory(const std::string &path)
{
    const size_t slash = path.find_last_of('/');
    if (slash == std::string::npos)
        return ".";
    if (slash == 0)
        return "/";
    return path.substr(0, slash);
}

// Best effort: the rename is done; syncing the directory makes it more durable.
void syncDirectory(const std::string &dir)
{
    const int fd = ::open(dir.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return;
    ::fsync(fd);
    ::close(fd);
}

} // namespace

bool writeFileAtomic(const std::string &path, const void *data, size_t size, std::string *error)
{
    const std::string tmp = path + ".tmp." + std::to_string(::getpid());
    const int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) {
        setError(error, "could not open the temporary file", errno);
        return false;
    }

    const auto *bytes = static_cast<const uint8_t *>(data);
    if (!writeAll(fd, bytes, size)) {
        const int err = errno;
        ::close(fd);
        ::unlink(tmp.c_str());
        setError(error, "could not write the temporary file", err);
        return false;
    }
    if (::fsync(fd) != 0) {
        const int err = errno;
        ::close(fd);
        ::unlink(tmp.c_str());
        setError(error, "fsync failed", err);
        return false;
    }
    if (::close(fd) != 0) {
        const int err = errno;
        ::unlink(tmp.c_str());
        setError(error, "could not close the file", err);
        return false;
    }
    if (::rename(tmp.c_str(), path.c_str()) != 0) {
        const int err = errno;
        ::unlink(tmp.c_str());
        setError(error, "rename failed", err);
        return false;
    }

    syncDirectory(parentDirectory(path));
    if (error)
        error->clear();
    return true;
}

bool readFile(const std::string &path, std::vector<uint8_t> &out, std::string *error)
{
    out.clear();
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        setError(error, "could not open the file", errno);
        return false;
    }

    uint8_t buf[4096];
    for (;;) {
        const ssize_t n = ::read(fd, buf, sizeof buf);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            const int err = errno;
            ::close(fd);
            out.clear();
            setError(error, "reading failed", err);
            return false;
        }
        if (n == 0)
            break;
        out.insert(out.end(), buf, buf + n);
    }
    ::close(fd);
    return true;
}

} // namespace konsolos
