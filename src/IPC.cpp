#include "IPC.hpp"
#include "Compositor.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <fcntl.h>
#include <poll.h>

IPC::IPC(Compositor* compositor)
    : m_compositor(compositor) {}

IPC::~IPC() {
    stop();
}

bool IPC::start() {
    // Build socket path
    const char* runtimeDir = getenv("XDG_RUNTIME_DIR");

    if (!runtimeDir) {
        fprintf(stderr, "IPC: XDG_RUNTIME_DIR not set\n");
        return false;
    }

    m_socketPath = std::string(runtimeDir) + "/shaderpaper.sock";

    // Remove old socket
    unlink(m_socketPath.c_str());

    m_serverFd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0);
    if (m_serverFd < 0) {
        perror("IPC: socket");
        return false;
    }

    struct sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, m_socketPath.c_str(), sizeof(addr.sun_path) - 1);

    if (bind(m_serverFd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
        perror("IPC: bind");
        close(m_serverFd);
        m_serverFd = -1;
        return false;
    }

    if (listen(m_serverFd, 5) < 0) {
        perror("IPC: listen");
        close(m_serverFd);
        m_serverFd = -1;
        return false;
    }

    fprintf(stderr, "IPC: listening on %s\n", m_socketPath.c_str());
    return true;
}

void IPC::stop() {
    if (m_serverFd >= 0) {
        close(m_serverFd);
        m_serverFd = -1;
    }
    if (!m_socketPath.empty()) {
        unlink(m_socketPath.c_str());
        m_socketPath.clear();
    }
}

void IPC::poll() {
    if (m_serverFd < 0) return;

    struct pollfd pfd{};
    pfd.fd = m_serverFd;
    pfd.events = POLLIN;

    if (::poll(&pfd, 1, 0) > 0 && (pfd.revents & POLLIN)) {
        int clientFd = accept(m_serverFd, nullptr, nullptr);
        if (clientFd >= 0) {
            handleClient(clientFd);
            close(clientFd);
        }
    }
}

void IPC::handleClient(int clientFd) {
    char buf[4096];
    ssize_t n = read(clientFd, buf, sizeof(buf) - 1);
    if (n <= 0) return;

    buf[n] = '\0';
    // Strip trailing newline
    while (n > 0 && (buf[n-1] == '\n' || buf[n-1] == '\r'))
        buf[--n] = '\0';

    std::string msg(buf);
    std::string command, args;

    auto space = msg.find(' ');
    if (space != std::string::npos) {
        command = msg.substr(0, space);
        args = msg.substr(space + 1);
    } else {
        command = msg;
    }

    fprintf(stderr, "IPC: received command '%s' args '%s'\n", command.c_str(), args.c_str());

    if (m_handler) {
        m_handler(command, args);
    }

    // Send acknowledgment
    const char* ack = "ok\n";
    write(clientFd, ack, strlen(ack));
}
