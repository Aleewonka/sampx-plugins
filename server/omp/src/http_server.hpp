#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace sx::omp {

struct HttpConfig {
    bool enabled = true;
    int port = 7777;
    std::string dir = "sampx_assets";
    int maxConnections = 64;
    int maxPerIp = 4;
};

class HttpAssetServer {
public:
    HttpAssetServer() = default;
    ~HttpAssetServer();

    HttpAssetServer(const HttpAssetServer&) = delete;
    HttpAssetServer& operator=(const HttpAssetServer&) = delete;

    bool Start(const HttpConfig& cfg);
    void Stop();
    void FlushLogs(const std::function<void(const std::string&)>& sink);

    bool IsRunning() const { return running_.load(); }
    const HttpConfig& Config() const { return cfg_; }

private:
#if defined(_WIN32)
    using SockHandle = uintptr_t;
    static constexpr SockHandle kInvalidSock = static_cast<SockHandle>(~0);
#else
    using SockHandle = int;
    static constexpr SockHandle kInvalidSock = -1;
#endif

    void Log(const char* fmt, ...);
    void AcceptLoop();
    void ClientThread(SockHandle s, uint32_t ip);
    void HandleClient(SockHandle s, uint32_t ip);

    HttpConfig cfg_;
    std::atomic<bool> running_{false};
    std::atomic<int> active_{0};
    SockHandle listenSock_{kInvalidSock};
    std::thread acceptThread_;
    bool wsaInitialized_{false};

    std::mutex ipLock_;
    std::map<uint32_t, int> perIp_;

    std::mutex logLock_;
    std::vector<std::string> logQueue_;
};

} // namespace sx::omp
