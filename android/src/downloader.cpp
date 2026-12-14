#include "downloader.h"
#include "protocol.h"
#include "util.h"

#include <netdb.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>
#include <unordered_map>

namespace sx::dl {

namespace {

constexpr size_t kMaxFileSize = 48u * 1024u * 1024u;

enum class State { Pending, Ready, Failed };

struct Asset {
    std::string version;
    std::string path;
    size_t size = 0;
    State state = State::Pending;
};

struct Job {
    std::string name;
    std::string url;
    std::string path;
    size_t size = 0;
    unsigned generation = 0;
};

struct Waiter {
    std::vector<std::string> names;
    ReadyCallback callback;
};

struct Url {
    std::string host;
    std::string port = "80";
    std::string path = "/";
};

std::unordered_map<std::string, Asset> g_assets;
std::vector<Waiter> g_waiters;
std::string g_baseUrl;
unsigned g_generation = 0;

std::mutex g_mtx;
std::condition_variable g_cv;
std::deque<Job> g_jobs;
std::deque<std::pair<Job, bool>> g_done;
std::thread g_worker;
std::atomic<unsigned> g_liveGeneration{0};

bool FileExistsWithSize(const std::string& path, size_t size) {
    struct stat st{};
    if (stat(path.c_str(), &st) != 0) return false;
    return size == 0 || static_cast<size_t>(st.st_size) == size;
}

bool ParseUrl(const std::string& url, Url& out) {
    if (url.rfind("http://", 0) != 0) return false;
    std::string rest = url.substr(7);
    size_t slash = rest.find('/');
    std::string hostPort = slash == std::string::npos ? rest : rest.substr(0, slash);
    out.path = slash == std::string::npos ? "/" : rest.substr(slash);
    size_t colon = hostPort.find(':');
    out.host = hostPort.substr(0, colon);
    if (colon != std::string::npos) out.port = hostPort.substr(colon + 1);
    return !out.host.empty();
}

int Connect(const Url& u) {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* res = nullptr;
    if (getaddrinfo(u.host.c_str(), u.port.c_str(), &hints, &res) != 0) return -1;
    int fd = -1;
    for (addrinfo* a = res; a; a = a->ai_next) {
        fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (fd < 0) continue;
        timeval tv{15, 0};
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
        if (connect(fd, a->ai_addr, a->ai_addrlen) == 0) break;
        close(fd);
        fd = -1;
    }
    freeaddrinfo(res);
    return fd;
}

bool SendAll(int fd, const std::string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        ssize_t n = send(fd, data.data() + sent, data.size() - sent, 0);
        if (n <= 0) return false;
        sent += static_cast<size_t>(n);
    }
    return true;
}

std::string Lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool Fetch(const Job& job) {
    Url u;
    if (!ParseUrl(job.url, u)) {
        Log("download %s: only http:// urls are supported", job.name.c_str());
        return false;
    }
    int fd = Connect(u);
    if (fd < 0) {
        Log("download %s: connect to %s:%s failed", job.name.c_str(), u.host.c_str(), u.port.c_str());
        return false;
    }
    std::string req = "GET " + u.path + " HTTP/1.0\r\nHost: " + u.host + "\r\nUser-Agent: sampx-android\r\nConnection: close\r\n\r\n";
    if (!SendAll(fd, req)) {
        close(fd);
        return false;
    }

    std::string head;
    char buf[16384];
    size_t headerEnd = std::string::npos;
    while (headerEnd == std::string::npos && head.size() < 16384) {
        ssize_t n = recv(fd, buf, sizeof(buf), 0);
        if (n <= 0) break;
        head.append(buf, static_cast<size_t>(n));
        headerEnd = head.find("\r\n\r\n");
    }
    if (headerEnd == std::string::npos) {
        close(fd);
        return false;
    }

    std::string headers = Lower(head.substr(0, headerEnd));
    int status = 0;
    std::sscanf(headers.c_str(), "http/%*s %d", &status);
    bool chunked = headers.find("transfer-encoding: chunked") != std::string::npos;
    long long expected = -1;
    if (size_t at = headers.find("\r\ncontent-length:"); at != std::string::npos)
        expected = std::strtoll(headers.c_str() + at + 17, nullptr, 10);

    std::string tmp = job.path + ".part";
    FILE* f = status == 200 && !chunked ? std::fopen(tmp.c_str(), "wb") : nullptr;
    bool ok = f != nullptr;
    size_t total = 0;

    auto write = [&](const char* data, size_t len) {
        if (!ok || len == 0) return;
        if (g_liveGeneration != job.generation) ok = false;
        total += len;
        if (total > kMaxFileSize || (job.size && total > job.size)) ok = false;
        if (ok) ok = std::fwrite(data, 1, len, f) == len;
    };

    write(head.data() + headerEnd + 4, head.size() - headerEnd - 4);
    bool cut = false;
    while (ok && !(expected >= 0 && total >= static_cast<unsigned long long>(expected))) {
        ssize_t n = recv(fd, buf, sizeof(buf), 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) {
            cut = n < 0;
            break;
        }
        write(buf, static_cast<size_t>(n));
    }
    if (f) std::fclose(f);
    close(fd);

    if (ok && (cut || (expected >= 0 && total != static_cast<unsigned long long>(expected)))) {
        Log("download %s cut short (%u of %lld bytes)", job.name.c_str(), static_cast<unsigned>(total), expected);
        ok = false;
    }
    if (ok && job.size && total != job.size) ok = false;
    if (ok && !AssetFileComplete(tmp, job.name)) {
        Log("download %s is incomplete (%u bytes)", job.name.c_str(), static_cast<unsigned>(total));
        ok = false;
    }
    if (ok) ok = std::rename(tmp.c_str(), job.path.c_str()) == 0;
    if (!ok) std::remove(tmp.c_str());
    Log("download %s (%u bytes, http %d) %s", job.name.c_str(), static_cast<unsigned>(total), status, ok ? "ok" : "failed");
    return ok;
}

void WorkerLoop() {
    while (true) {
        Job job;
        {
            std::unique_lock<std::mutex> lock(g_mtx);
            g_cv.wait(lock, [] { return !g_jobs.empty(); });
            job = std::move(g_jobs.front());
            g_jobs.pop_front();
        }
        bool ok = job.generation == g_liveGeneration && Fetch(job);
        std::lock_guard<std::mutex> lock(g_mtx);
        g_done.emplace_back(std::move(job), ok);
    }
}

void FlushWaiters() {
    for (size_t i = 0; i < g_waiters.size();) {
        bool ready = true;
        for (auto& n : g_waiters[i].names) {
            auto it = g_assets.find(n);
            if (it == g_assets.end() || it->second.state != State::Ready) {
                ready = false;
                break;
            }
        }
        if (ready) {
            auto cb = std::move(g_waiters[i].callback);
            g_waiters.erase(g_waiters.begin() + static_cast<long>(i));
            cb();
        } else {
            ++i;
        }
    }
}

void ResetSession() {
    ++g_generation;
    g_liveGeneration = g_generation;
    {
        std::lock_guard<std::mutex> lock(g_mtx);
        g_jobs.clear();
    }
    g_assets.clear();
    g_waiters.clear();
    g_baseUrl.clear();
}

}

void Init() {
    g_worker = std::thread(WorkerLoop);
    g_worker.detach();

    net::On("ack", [](const Args& a) {
        std::string url = Arg(a, 1);
        if (url.rfind("https://", 0) == 0) {
            url = "http://" + url.substr(8);
            Log("https is not supported on android, trying %s", url.c_str());
        }
        if (url.rfind("http://", 0) == 0) {
            if (url.back() != '/') url.push_back('/');
            g_baseUrl = url;
        } else if (!url.empty()) {
            Log("asset url '%s' not supported on android, use http://", url.c_str());
        }
    });
    net::On("file", [](const Args& a) {
        Declare(Arg(a, 0), Arg(a, 1), static_cast<size_t>(ToInt(Arg(a, 2))));
    });
    net::OnReset(ResetSession);
}

void Declare(const std::string& name, const std::string& version, size_t size) {
    if (!IsSafeName(name) || !HasAllowedExtension(name) || !IsSafeName(version)) {
        Log("rejected asset '%s'", name.c_str());
        return;
    }
    auto it = g_assets.find(name);
    if (it != g_assets.end() && it->second.version == version) return;

    Asset asset;
    asset.version = version;
    asset.size = size;
    asset.path = CacheDir() + "/" + version + "_" + name;

    bool cached = FileExistsWithSize(asset.path, size);
    if (cached && !size && !AssetFileComplete(asset.path, name)) {
        Log("%s in the cache is incomplete, downloading it again", name.c_str());
        std::remove(asset.path.c_str());
        cached = false;
    }

    if (cached) {
        asset.state = State::Ready;
        g_assets[name] = asset;
        net::Send("file|" + name + "|1");
        FlushWaiters();
        return;
    }
    if (g_baseUrl.empty()) {
        asset.state = State::Failed;
        g_assets[name] = asset;
        net::Send("file|" + name + "|0");
        return;
    }
    g_assets[name] = asset;
    std::lock_guard<std::mutex> lock(g_mtx);
    g_jobs.push_back({name, g_baseUrl + name, asset.path, size, g_generation});
    g_cv.notify_one();
}

bool IsReady(const std::string& name) {
    auto it = g_assets.find(name);
    return it != g_assets.end() && it->second.state == State::Ready;
}

std::string PathOf(const std::string& name) {
    auto it = g_assets.find(name);
    return it != g_assets.end() ? it->second.path : std::string();
}

void WhenReady(std::vector<std::string> names, ReadyCallback callback) {
    names.erase(std::remove_if(names.begin(), names.end(), [](const std::string& n) { return n.empty(); }), names.end());
    g_waiters.push_back({std::move(names), std::move(callback)});
    FlushWaiters();
}

void Process() {
    std::deque<std::pair<Job, bool>> done;
    {
        std::lock_guard<std::mutex> lock(g_mtx);
        done.swap(g_done);
    }
    bool changed = false;
    for (auto& [job, ok] : done) {
        if (job.generation != g_generation) continue;
        auto it = g_assets.find(job.name);
        if (it == g_assets.end() || it->second.path != job.path) continue;
        it->second.state = ok ? State::Ready : State::Failed;
        net::Send(std::string("file|") + job.name + "|" + (ok ? "1" : "0"));
        changed = true;
    }
    if (changed) FlushWaiters();
}

}
