#pragma once

#include <string>
#include <functional>

class Compositor;

class IPC {
public:
    IPC(Compositor* compositor);
    ~IPC();

    bool start();
    void stop();
    void poll();

    using CommandHandler = std::function<void(const std::string& command, const std::string& args)>;
    void setCommandHandler(CommandHandler handler) { m_handler = std::move(handler); }

private:
    void handleClient(int clientFd);

    Compositor* m_compositor;
    int m_serverFd = -1;
    std::string m_socketPath;
    CommandHandler m_handler;
};
