#include "sshconfig.h"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <glob.h>
#include <iterator>
#include <unordered_set>
#include <utility>

#include <fnmatch.h>

namespace konsolosterm {
namespace {

std::string trim(const std::string &text) {
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && (text[begin] == ' ' || text[begin] == '\t' ||
                           text[begin] == '\r' || text[begin] == '\n'))
        ++begin;
    while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t' ||
                           text[end - 1] == '\r' || text[end - 1] == '\n'))
        --end;
    return text.substr(begin, end - begin);
}

std::string lowerAscii(std::string text) {
    for (char &c : text) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return text;
}

std::string unquote(const std::string &text) {
    const std::string trimmed = trim(text);
    if (trimmed.size() >= 2 && trimmed.front() == '"' && trimmed.back() == '"')
        return trimmed.substr(1, trimmed.size() - 2);
    return trimmed;
}

std::vector<std::string> splitWords(const std::string &text) {
    std::vector<std::string> words;
    std::string current;
    bool quoted = false;

    for (char c : text) {
        if (c == '"') {
            quoted = !quoted;
            continue;
        }
        if (!quoted && (c == ' ' || c == '\t')) {
            if (!current.empty()) {
                words.push_back(current);
                current.clear();
            }
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) words.push_back(current);
    return words;
}

bool parsePort(const std::string &text, int *port) {
    if (text.empty()) return false;

    long value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + (c - '0');
        if (value > 65535) return false;
    }
    if (value < 1 || value > 65535) return false;

    *port = static_cast<int>(value);
    return true;
}

void replaceAll(std::string &text, const std::string &from, const std::string &to) {
    if (from.empty()) return;
    size_t pos = 0;
    while ((pos = text.find(from, pos)) != std::string::npos) {
        text.replace(pos, from.size(), to);
        pos += to.size();
    }
}

struct Assignment {
    std::string key;
    std::string value;
};

struct Block {
    bool global = false;
    bool ignored = false;
    std::vector<std::string> patterns;
    std::vector<Assignment> assignments;
};

class Parser {
public:
    explicit Parser(const std::function<std::string(const std::string &)> &resolver)
        : m_resolver(resolver) {
        Block global;
        global.global = true;
        m_blocks.push_back(std::move(global));
        m_current = 0;
    }

    void parseText(const std::string &text, int depth) {
        size_t pos = 0;
        while (pos < text.size()) {
            const size_t newline = text.find('\n', pos);
            std::string line;

            if (newline == std::string::npos) {
                line = text.substr(pos);
                pos = text.size();
            } else {
                line = text.substr(pos, newline - pos);
                pos = newline + 1;
            }

            handleLine(line, depth);
        }
    }

    std::vector<SshHost> result() const {
        std::vector<SshHost> hosts;
        hosts.reserve(m_aliases.size());

        for (const std::string &alias : m_aliases) {
            SshHost host;
            host.alias = alias;

            bool haveHostName = false;
            bool haveUser = false;
            bool havePort = false;
            bool haveProxy = false;

            for (const Block &block : m_blocks) {
                if (!matches(block, alias)) continue;

                for (const Assignment &assignment : block.assignments) {
                    if (assignment.key == "hostname" && !haveHostName) {
                        host.hostName = assignment.value;
                        haveHostName = true;
                    } else if (assignment.key == "user" && !haveUser) {
                        host.user = assignment.value;
                        haveUser = true;
                    } else if (assignment.key == "port" && !havePort) {
                        int port = 0;
                        if (parsePort(assignment.value, &port)) {
                            host.port = port;
                            havePort = true;
                        }
                    } else if (assignment.key == "proxyjump" && !haveProxy) {
                        host.proxyJump = assignment.value;
                        haveProxy = true;
                    }
                }
            }

            if (!haveHostName || host.hostName.empty()) host.hostName = alias;
            replaceAll(host.hostName, "%h", alias);
            if (!haveProxy || lowerAscii(host.proxyJump) == "none") host.proxyJump.clear();

            hosts.push_back(std::move(host));
        }

        return hosts;
    }

private:
    void handleLine(const std::string &rawLine, int depth) {
        const std::string line = trim(rawLine);
        if (line.empty() || line[0] == '#') return;

        size_t keyEnd = 0;
        while (keyEnd < line.size() &&
               !std::isspace(static_cast<unsigned char>(line[keyEnd])) &&
               line[keyEnd] != '=')
            ++keyEnd;

        const std::string key = lowerAscii(line.substr(0, keyEnd));

        size_t valueStart = keyEnd;
        if (valueStart < line.size() && line[valueStart] == '=') ++valueStart;
        const std::string value = trim(line.substr(valueStart));

        if (key == "host") {
            Block block;
            block.patterns = splitWords(value);
            m_blocks.push_back(std::move(block));
            m_current = m_blocks.size() - 1;

            for (const std::string &pattern : m_blocks[m_current].patterns) {
                if (pattern.empty() || pattern[0] == '!') continue;
                if (pattern.find('*') != std::string::npos) continue;
                if (pattern.find('?') != std::string::npos) continue;
                if (m_aliasSet.insert(pattern).second) m_aliases.push_back(pattern);
            }
            return;
        }

        if (key == "match") {
            Block block;
            block.ignored = true;
            m_blocks.push_back(std::move(block));
            m_current = m_blocks.size() - 1;
            return;
        }

        if (m_current >= m_blocks.size() || m_blocks[m_current].ignored) return;

        if (key == "include") {
            if (m_resolver && depth < 8) {
                for (const std::string &argument : splitWords(value)) {
                    const std::string included = m_resolver(argument);
                    if (!included.empty()) parseText(included, depth + 1);
                }
            }
            return;
        }

        if (key == "hostname" || key == "user" || key == "port" || key == "proxyjump")
            m_blocks[m_current].assignments.push_back({key, unquote(value)});
    }

    bool matches(const Block &block, const std::string &alias) const {
        if (block.global) return true;
        if (block.ignored) return false;

        bool hasPositive = false;
        bool positive = false;
        bool negative = false;

        for (const std::string &pattern : block.patterns) {
            if (pattern.empty()) continue;
            if (pattern[0] == '!') {
                if (::fnmatch(pattern.c_str() + 1, alias.c_str(), 0) == 0) negative = true;
            } else {
                hasPositive = true;
                if (::fnmatch(pattern.c_str(), alias.c_str(), 0) == 0) positive = true;
            }
        }

        return hasPositive && positive && !negative;
    }

    std::function<std::string(const std::string &)> m_resolver;
    std::vector<Block> m_blocks;
    size_t m_current = 0;
    std::vector<std::string> m_aliases;
    std::unordered_set<std::string> m_aliasSet;
};

std::string dirName(const std::string &path) {
    const size_t pos = path.find_last_of('/');
    if (pos == std::string::npos) return ".";
    if (pos == 0) return "/";
    return path.substr(0, pos);
}

bool isAbsolutePath(const std::string &path) {
    return !path.empty() && path[0] == '/';
}

std::string expandHome(const std::string &path) {
    if (path.rfind("~/", 0) != 0) return path;
    const char *home = std::getenv("HOME");
    if (!home || !*home) return path;
    return std::string(home) + path.substr(1);
}

std::string readFile(const std::string &path) {
    std::ifstream input(path);
    if (!input) return {};
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

} // namespace

std::vector<SshHost> parseSshConfig(const std::string &text,
        const std::function<std::string(const std::string &)> &includeResolver) {
    Parser parser(includeResolver);
    parser.parseText(text, 0);
    return parser.result();
}

std::vector<SshHost> loadSshConfig(const std::string &path) {
    const std::string text = readFile(path);
    if (text.empty()) {
        std::ifstream probe(path);
        if (!probe) return {};
    }

    const std::string directory = dirName(path);

    const auto resolver = [directory](const std::string &argument) -> std::string {
        std::string pattern = expandHome(argument);
        if (!isAbsolutePath(pattern)) pattern = directory + "/" + pattern;

        glob_t matches;
        std::memset(&matches, 0, sizeof(matches));

        std::string result;
        if (::glob(pattern.c_str(), 0, nullptr, &matches) == 0) {
            for (size_t i = 0; i < matches.gl_pathc; ++i) {
                const std::string data = readFile(matches.gl_pathv[i]);
                if (data.empty()) continue;
                result += data;
                if (data.back() != '\n') result.push_back('\n');
            }
        }
        ::globfree(&matches);
        return result;
    };

    return parseSshConfig(text, resolver);
}

std::string formatAddress(const std::string &user, const std::string &host, int port) {
    std::string out;
    if (!user.empty()) {
        out += user;
        out.push_back('@');
    }

    const bool showPort = port != 0 && port != 22;
    if (showPort && host.find(':') != std::string::npos) {
        out.push_back('[');
        out += host;
        out.push_back(']');
    } else {
        out += host;
    }

    if (showPort) {
        out.push_back(':');
        out += std::to_string(port);
    }

    return out;
}

bool parseAddress(const std::string &text, std::string *user, std::string *host, int *port) {
    std::string rest = trim(text);
    if (rest.empty()) return false;

    std::string parsedUser;
    const size_t at = rest.rfind('@');
    if (at != std::string::npos) {
        parsedUser = rest.substr(0, at);
        rest = rest.substr(at + 1);
    }

    std::string parsedHost;
    int parsedPort = 0;

    if (!rest.empty() && rest[0] == '[') {
        const size_t close = rest.find(']');
        if (close == std::string::npos) return false;

        parsedHost = rest.substr(1, close - 1);
        const std::string remainder = rest.substr(close + 1);
        if (!remainder.empty()) {
            if (remainder[0] != ':') return false;
            if (!parsePort(remainder.substr(1), &parsedPort)) return false;
        }
    } else {
        const size_t firstColon = rest.find(':');
        if (firstColon != std::string::npos && rest.find(':', firstColon + 1) == std::string::npos) {
            parsedHost = rest.substr(0, firstColon);
            if (!parsePort(rest.substr(firstColon + 1), &parsedPort)) return false;
        } else {
            parsedHost = rest;
        }
    }

    if (parsedHost.empty()) return false;

    if (user) *user = parsedUser;
    if (host) *host = parsedHost;
    if (port) *port = parsedPort;
    return true;
}

} // namespace konsolosterm
