#ifndef KONSOLOSTERM_SSHCONFIG_H
#define KONSOLOSTERM_SSHCONFIG_H

#include <functional>
#include <string>
#include <vector>

namespace konsolosterm {

struct SshHost {
    std::string alias;
    std::string hostName;
    std::string user;
    int port = 0;
    std::string proxyJump;
};

std::vector<SshHost> parseSshConfig(const std::string &text,
        const std::function<std::string(const std::string &)> &includeResolver = {});

std::vector<SshHost> loadSshConfig(const std::string &path);

std::string formatAddress(const std::string &user, const std::string &host, int port);

bool parseAddress(const std::string &text, std::string *user, std::string *host, int *port);

} // namespace konsolosterm

#endif
