#if defined(_WIN32)
    #define WIN32_LEAN_AND_MEAN
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <windows.h>
    typedef SOCKET sock_t;
    typedef int socklen_t;
    #define PLUGIN_CALL __stdcall
    #define PLUGIN_EXPORT extern "C"
    #define CLOSESOCK closesocket
    #define BAD_SOCK INVALID_SOCKET
#else
    #include <sys/socket.h>
    #include <sys/stat.h>
    #include <netinet/in.h>
    #include <netinet/tcp.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <signal.h>
    #include <pthread.h>
    #include <time.h>
    typedef int sock_t;
    #define PLUGIN_CALL
    #define PLUGIN_EXPORT extern "C" __attribute__((visibility("default")))
    #define CLOSESOCK close
    #define BAD_SOCK (-1)

    extern "C" int __lxstat64(int ver, const char *path, struct stat64 *buf);
    __asm__(".symver __lxstat64,__lxstat64@GLIBC_2.2");
    __asm__(".symver pthread_create,pthread_create@GLIBC_2.1");
    __asm__(".symver pthread_detach,pthread_detach@GLIBC_2.0");
    __asm__(".symver pthread_join,pthread_join@GLIBC_2.0");
#endif

#include <atomic>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

typedef void (*thread_fn)(void *);
struct ThreadStart { thread_fn fn; void *arg; };

#if defined(_WIN32)
    typedef HANDLE thread_t;
    static DWORD WINAPI ThreadTramp(LPVOID p)
#else
    typedef pthread_t thread_t;
    static void *ThreadTramp(void *p)
#endif
{
    ThreadStart s = *(ThreadStart *)p;
    delete (ThreadStart *)p;
    s.fn(s.arg);
    return 0;
}

static bool SpawnThread(thread_fn fn, void *arg, thread_t *out)
{
    ThreadStart *s = new ThreadStart{ fn, arg };
#if defined(_WIN32)
    HANDLE h = CreateThread(nullptr, 0, ThreadTramp, s, 0, nullptr);
    if (!h)
    {
        delete s;
        return false;
    }
    if (out)
        *out = h;
    else
        CloseHandle(h);
#else
    pthread_t t;
    if (pthread_create(&t, nullptr, ThreadTramp, s) != 0)
    {
        delete s;
        return false;
    }
    if (out)
        *out = t;
    else
        pthread_detach(t);
#endif
    return true;
}

static void JoinThread(thread_t t)
{
#if defined(_WIN32)
    WaitForSingleObject(t, INFINITE);
    CloseHandle(t);
#else
    pthread_join(t, nullptr);
#endif
}

static void SleepMs(int ms)
{
#if defined(_WIN32)
    Sleep((DWORD)ms);
#else
    timespec ts{ ms / 1000, (long)(ms % 1000) * 1000000L };
    nanosleep(&ts, nullptr);
#endif
}

static int ParseInt(const std::string &s)
{
    size_t i = 0;
    bool neg = false;
    if (i < s.size() && (s[i] == '-' || s[i] == '+'))
        neg = s[i++] == '-';
    long v = 0;
    for (; i < s.size() && s[i] >= '0' && s[i] <= '9' && v < 100000000; i++)
        v = v * 10 + (s[i] - '0');
    return (int)(neg ? -v : v);
}

#define SUPPORTS_VERSION        0x0200
#define SUPPORTS_PROCESS_TICK   0x20000
#define PLUGIN_DATA_LOGPRINTF   0x00

typedef void (*logprintf_t)(const char *format, ...);
static logprintf_t logprintf = nullptr;

static std::mutex g_logLock;
static std::vector<std::string> g_logQueue;

static void Log(const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    std::lock_guard<std::mutex> lk(g_logLock);
    if (g_logQueue.size() < 256)
        g_logQueue.push_back(buf);
}

static void FlushLog()
{
    std::vector<std::string> lines;
    {
        std::lock_guard<std::mutex> lk(g_logLock);
        lines.swap(g_logQueue);
    }
    if (logprintf)
        for (auto &l : lines)
            logprintf("[sampx_http] %s", l.c_str());
}

struct Config
{
    int port = 0;
    std::string dir = "sampx_assets";
    int maxConnections = 64;
    int maxPerIp = 4;
    bool enabled = true;
};

static Config g_cfg;

static std::string Trim(const std::string &s)
{
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos)
        return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static std::string Lower(std::string s)
{
    for (auto &c : s)
        c = (char)tolower((unsigned char)c);
    return s;
}

static void ReadKeyValues(const char *path, std::map<std::string, std::string> &out, bool spaceSeparated)
{
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    char line[512];
    while (fgets(line, sizeof(line), f))
    {
        std::string l = Trim(line);
        if (l.empty() || l[0] == '#' || l[0] == ';')
            continue;
        size_t sep = l.find('=');
        if (sep == std::string::npos && spaceSeparated)
            sep = l.find_first_of(" \t");
        if (sep == std::string::npos)
            continue;
        out[Lower(Trim(l.substr(0, sep)))] = Trim(l.substr(sep + 1));
    }
    fclose(f);
}

static void LoadConfig()
{
    std::map<std::string, std::string> server, cfg;
    ReadKeyValues("server.cfg", server, true);
    ReadKeyValues("plugins/sampx_http.cfg", cfg, false);

    int serverPort = server.count("port") ? ParseInt(server["port"]) : 7777;
    if (cfg.count("port"))
        g_cfg.port = ParseInt(cfg["port"]);
    if (g_cfg.port <= 0 || g_cfg.port > 65535)
        g_cfg.port = serverPort;
    if (cfg.count("dir") && !cfg["dir"].empty())
        g_cfg.dir = cfg["dir"];
    if (cfg.count("max_connections"))
        g_cfg.maxConnections = ParseInt(cfg["max_connections"]);
    if (cfg.count("max_per_ip"))
        g_cfg.maxPerIp = ParseInt(cfg["max_per_ip"]);
    if (cfg.count("enabled"))
        g_cfg.enabled = ParseInt(cfg["enabled"]) != 0;

    if (g_cfg.maxConnections < 1)
        g_cfg.maxConnections = 64;
    if (g_cfg.maxPerIp < 1)
        g_cfg.maxPerIp = 4;
    while (!g_cfg.dir.empty() && (g_cfg.dir.back() == '/' || g_cfg.dir.back() == '\\'))
        g_cfg.dir.pop_back();
}

static std::atomic<bool> g_running{ false };
static std::atomic<int> g_active{ 0 };
static sock_t g_listen = BAD_SOCK;
static thread_t g_acceptThread;
static bool g_acceptStarted = false;
static std::mutex g_ipLock;
static std::map<unsigned long, int> g_perIp;

static bool SendAll(sock_t s, const char *data, size_t len)
{
    while (len > 0)
    {
        int n = send(s, data, (int)(len > 65536 ? 65536 : len), 0);
        if (n <= 0)
            return false;
        data += n;
        len -= (size_t)n;
    }
    return true;
}

static void SendStatus(sock_t s, int code, const char *text)
{
    char body[128];
    int bl = snprintf(body, sizeof(body), "%d %s\n", code, text);
    char hdr[256];
    int hl = snprintf(hdr, sizeof(hdr),
        "HTTP/1.1 %d %s\r\nContent-Type: text/plain\r\nContent-Length: %d\r\nConnection: close\r\nServer: sampx_http\r\n\r\n",
        code, text, bl);
    SendAll(s, hdr, (size_t)hl);
    SendAll(s, body, (size_t)bl);
}

static int HexVal(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static bool SafePath(const std::string &target, std::string &rel)
{
    std::string path = target.substr(0, target.find_first_of("?#"));
    rel.clear();
    for (size_t i = 0; i < path.size(); i++)
    {
        char c = path[i];
        if (c == '%')
        {
            if (i + 2 >= path.size())
                return false;
            int h = HexVal(path[i + 1]), l = HexVal(path[i + 2]);
            if (h < 0 || l < 0)
                return false;
            c = (char)(h * 16 + l);
            i += 2;
        }
        rel += c;
    }
    while (!rel.empty() && rel[0] == '/')
        rel.erase(0, 1);
    if (rel.empty() || rel.size() > 200)
        return false;

    size_t start = 0;
    while (start <= rel.size())
    {
        size_t end = rel.find('/', start);
        if (end == std::string::npos)
            end = rel.size();
        std::string part = rel.substr(start, end - start);
        if (part.empty() || part[0] == '.')
            return false;
        for (char c : part)
        {
            unsigned char u = (unsigned char)c;
            if (u < 0x20 || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
                return false;
        }
        start = end + 1;
    }
    return true;
}

static bool IsRegularFile(const std::string &path, long long &size)
{
#if defined(_WIN32)
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &fad))
        return false;
    if (fad.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_HIDDEN))
        return false;
    size = ((long long)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
    return true;
#else
    struct stat64 st;
    if (__lxstat64(3, path.c_str(), &st) != 0 || !S_ISREG(st.st_mode))
        return false;
    size = (long long)st.st_size;
    return true;
#endif
}

static void SetTimeouts(sock_t s, int seconds)
{
#if defined(_WIN32)
    DWORD ms = (DWORD)seconds * 1000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&ms, sizeof(ms));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&ms, sizeof(ms));
#else
    timeval tv{ seconds, 0 };
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif
}

static void HandleClient(sock_t s, unsigned long ip)
{
    SetTimeouts(s, 20);

    std::string req;
    char buf[2048];
    while (req.find("\r\n\r\n") == std::string::npos && req.size() < 8192)
    {
        int n = recv(s, buf, sizeof(buf), 0);
        if (n <= 0)
            break;
        req.append(buf, (size_t)n);
    }

    size_t eol = req.find("\r\n");
    std::string line = eol == std::string::npos ? std::string() : req.substr(0, eol);
    size_t sp1 = line.find(' '), sp2 = line.rfind(' ');

    if (line.empty() || sp1 == std::string::npos || sp2 == sp1)
    {
        SendStatus(s, 400, "Bad Request");
        return;
    }

    std::string method = line.substr(0, sp1);
    std::string target = line.substr(sp1 + 1, sp2 - sp1 - 1);
    bool head = method == "HEAD";
    if (method != "GET" && !head)
    {
        SendStatus(s, 405, "Method Not Allowed");
        return;
    }

    std::string rel;
    long long size = 0;
    if (!SafePath(target, rel))
    {
        SendStatus(s, 404, "Not Found");
        return;
    }
    std::string full = g_cfg.dir + "/" + rel;
    if (!IsRegularFile(full, size))
    {
        SendStatus(s, 404, "Not Found");
        return;
    }

    FILE *f = fopen(full.c_str(), "rb");
    if (!f)
    {
        SendStatus(s, 404, "Not Found");
        return;
    }

    char hdr[256];
    int hl = snprintf(hdr, sizeof(hdr),
        "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: %lld\r\nConnection: close\r\nCache-Control: no-cache\r\nServer: sampx_http\r\n\r\n",
        size);
    bool ok = SendAll(s, hdr, (size_t)hl);

    static const size_t CHUNK = 64 * 1024;
    char *data = head ? nullptr : (char *)malloc(CHUNK);
    long long sent = 0;
    while (ok && data && g_running)
    {
        size_t n = fread(data, 1, CHUNK, f);
        if (n == 0)
            break;
        ok = SendAll(s, data, n);
        sent += (long long)n;
    }
    free(data);
    fclose(f);

    struct in_addr a;
    a.s_addr = ip;
    if (!head)
        Log("%s %s (%lld/%lld byte) %s", inet_ntoa(a), rel.c_str(), sent, size, ok && sent == size ? "ok" : "terputus");
}

static void ClientThread(sock_t s, unsigned long ip)
{
    HandleClient(s, ip);
#if defined(_WIN32)
    shutdown(s, SD_SEND);
#else
    shutdown(s, SHUT_WR);
#endif
    CLOSESOCK(s);

    {
        std::lock_guard<std::mutex> lk(g_ipLock);
        if (--g_perIp[ip] <= 0)
            g_perIp.erase(ip);
    }
    g_active--;
}

struct ClientArg { sock_t s; unsigned long ip; };

static void ClientThreadEntry(void *p)
{
    ClientArg a = *(ClientArg *)p;
    delete (ClientArg *)p;
    ClientThread(a.s, a.ip);
}

static void AcceptLoop()
{
    while (g_running)
    {
        sockaddr_in addr;
        socklen_t len = sizeof(addr);
        sock_t s = accept(g_listen, (sockaddr *)&addr, &len);
        if (s == BAD_SOCK)
        {
            if (!g_running)
                break;
            SleepMs(50);
            continue;
        }

        unsigned long ip = addr.sin_addr.s_addr;
        bool allowed;
        {
            std::lock_guard<std::mutex> lk(g_ipLock);
            allowed = g_active < g_cfg.maxConnections && g_perIp[ip] < g_cfg.maxPerIp;
            if (allowed)
            {
                g_perIp[ip]++;
                g_active++;
            }
            else if (g_perIp[ip] == 0)
            {
                g_perIp.erase(ip);
            }
        }

        if (!allowed)
        {
            SetTimeouts(s, 5);
            SendStatus(s, 503, "Service Unavailable");
            CLOSESOCK(s);
            continue;
        }

        ClientArg *ca = new ClientArg{ s, ip };
        if (!SpawnThread(ClientThreadEntry, ca, nullptr))
        {
            delete ca;
            CLOSESOCK(s);
            std::lock_guard<std::mutex> lk(g_ipLock);
            if (--g_perIp[ip] <= 0)
                g_perIp.erase(ip);
            g_active--;
        }
    }
}

static bool StartServer()
{
#if defined(_WIN32)
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        Log("WSAStartup gagal.");
        return false;
    }
#else
    signal(SIGPIPE, SIG_IGN);
#endif

    g_listen = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (g_listen == BAD_SOCK)
    {
        Log("Tidak bisa membuat socket.");
        return false;
    }

#if !defined(_WIN32)
    int yes = 1;
    setsockopt(g_listen, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
#endif

    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((unsigned short)g_cfg.port);

    if (bind(g_listen, (sockaddr *)&addr, sizeof(addr)) != 0 || listen(g_listen, 64) != 0)
    {
        Log("Port TCP %d sudah dipakai program lain, HTTP tidak aktif.", g_cfg.port);
        CLOSESOCK(g_listen);
        g_listen = BAD_SOCK;
        return false;
    }

    g_running = true;
    g_acceptStarted = SpawnThread([](void *) { AcceptLoop(); }, nullptr, &g_acceptThread);
    if (!g_acceptStarted)
    {
        g_running = false;
        CLOSESOCK(g_listen);
        g_listen = BAD_SOCK;
        Log("Tidak bisa membuat thread.");
        return false;
    }
    return true;
}

static void StopServer()
{
    if (!g_running)
        return;
    g_running = false;
    if (g_listen != BAD_SOCK)
    {
#if !defined(_WIN32)
        shutdown(g_listen, SHUT_RDWR);
#endif
        CLOSESOCK(g_listen);
        g_listen = BAD_SOCK;
    }
    if (g_acceptStarted)
    {
        JoinThread(g_acceptThread);
        g_acceptStarted = false;
    }

    for (int i = 0; i < 60 && g_active > 0; i++)
        SleepMs(50);
#if defined(_WIN32)
    WSACleanup();
#endif
}

PLUGIN_EXPORT unsigned int PLUGIN_CALL Supports()
{
    return SUPPORTS_VERSION | SUPPORTS_PROCESS_TICK;
}

PLUGIN_EXPORT bool PLUGIN_CALL Load(void **ppData)
{
    logprintf = (logprintf_t)ppData[PLUGIN_DATA_LOGPRINTF];

    LoadConfig();
    if (!g_cfg.enabled)
    {
        logprintf("  sampx_http v1.0 by AufaaaQ loaded (disabled in plugins/sampx_http.cfg).");
        return true;
    }

    bool started = StartServer();
    FlushLog();
    if (started)
        logprintf("  sampx_http v1.0 by AufaaaQ loaded: folder '%s' di http://<ip-server>:%d/", g_cfg.dir.c_str(), g_cfg.port);
    return true;
}

PLUGIN_EXPORT void PLUGIN_CALL ProcessTick()
{
    FlushLog();
}

PLUGIN_EXPORT void PLUGIN_CALL Unload()
{
    StopServer();
    FlushLog();
    if (logprintf)
        logprintf("  sampx_http unloaded.");
}
