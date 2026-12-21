#include "ptyprocess.h"

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#ifdef __APPLE__
#include <util.h>
#else
#include <pty.h>
#endif

namespace konsolosterm {
namespace {

bool containsShellMeta(const std::string &s) {
    static const char *meta = "|&;<>()$`\"'";
    for (char c : s) {
        if (c == ' ' || c == '\t' || c == '\n') return true;
        if (std::strchr(meta, c) != nullptr) return true;
    }
    return false;
}

std::string baseName(const std::string &path) {
    const size_t pos = path.find_last_of('/');
    return pos == std::string::npos ? path : path.substr(pos + 1);
}

void setNonBlocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) return;
    (void)fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

// Sinyal düzenlerini varsayılana döndür.
void resetSignalState() {
    const int sigs[] = {SIGCHLD, SIGHUP,  SIGINT,  SIGQUIT, SIGTERM, SIGALRM,
                        SIGPIPE, SIGTSTP, SIGTTIN, SIGTTOU, SIGWINCH};
    for (int s : sigs) (void)::signal(s, SIG_DFL);

    sigset_t empty;
    (void)sigemptyset(&empty);
    (void)::sigprocmask(SIG_SETMASK, &empty, nullptr);
}

// 2'den büyük tüm fd'leri kapat.
void closeInheritedFds() {
    long limit = ::sysconf(_SC_OPEN_MAX);
    if (limit < 0 || limit > 4096) limit = 4096;
    for (long fd = 3; fd < limit; ++fd) (void)::close(static_cast<int>(fd));
}

} // namespace

Pty::~Pty() {
    hangup();
    if (m_pid <= 0 || m_exited) return;

    for (int i = 0; i < 20; ++i) {
        int status = 0;
        if (reap(&status)) return;
        (void)::poll(nullptr, 0, 10);
    }

    if (!m_exited) {
        (void)::kill(-m_pid, SIGKILL);
        (void)::kill(m_pid, SIGKILL);
        for (int i = 0; i < 20; ++i) {
            int status = 0;
            if (reap(&status)) break;
            (void)::poll(nullptr, 0, 5);
        }
    }
}

bool Pty::start(const std::vector<std::string> &argv, int rows, int cols,
                const std::vector<std::string> &extraEnv, const std::string &workingDir,
                std::string *error) {
    if (m_fd >= 0 || m_pid > 0) {
        if (error) *error = "pty already started";
        return false;
    }

    std::vector<std::string> args;
    std::string execPath;
    bool loginShell = false;

    if (argv.empty()) {
        const char *shell = std::getenv("SHELL");
        execPath = (shell && *shell) ? shell : "/bin/sh";
        args.push_back("-" + baseName(execPath));
        loginShell = true;
    } else if (argv.size() == 1 && containsShellMeta(argv[0])) {
        execPath = "/bin/sh";
        args = {"/bin/sh", "-c", argv[0]};
    } else {
        args = argv;
        execPath = argv[0];
    }

    std::vector<char *> cargv;
    cargv.reserve(args.size() + 1);
    for (std::string &arg : args) cargv.push_back(const_cast<char *>(arg.c_str()));
    cargv.push_back(nullptr);

    const std::string display = argv.empty() ? args[0] : argv[0];

    struct winsize ws;
    std::memset(&ws, 0, sizeof(ws));
    ws.ws_row = static_cast<unsigned short>(rows > 0 ? rows : 24);
    ws.ws_col = static_cast<unsigned short>(cols > 0 ? cols : 80);

    int master = -1;
    const pid_t pid = forkpty(&master, nullptr, nullptr, &ws);
    if (pid < 0) {
        if (error) *error = std::strerror(errno);
        return false;
    }

    if (pid == 0) {
        if (!workingDir.empty()) {
            if (::chdir(workingDir.c_str()) != 0) {
                const char *home = std::getenv("HOME");
                if (home) (void)::chdir(home);
            }
        }

        // PWD, gerçek çalışma diziniyle eşleşmeli.
        char cwdBuffer[4096];
        if (::getcwd(cwdBuffer, sizeof(cwdBuffer)) != nullptr)
            (void)::setenv("PWD", cwdBuffer, 1);

        (void)::setenv("TERM", "xterm-256color", 1);
        (void)::setenv("COLORTERM", "truecolor", 1);

        for (const std::string &entry : extraEnv) {
            const size_t eq = entry.find('=');
            if (eq == std::string::npos) continue;
            const std::string key = entry.substr(0, eq);
            const std::string value = entry.substr(eq + 1);
            if (key.empty()) continue;
            if (value.empty()) (void)::unsetenv(key.c_str());
            else (void)::setenv(key.c_str(), value.c_str(), 1);
        }

        resetSignalState();
        closeInheritedFds();

        if (loginShell) ::execv(execPath.c_str(), cargv.data());
        else ::execvp(cargv[0], cargv.data());

        std::fprintf(stderr, "konsolos-term: %s: %s\r\n", display.c_str(), std::strerror(errno));
        _exit(127);
    }

    m_fd = master;
    m_pid = static_cast<int>(pid);
    m_exited = false;
    m_status = 0;

    setNonBlocking(m_fd);
    const int fdFlags = fcntl(m_fd, F_GETFD, 0);
    if (fdFlags >= 0) (void)fcntl(m_fd, F_SETFD, fdFlags | FD_CLOEXEC);

    return true;
}

long Pty::read(char *buf, size_t len) {
    if (m_fd < 0 || len == 0) return len == 0 ? 0 : -1;
    for (;;) {
        const ssize_t n = ::read(m_fd, buf, len);
        if (n > 0) return static_cast<long>(n);
        if (n == 0) return -1;
        if (errno == EINTR) continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK) return 0;
        return -1;
    }
}

bool Pty::write(const char *data, size_t len) {
    if (m_fd < 0) return false;

    size_t offset = 0;
    int stalls = 0;

    while (offset < len) {
        const ssize_t n = ::write(m_fd, data + offset, len - offset);
        if (n > 0) {
            offset += static_cast<size_t>(n);
            continue;
        }
        if (n < 0 && errno == EINTR) continue;
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            if (++stalls > 40) return false;
            pollfd pfd{};
            pfd.fd = m_fd;
            pfd.events = POLLOUT;
            const int ready = ::poll(&pfd, 1, 50);
            if (ready < 0 && errno != EINTR) return false;
            continue;
        }
        return false;
    }

    return true;
}

void Pty::resize(int rows, int cols) {
    if (m_fd < 0) return;
    struct winsize ws;
    std::memset(&ws, 0, sizeof(ws));
    ws.ws_row = static_cast<unsigned short>(rows > 0 ? rows : 1);
    ws.ws_col = static_cast<unsigned short>(cols > 0 ? cols : 1);
    (void)::ioctl(m_fd, TIOCSWINSZ, &ws);
}

bool Pty::reap(int *status) {
    if (m_exited) {
        if (status) *status = m_status;
        return true;
    }
    if (m_pid <= 0) {
        if (status) *status = m_status;
        return true;
    }

    int st = 0;
    const pid_t r = ::waitpid(m_pid, &st, WNOHANG);
    if (r == 0) return false;
    if (r < 0) {
        if (errno == EINTR) return false;
        m_exited = true;
        m_status = 0;
        if (status) *status = m_status;
        return true;
    }

    m_exited = true;
    if (WIFEXITED(st)) m_status = WEXITSTATUS(st);
    else if (WIFSIGNALED(st)) m_status = 128 + WTERMSIG(st);
    else m_status = 0;

    if (status) *status = m_status;
    return true;
}

int Pty::foregroundPid() const {
    if (m_fd < 0) return -1;
    const pid_t p = ::tcgetpgrp(m_fd);
    return p < 0 ? -1 : static_cast<int>(p);
}

void Pty::hangup() {
    if (m_fd >= 0) {
        (void)::close(m_fd);
        m_fd = -1;
    }
    if (!m_exited && m_pid > 0) {
        (void)::kill(-m_pid, SIGHUP);
        (void)::kill(m_pid, SIGHUP);
    }
}

} // namespace konsolosterm
