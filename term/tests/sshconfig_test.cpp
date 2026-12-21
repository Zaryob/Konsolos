#include "sshconfig.h"
#include "testutil.h"

#include <cstdlib>
#include <string>
#include <sys/types.h>
#include <unistd.h>
#include <vector>

using namespace konsolosterm;

namespace {

struct Address {
    std::string user;
    std::string host;
    int port = -1;
};

bool parse(const std::string &text, Address &address) {
    address = Address{};
    return parseAddress(text, &address.user, &address.host, &address.port);
}

std::string writeTempFile(const std::string &content, const char *tag) {
    std::string pattern = std::string("/tmp/konsolosterm_") + tag + "_XXXXXX";
    std::vector<char> buffer(pattern.begin(), pattern.end());
    buffer.push_back('\0');

    const int fd = ::mkstemp(buffer.data());
    if (fd < 0) return {};

    size_t offset = 0;
    while (offset < content.size()) {
        const ssize_t written = ::write(fd, content.data() + offset, content.size() - offset);
        if (written <= 0) break;
        offset += static_cast<size_t>(written);
    }
    (void)::close(fd);
    return std::string(buffer.data());
}

void testBlocks() {
    const std::string text =
        "Host nas\n"
        "  HostName 192.168.1.20\n"
        "  User admin\n"
        "\n"
        "Host vps-fra1\n"
        " HostName vps-fra1.example.net\n"
        " Port 2222\n"
        " User deploy\n"
        "\n"
        "Host lab-pc\n"
        " ProxyJump ev-sunucu\n"
        " User user\n"
        "\n"
        "Host *\n"
        " User varsayilan\n"
        " Port 22\n";

    const std::vector<SshHost> hosts = parseSshConfig(text);
    CHECK_EQ(hosts.size(), size_t(3));
    if (hosts.size() != 3) return;

    CHECK_EQ(hosts[0].alias, std::string("nas"));
    CHECK_EQ(hosts[0].hostName, std::string("192.168.1.20"));
    CHECK_EQ(hosts[0].user, std::string("admin"));
    CHECK_EQ(hosts[0].port, 22);

    CHECK_EQ(hosts[1].alias, std::string("vps-fra1"));
    CHECK_EQ(hosts[1].hostName, std::string("vps-fra1.example.net"));
    CHECK_EQ(hosts[1].user, std::string("deploy"));
    CHECK_EQ(hosts[1].port, 2222);

    CHECK_EQ(hosts[2].alias, std::string("lab-pc"));
    CHECK_EQ(hosts[2].hostName, std::string("lab-pc"));
    CHECK_EQ(hosts[2].user, std::string("user"));
    CHECK_EQ(hosts[2].port, 22);
    CHECK_EQ(hosts[2].proxyJump, std::string("ev-sunucu"));
}

void testWildcardPatterns() {
    const std::vector<SshHost> hosts = parseSshConfig("Host a b *.x !c\n HostName h\n");
    CHECK_EQ(hosts.size(), size_t(2));
    if (hosts.size() != 2) return;
    CHECK_EQ(hosts[0].alias, std::string("a"));
    CHECK_EQ(hosts[0].hostName, std::string("h"));
    CHECK_EQ(hosts[1].alias, std::string("b"));
    CHECK_EQ(hosts[1].hostName, std::string("h"));
}

void testEqualsAndQuotes() {
    const std::vector<SshHost> hosts =
        parseSshConfig("Host=eq\nHostName=1.2.3.4\nPort=2200\nUser \"ali veli\"\n");
    CHECK_EQ(hosts.size(), size_t(1));
    if (hosts.size() != 1) return;
    CHECK_EQ(hosts[0].alias, std::string("eq"));
    CHECK_EQ(hosts[0].hostName, std::string("1.2.3.4"));
    CHECK_EQ(hosts[0].port, 2200);
    CHECK_EQ(hosts[0].user, std::string("ali veli"));
}

void testMatchAndCase() {
    const std::string text =
        "# yorum\n"
        "\n"
        "Host z\n"
        "  hostname X\n"
        "\n"
        "Match host foo\n"
        "  User m\n"
        "\n"
        "Host w\n"
        "  User n\n";

    const std::vector<SshHost> hosts = parseSshConfig(text);
    CHECK_EQ(hosts.size(), size_t(2));
    if (hosts.size() != 2) return;
    CHECK_EQ(hosts[0].alias, std::string("z"));
    CHECK_EQ(hosts[0].hostName, std::string("X"));
    CHECK_EQ(hosts[0].user, std::string(""));
    CHECK_EQ(hosts[1].alias, std::string("w"));
    CHECK_EQ(hosts[1].user, std::string("n"));
}

void testGlobalBlock() {
    const std::vector<SshHost> hosts = parseSshConfig("User g\nHost z\n");
    CHECK_EQ(hosts.size(), size_t(1));
    if (hosts.size() != 1) return;
    CHECK_EQ(hosts[0].alias, std::string("z"));
    CHECK_EQ(hosts[0].user, std::string("g"));
}

void testFirstValueWins() {
    const std::vector<SshHost> hosts = parseSshConfig("Host q\n Port 1\nHost q\n Port 2\n");
    CHECK_EQ(hosts.size(), size_t(1));
    if (hosts.size() != 1) return;
    CHECK_EQ(hosts[0].alias, std::string("q"));
    CHECK_EQ(hosts[0].port, 1);
}

void testIncludeResolver() {
    const std::vector<SshHost> hosts = parseSshConfig("Include extra\nHost m\n",
            [](const std::string &argument) -> std::string {
                if (argument == "extra") return "Host inc\n HostName 9.9.9.9\n";
                return std::string();
            });

    CHECK_EQ(hosts.size(), size_t(2));
    if (hosts.size() != 2) return;
    CHECK_EQ(hosts[0].alias, std::string("inc"));
    CHECK_EQ(hosts[0].hostName, std::string("9.9.9.9"));
    CHECK_EQ(hosts[1].alias, std::string("m"));
    CHECK_EQ(hosts[1].hostName, std::string("m"));
}

void testHostNamePlaceholder() {
    const std::vector<SshHost> hosts = parseSshConfig("Host n1\n HostName %h.lan\n");
    CHECK_EQ(hosts.size(), size_t(1));
    if (hosts.size() != 1) return;
    CHECK_EQ(hosts[0].hostName, std::string("n1.lan"));
}

void testFormatAddress() {
    CHECK_EQ(formatAddress("deploy", "vps", 2222), std::string("deploy@vps:2222"));
    CHECK_EQ(formatAddress("pi", "192.168.1.10", 0), std::string("pi@192.168.1.10"));
    CHECK_EQ(formatAddress("", "host", 22), std::string("host"));
    CHECK_EQ(formatAddress("", "fe80::1", 2222), std::string("[fe80::1]:2222"));
}

void testParseAddress() {
    Address address;

    CHECK(parse("deploy@vps:2222", address));
    CHECK_EQ(address.user, std::string("deploy"));
    CHECK_EQ(address.host, std::string("vps"));
    CHECK_EQ(address.port, 2222);

    CHECK(parse("pi@192.168.1.10", address));
    CHECK_EQ(address.user, std::string("pi"));
    CHECK_EQ(address.host, std::string("192.168.1.10"));
    CHECK_EQ(address.port, 0);

    CHECK(parse("host", address));
    CHECK_EQ(address.user, std::string(""));
    CHECK_EQ(address.host, std::string("host"));
    CHECK_EQ(address.port, 0);

    CHECK(parse("[fe80::1]:22", address));
    CHECK_EQ(address.user, std::string(""));
    CHECK_EQ(address.host, std::string("fe80::1"));
    CHECK_EQ(address.port, 22);

    CHECK(!parse("a@:22", address));
    CHECK(!parse("x:0", address));
    CHECK(!parse("x:70000", address));
}

void testLoadSshConfig() {
    const std::string included = writeTempFile("Host inc\n HostName 9.9.9.9\n", "inc");
    const std::string main = writeTempFile("Include " + included + "\nHost m\n HostName m.example\n", "main");

    CHECK(!included.empty());
    CHECK(!main.empty());

    if (!included.empty() && !main.empty()) {
        const std::vector<SshHost> hosts = loadSshConfig(main);
        CHECK_EQ(hosts.size(), size_t(2));
        if (hosts.size() == 2) {
            CHECK_EQ(hosts[0].alias, std::string("inc"));
            CHECK_EQ(hosts[0].hostName, std::string("9.9.9.9"));
            CHECK_EQ(hosts[1].alias, std::string("m"));
            CHECK_EQ(hosts[1].hostName, std::string("m.example"));
        }
    }

    (void)::unlink(included.c_str());
    (void)::unlink(main.c_str());

    CHECK(loadSshConfig("/tmp/konsolosterm_missing_config_xyz").empty());
}

} // namespace

int main() {
    testBlocks();
    testWildcardPatterns();
    testEqualsAndQuotes();
    testMatchAndCase();
    testGlobalBlock();
    testFirstValueWins();
    testIncludeResolver();
    testHostNamePlaceholder();
    testFormatAddress();
    testParseAddress();
    testLoadSshConfig();
    return testutil::finish();
}
