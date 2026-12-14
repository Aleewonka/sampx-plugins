#include "downloader.h"
#include "protocol.h"
#include "util.h"

#include <windows.h>
#include <wininet.h>

#include <atomic>
#include <condition_variable>
#include <cstdio>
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
    size_t size;
    unsigned generation;
};

struct Waiter {
    std::vector<std::string> names;
    ReadyCallback callback;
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
std::atomic<bool> g_running{false};
std::atomic<unsigned> g_liveGeneration{0};

bool FileExistsWithSize(const std::string& path, size_t size) {
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &fad)) return false;
    if (size == 0) return true;
    return fad.nFileSizeHigh == 0 && fad.nFileSizeLow == size;
}

bool Fetch(const Job& job) {
    HINTERNET net = InternetOpenA("sampx", INTERNET_OPEN_TYPE_PRECONFIG, nullptr, nullptr, 0);
    if (!net) return false;
    DWORD flags = INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_NO_COOKIES | INTERNET_FLAG_NO_UI;
    HINTERNET req = InternetOpenUrlA(net, job.url.c_str(), nullptr, 0, flags, 0);
    if (!req) {
        InternetCloseHandle(net);
        return false;
    }

    DWORD status = 0, len = sizeof(status);
    HttpQueryInfoA(req, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &status, &len, nullptr);

    std::string tmp = job.path + ".part";
    FILE* f = status == 200 ? std::fopen(tmp.c_str(), "wb") : nullptr;
    bool ok = f != nullptr;
    size_t total = 0;
    char buf[16384];
    DWORD read = 0;
    while (ok && InternetReadFile(req, buf, sizeof(buf), &read) && read > 0) {
        if (g_liveGeneration != job.generation) ok = false;
        total += read;
        if (total > kMaxFileSize || (job.size && total > job.size)) ok = false;
        if (ok) ok = std::fwrite(buf, 1, read, f) == read;
    }
    if (f) std::fclose(f);
    InternetCloseHandle(req);
    InternetCloseHandle(net);

    if (ok && job.size && total != job.size) ok = false;
    if (ok) ok = MoveFileExA(tmp.c_str(), job.path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
    if (!ok) DeleteFileA(tmp.c_str());
    Log("download %s (%u bytes, http %u) %s", job.name.c_str(), static_cast<unsigned>(total), status, ok ? "ok" : "failed");
    return ok;
}

void WorkerLoop() {
    while (g_running) {
        Job job;
        {
            std::unique_lock lock(g_mtx);
            g_cv.wait(lock, [] { return !g_jobs.empty() || !g_running; });
            if (!g_running) return;
            job = std::move(g_jobs.front());
            g_jobs.pop_front();
        }
        bool ok = job.generation == g_liveGeneration && Fetch(job);
        std::lock_guard lock(g_mtx);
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
        std::lock_guard lock(g_mtx);
        g_jobs.clear();
    }
    g_assets.clear();
    g_waiters.clear();
    g_baseUrl.clear();
}

}

void Init() {
    g_running = true;
    g_worker = std::thread(WorkerLoop);

    net::On("ack", [](const Args& a) {
        std::string url = Arg(a, 1);
        if (url.rfind("http://", 0) == 0 || url.rfind("https://", 0) == 0) {
            if (url.back() != '/') url.push_back('/');
            g_baseUrl = url;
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
    asset.path = CacheDir() + "\\" + version + "_" + name;

    if (FileExistsWithSize(asset.path, size)) {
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
    std::lock_guard lock(g_mtx);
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
    std::erase_if(names, [](const std::string& n) { return n.empty(); });
    g_waiters.push_back({std::move(names), std::move(callback)});
    FlushWaiters();
}

void Process() {
    std::deque<std::pair<Job, bool>> done;
    {
        std::lock_guard lock(g_mtx);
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

void Shutdown() {
    g_running = false;
    g_liveGeneration = ~0u;
    g_cv.notify_all();
    if (g_worker.joinable()) g_worker.detach();
}

}
