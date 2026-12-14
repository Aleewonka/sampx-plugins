#include "http_server.hpp"

#if defined(_WIN32)
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <windows.h>
    using socklen_t = int;
    #define CLOSESOCK closesocket
#else
    #include <arpa/inet.h>
    #include <netinet/in.h>
    #include <netinet/tcp.h>
    #include <signal.h>
    #include <sys/socket.h>
    #include <sys/stat.h>
    #include <unistd.h>
    #define CLOSESOCK close
#endif

#include <cctype>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <system_error>

namespace sx::omp {

namespace {

int HexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool SafePath(const std::string& target, std::string& rel) {
    std::string path = target.substr(0, target.find_first_of("?#"));
    rel.clear();
    for (size_t i = 0; i < path.size(); ++i) {
        char c = path[i];
        if (c == '%') {
            if (i + 2 >= path.size()) return false;
            int h = HexVal(path[i + 1]);
            int l = HexVal(path[i + 2]);
            if (h < 0 || l < 0) return false;
            c = static_cast<char>(h * 16 + l);
            i += 2;
        }
        rel += c;
    }
    while (!rel.empty() && rel[0] == '/') rel.erase(0, 1);
    if (rel.empty() || rel.size() > 200) return false;

    size_t start = 0;
    while (start <= rel.size()) {
        size_t end = rel.find('/', start);
        if (end == std::string::npos) end = rel.size();
        std::string part = rel.substr(start, end - start);
        if (part.empty() || part[0] == '.') return false;
        for (char c : part) {
            unsigned char u = static_cast<unsigned char>(c);
            if (u < 0x20 || c == '\\' || c == ':' || c == '*' || c == '?' ||
                c == '"' || c == '<' || c == '>' || c == '|') {
                return false;
            }
        }
        start = end + 1;
    }
    return true;
}

bool IsRegularFile(const std::string& path, long long& size) {
#if defined(_WIN32)
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &fad)) return false;
    if (fad.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_HIDDEN)) {
        return false;
    }
    size = (static_cast<long long>(fad.nFileSizeHigh) << 32) | fad.nFileSizeLow;
    return true;
#else
    struct stat st{};
    if (lstat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return false;
    size = static_cast<long long>(st.st_size);
    return true;
#endif
}

#if defined(_WIN32)
using NativeSock = SOCKET;
#else
using NativeSock = int;
#endif

void SetTimeouts(NativeSock s, int seconds) {
#if defined(_WIN32)
    DWORD ms = static_cast<DWORD>(seconds) * 1000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&ms), sizeof(ms));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&ms), sizeof(ms));
#else
    timeval tv{seconds, 0};
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif
}

bool SendAll(NativeSock s, const char* data, size_t len) {
    while (len > 0) {
        int chunk = static_cast<int>(len > 65536 ? 65536 : len);
        int n = send(s, data, chunk, 0);
        if (n <= 0) return false;
        data += n;
        len -= static_cast<size_t>(n);
    }
    return true;
}

void SendStatus(NativeSock s, int code, const char* text) {
    char body[128];
    int bl = snprintf(body, sizeof(body), "%d %s\n", code, text);
    char hdr[256];
    int hl = snprintf(
        hdr, sizeof(hdr),
        "HTTP/1.1 %d %s\r\nContent-Type: text/plain\r\nContent-Length: %d\r\nConnection: close\r\nServer: sampx_http\r\n\r\n",
        code, text, bl);
    if (hl > 0) SendAll(s, hdr, static_cast<size_t>(hl));
    if (bl > 0) SendAll(s, body, static_cast<size_t>(bl));
}

} // namespace

HttpAssetServer::~HttpAssetServer() {
    Stop();
}

void HttpAssetServer::Log(const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    std::lock_guard<std::mutex> lk(logLock_);
    if (logQueue_.size() < 256) {
        logQueue_.emplace_back(buf);
    }
}

void HttpAssetServer::FlushLogs(const std::function<void(const std::string&)>& sink) {
    std::vector<std::string> lines;
    {
        std::lock_guard<std::mutex> lk(logLock_);
        lines.swap(logQueue_);
    }
    if (!sink) return;
    for (const auto& line : lines) {
        sink(line);
    }
}

bool HttpAssetServer::Start(const HttpConfig& cfg) {
    if (running_.load()) return true;

    cfg_ = cfg;
    if (cfg_.port <= 0 || cfg_.port > 65535) cfg_.port = 7777;
    if (cfg_.dir.empty()) cfg_.dir = "sampx_assets";
    if (cfg_.maxConnections < 1) cfg_.maxConnections = 64;
    if (cfg_.maxPerIp < 1) cfg_.maxPerIp = 4;
    while (!cfg_.dir.empty() && (cfg_.dir.back() == '/' || cfg_.dir.back() == '\\')) {
        cfg_.dir.pop_back();
    }
    if (cfg_.dir.empty()) cfg_.dir = "sampx_assets";

#if defined(_WIN32)
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        Log("WSAStartup failed.");
        return false;
    }
    wsaInitialized_ = true;
#else
    signal(SIGPIPE, SIG_IGN);
#endif

    NativeSock sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
#if defined(_WIN32)
    if (sock == INVALID_SOCKET) {
#else
    if (sock < 0) {
#endif
        Log("Failed to create HTTP listening socket.");
        if (wsaInitialized_) {
#if defined(_WIN32)
            WSACleanup();
#endif
            wsaInitialized_ = false;
        }
        return false;
    }

#if !defined(_WIN32)
    int yes = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
#endif

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<unsigned short>(cfg_.port));

    if (bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 || listen(sock, 64) != 0) {
        Log("TCP port %d is already in use; embedded HTTP server disabled.", cfg_.port);
        CLOSESOCK(sock);
        if (wsaInitialized_) {
#if defined(_WIN32)
            WSACleanup();
#endif
            wsaInitialized_ = false;
        }
        return false;
    }

    listenSock_ = static_cast<SockHandle>(sock);
    running_ = true;
    acceptThread_ = std::thread(&HttpAssetServer::AcceptLoop, this);
    return true;
}

void HttpAssetServer::Stop() {
    if (!running_.exchange(false)) {
        if (wsaInitialized_) {
#if defined(_WIN32)
            WSACleanup();
#endif
            wsaInitialized_ = false;
        }
        return;
    }

    if (listenSock_ != kInvalidSock) {
        NativeSock s = static_cast<NativeSock>(listenSock_);
#if !defined(_WIN32)
        shutdown(s, SHUT_RDWR);
#endif
        CLOSESOCK(s);
        listenSock_ = kInvalidSock;
    }

    if (acceptThread_.joinable()) {
        acceptThread_.join();
    }

    for (int i = 0; i < 60 && active_.load() > 0; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    if (wsaInitialized_) {
#if defined(_WIN32)
        WSACleanup();
#endif
        wsaInitialized_ = false;
    }
}

void HttpAssetServer::AcceptLoop() {
    while (running_.load()) {
        sockaddr_in addr{};
        socklen_t len = sizeof(addr);
        NativeSock s = accept(static_cast<NativeSock>(listenSock_), reinterpret_cast<sockaddr*>(&addr), &len);
#if defined(_WIN32)
        if (s == INVALID_SOCKET) {
#else
        if (s < 0) {
#endif
            if (!running_.load()) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        uint32_t ip = static_cast<uint32_t>(addr.sin_addr.s_addr);
        bool allowed = false;
        {
            std::lock_guard<std::mutex> lk(ipLock_);
            int& count = perIp_[ip];
            if (active_.load() < cfg_.maxConnections && count < cfg_.maxPerIp) {
                ++count;
                ++active_;
                allowed = true;
            } else if (count == 0) {
                perIp_.erase(ip);
            }
        }

        if (!allowed) {
            SetTimeouts(s, 5);
            SendStatus(s, 503, "Service Unavailable");
            CLOSESOCK(s);
            continue;
        }

        try {
            std::thread(&HttpAssetServer::ClientThread, this, static_cast<SockHandle>(s), ip).detach();
        } catch (const std::system_error& ex) {
            CLOSESOCK(s);
            {
                std::lock_guard<std::mutex> lk(ipLock_);
                auto it = perIp_.find(ip);
                if (it != perIp_.end() && --it->second <= 0) {
                    perIp_.erase(it);
                }
            }
            --active_;
            Log("Failed to spawn client thread: %s", ex.what());
        }
    }
}

void HttpAssetServer::ClientThread(SockHandle handle, uint32_t ip) {
    NativeSock s = static_cast<NativeSock>(handle);
    HandleClient(handle, ip);
#if defined(_WIN32)
    shutdown(s, SD_SEND);
#else
    shutdown(s, SHUT_WR);
#endif
    CLOSESOCK(s);

    {
        std::lock_guard<std::mutex> lk(ipLock_);
        auto it = perIp_.find(ip);
        if (it != perIp_.end() && --it->second <= 0) {
            perIp_.erase(it);
        }
    }
    --active_;
}

void HttpAssetServer::HandleClient(SockHandle handle, uint32_t ip) {
    NativeSock s = static_cast<NativeSock>(handle);
    SetTimeouts(s, 20);

    std::string req;
    char buf[2048];
    while (req.find("\r\n\r\n") == std::string::npos && req.size() < 8192) {
        int n = recv(s, buf, sizeof(buf), 0);
        if (n <= 0) break;
        req.append(buf, static_cast<size_t>(n));
    }

    size_t eol = req.find("\r\n");
    std::string line = eol == std::string::npos ? std::string() : req.substr(0, eol);
    size_t sp1 = line.find(' ');
    size_t sp2 = line.rfind(' ');

    if (line.empty() || sp1 == std::string::npos || sp2 == sp1) {
        SendStatus(s, 400, "Bad Request");
        return;
    }

    std::string method = line.substr(0, sp1);
    std::string target = line.substr(sp1 + 1, sp2 - sp1 - 1);
    bool head = (method == "HEAD");
    if (method != "GET" && !head) {
        SendStatus(s, 405, "Method Not Allowed");
        return;
    }

    std::string rel;
    long long size = 0;
    if (!SafePath(target, rel)) {
        SendStatus(s, 404, "Not Found");
        return;
    }

    std::string full = cfg_.dir + "/" + rel;
    if (!IsRegularFile(full, size)) {
        SendStatus(s, 404, "Not Found");
        return;
    }

    FILE* f = fopen(full.c_str(), "rb");
    if (!f) {
        SendStatus(s, 404, "Not Found");
        return;
    }

    char hdr[256];
    int hl = snprintf(
        hdr, sizeof(hdr),
        "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: %lld\r\nConnection: close\r\nCache-Control: no-cache\r\nServer: sampx_http\r\n\r\n",
        size);
    bool ok = hl > 0 && SendAll(s, hdr, static_cast<size_t>(hl));

    static constexpr size_t kChunk = 64 * 1024;
    std::vector<char> data(head ? 0 : kChunk);
    long long sent = 0;
    while (ok && !head && running_.load()) {
        size_t n = fread(data.data(), 1, kChunk, f);
        if (n == 0) break;
        ok = SendAll(s, data.data(), n);
        sent += static_cast<long long>(n);
    }
    fclose(f);

    if (!head) {
        in_addr a{};
        a.s_addr = ip;
        char ipStr[INET_ADDRSTRLEN] = "unknown";
        inet_ntop(AF_INET, &a, ipStr, sizeof(ipStr));
        Log("%s %s (%lld/%lld bytes) %s", ipStr, rel.c_str(), sent, size,
            (ok && sent == size) ? "ok" : "interrupted");
    }
}

} // namespace sx::omp
