#ifndef KONSOLOSTERM_PTY_H
#define KONSOLOSTERM_PTY_H

#include <cstddef>
#include <string>
#include <vector>

namespace konsolosterm {

class Pty {
public:
    Pty() = default;
    ~Pty();
    Pty(const Pty &) = delete;
    Pty &operator=(const Pty &) = delete;

    bool start(const std::vector<std::string> &argv, int rows, int cols,
               const std::vector<std::string> &extraEnv, const std::string &workingDir,
               std::string *error);
    int fd() const { return m_fd; }
    int pid() const { return m_pid; }
    long read(char *buf, size_t len);
    bool write(const char *data, size_t len);
    void resize(int rows, int cols);
    bool reap(int *status);
    int foregroundPid() const;
    void hangup();

private:
    int m_fd = -1;
    int m_pid = -1;
    bool m_exited = false;
    int m_status = 0;
};

} // namespace konsolosterm

#endif
