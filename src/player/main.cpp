// SPDX-License-Identifier: GPL-3.0-or-later
// trance-radio: endless trance as raw PCM on stdout, steered over a local Unix socket.
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <thread>
#include <vector>

#include "../core/radio.h"

// ── allocations made by the audio code ──
// Counts operator new and delete while AudioEngine::processLiveBlock runs. C code that calls malloc
// directly is not seen.
namespace {
bool g_inAudio = false;
uint64_t g_audioAllocs = 0;
void count() { if (g_inAudio) ++g_audioAllocs; }
}  // namespace
void* operator new(std::size_t n) {
    count();
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n) { return operator new(n); }
void operator delete(void* p) noexcept { if (p) count(); std::free(p); }
void operator delete[](void* p) noexcept { operator delete(p); }
void operator delete(void* p, std::size_t) noexcept { operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { operator delete(p); }

namespace {

volatile std::sig_atomic_t g_quit = 0;
void on_signal(int) { g_quit = 1; }

constexpr int CHUNK = 4 * radio::BLOCK;
constexpr size_t MAX_CLIENTS = 4;
constexpr size_t MAX_REQUEST = 64 * 1024;

long rss_kb() {
    long pages = 0, resident = 0;
    if (std::FILE* f = std::fopen("/proc/self/statm", "r")) {
        if (std::fscanf(f, "%ld %ld", &pages, &resident) != 2) resident = 0;
        std::fclose(f);
    }
    return resident * (sysconf(_SC_PAGESIZE) / 1024);
}

struct Meter {
    uint64_t samples = 0, clipped = 0, nonFinite = 0;
    double energy = 0, window = 0;
    int windowFrames = 0;
    int silentSeconds = 0, longestSilence = 0, seconds = 0;
    void add(const float* x, int frames) {
        for (int i = 0; i < frames; ++i) {
            for (int ch = 0; ch < 2; ++ch) {
                float v = x[i * 2 + ch];
                if (!std::isfinite(v)) { ++nonFinite; v = 0; }
                if (std::fabs(v) >= 0.999f) ++clipped;
                energy += static_cast<double>(v) * v;
                window += static_cast<double>(v) * v;
                ++samples;
            }
            if (++windowFrames == radio::RATE) {
                const double rms = std::sqrt(window / (2.0 * radio::RATE));
                silentSeconds = rms < 0.001 ? silentSeconds + 1 : 0;   // under -60 dBFS
                longestSilence = std::max(longestSilence, silentSeconds);
                ++seconds;
                window = 0;
                windowFrames = 0;
            }
        }
    }
};

struct Client {
    int fd;
    std::string in;
};

class Control {
  public:
    bool open(const std::string& path) {
        sockaddr_un addr{};
        addr.sun_family = AF_UNIX;
        if (path.size() >= sizeof addr.sun_path) return false;
        std::strcpy(addr.sun_path, path.c_str());
        struct stat st{};
        if (lstat(path.c_str(), &st) == 0) {
            if (!S_ISSOCK(st.st_mode)) return false;
            const int probe = socket(AF_UNIX, SOCK_STREAM, 0);
            const bool live = probe >= 0 && connect(probe, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0;
            if (probe >= 0) close(probe);
            if (live) return false;   // another player owns it
            unlink(path.c_str());
        }
        listen_ = socket(AF_UNIX, SOCK_STREAM, 0);
        if (listen_ < 0) return false;
        const mode_t old = umask(0077);
        const bool ok = bind(listen_, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0 && listen(listen_, 4) == 0;
        umask(old);
        if (!ok) return false;
        fcntl(listen_, F_SETFL, O_NONBLOCK);
        path_ = path;
        return true;
    }
    ~Control() {
        for (const Client& c : clients_) close(c.fd);
        if (listen_ >= 0) close(listen_);
        if (!path_.empty()) unlink(path_.c_str());
    }
    void serve(radio::Radio& r) {
        if (listen_ < 0) return;
        const int fd = accept(listen_, nullptr, nullptr);
        if (fd >= 0) {
            if (clients_.size() >= MAX_CLIENTS) { close(clients_.front().fd); clients_.erase(clients_.begin()); }
            fcntl(fd, F_SETFL, O_NONBLOCK);
            clients_.push_back({fd, {}});
        }
        for (size_t i = 0; i < clients_.size();) {
            Client& c = clients_[i];
            char buf[4096];
            const ssize_t n = recv(c.fd, buf, sizeof buf, 0);
            bool drop = n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR);
            if (n > 0) c.in.append(buf, static_cast<size_t>(n));
            size_t nl;
            while (!drop && (nl = c.in.find('\n')) != std::string::npos) {
                const std::string reply = r.command(c.in.substr(0, nl)) + "\n";
                c.in.erase(0, nl + 1);
                // A client that does not read is dropped: the music never waits for it.
                drop = send(c.fd, reply.data(), reply.size(), MSG_NOSIGNAL) != static_cast<ssize_t>(reply.size());
            }
            drop = drop || c.in.size() > MAX_REQUEST;
            if (drop) { close(c.fd); clients_.erase(clients_.begin() + static_cast<long>(i)); }
            else ++i;
        }
    }

  private:
    int listen_ = -1;
    std::string path_;
    std::vector<Client> clients_;
};

std::string default_socket() {
    if (const char* dir = std::getenv("XDG_RUNTIME_DIR")) return std::string(dir) + "/trance-radio.sock";
    return "/tmp/trance-radio-" + std::to_string(getuid()) + ".sock";
}

int usage() {
    std::fprintf(stderr,
                 "usage: trance-radio [--profile NAME] [--seed N] [--seconds S] [--realtime]\n"
                 "                    [--socket PATH | --no-socket] [--save-dir DIR] [--stats FILE]\n"
                 "       trance-radio profiles\n"
                 "       trance-radio check SONG.ptp\n"
                 "Writes 48000 Hz stereo signed 16-bit little-endian PCM to stdout.\n");
    return 64;
}

// Loads a saved .ptp with the tracker's own reader and plays 20 s of it.
int check(const std::string& path) {
    auto engine = std::make_unique<AudioEngine>();
    songcore::SongcoreHost host(engine.get(), radio::RATE);
    std::string error;
    const std::string& samples = radio::sample_folder(error);
    if (!error.empty() || !host.load_project_file(path, samples) || host.last_media_load().failed) {
        std::fprintf(stderr, "cannot load %s %s\n", path.c_str(), error.c_str());
        return 1;
    }
    host.play_song(0);
    float block[radio::BLOCK * 2];
    Meter m;
    for (int i = 0; i < 20 * radio::RATE / radio::BLOCK; ++i) {
        if (i % 4 == 0) { host.poll(); host.playheads(0); }
        engine->processLiveBlock(block, radio::BLOCK, 2, radio::RATE);
        m.add(block, radio::BLOCK);
    }
    const double rms = std::sqrt(m.energy / static_cast<double>(m.samples));
    std::printf("{\"rms\":%.4f,\"longest_silence_s\":%d,\"playing\":%s}\n", rms, m.longestSilence,
                host.is_playing() ? "true" : "false");
    return rms > 0.01 && host.is_playing() ? 0 : 2;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "check") return check(argv[2]);
    std::string profileError;
    if (!radio::check_profiles(profileError)) {
        std::fprintf(stderr, "built-in profile %s\n", profileError.c_str());
        return 1;
    }
    if (argc == 2 && std::string(argv[1]) == "profiles") {
        for (const radio::Profile& p : radio::profiles())
            std::printf("%-16s %d-%d BPM  %s\n", p.name.c_str(), p.bpmLo, p.bpmHi, p.title.c_str());
        return 0;
    }

    uint64_t seed = 1;
    double seconds = 0;
    int profile = 0;
    bool realtime = false, useSocket = true;
    std::string socketPath = default_socket(), saveDir = ".", statsPath;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        const bool more = i + 1 < argc;
        if (a == "--seed" && more) seed = std::strtoull(argv[++i], nullptr, 10);
        else if (a == "--seconds" && more) seconds = std::atof(argv[++i]);
        else if (a == "--realtime") realtime = true;
        else if (a == "--socket" && more) socketPath = argv[++i];
        else if (a == "--no-socket") useSocket = false;
        else if (a == "--save-dir" && more) saveDir = argv[++i];
        else if (a == "--stats" && more) statsPath = argv[++i];
        else if (a == "--profile" && more) {
            profile = radio::find_profile(argv[++i]);
            if (profile < 0) {
                std::fprintf(stderr, "unknown profile %s; `trance-radio profiles` lists them\n", argv[i]);
                return 64;
            }
        }
        else return usage();
    }
    if (isatty(STDOUT_FILENO)) {
        std::fprintf(stderr, "stdout is a terminal. Pipe the audio, for example:\n"
                             "  trance-radio | aplay -f S16_LE -r 48000 -c 2\n");
        return 64;
    }
    // Audio goes to a private copy of stdout; anything a library prints goes to stderr.
    const int pcm = dup(STDOUT_FILENO);
    dup2(STDERR_FILENO, STDOUT_FILENO);
    std::signal(SIGPIPE, SIG_IGN);
    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);

    radio::Radio r(seed, saveDir, profile);
    radio::audio_section_hook = [](bool inside) { g_inAudio = inside; };
    Control control;
    if (useSocket) {
        if (!control.open(socketPath)) {
            std::fprintf(stderr, "cannot open the control socket %s (is a player already running?)\n", socketPath.c_str());
            return 1;
        }
        std::fprintf(stderr, "seed %llu, control socket %s\n", static_cast<unsigned long long>(seed), socketPath.c_str());
    }

    std::FILE* stats = statsPath.empty() ? nullptr : std::fopen(statsPath.c_str(), "w");
    if (!statsPath.empty() && !stats) return 1;

    static float audio[CHUNK * 2];
    static int16_t out[CHUNK * 2];
    Meter meter;
    const uint64_t total = seconds > 0 ? static_cast<uint64_t>(seconds * radio::RATE) : 0;
    uint64_t frames = 0, nextStat = 0;
    const auto start = std::chrono::steady_clock::now();
    const auto report = [&](bool final) {
        if (!stats) return;
        std::fprintf(stats,
                     "{\"final\":%s,\"audio_s\":%llu,\"wall_s\":%.1f,\"rss_kb\":%ld,\"units\":%llu,"
                     "\"rms\":%.5f,\"clipped\":%llu,\"samples\":%llu,\"non_finite\":%llu,"
                     "\"longest_silence_s\":%d,\"invalid_cells\":%llu,\"repeat_fallbacks\":%llu,"
                     "\"audio_allocs\":%llu}\n",
                     final ? "true" : "false", static_cast<unsigned long long>(frames / radio::RATE),
                     std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(), rss_kb(),
                     static_cast<unsigned long long>(r.units_started()),
                     meter.samples ? std::sqrt(meter.energy / static_cast<double>(meter.samples)) : 0.0,
                     static_cast<unsigned long long>(meter.clipped), static_cast<unsigned long long>(meter.samples),
                     static_cast<unsigned long long>(meter.nonFinite), meter.longestSilence,
                     static_cast<unsigned long long>(r.invalid_cells()),
                     static_cast<unsigned long long>(r.repeat_fallbacks()),
                     static_cast<unsigned long long>(g_audioAllocs));
        std::fflush(stats);
    };

    while (!g_quit && (total == 0 || frames < total)) {
        control.serve(r);
        r.render(audio, CHUNK);
        meter.add(audio, CHUNK);
        for (int i = 0; i < CHUNK * 2; ++i) {
            const float v = std::isfinite(audio[i]) ? std::clamp(audio[i], -1.0f, 1.0f) : 0.0f;
            out[i] = static_cast<int16_t>(v * 32767.0f);
        }
        const char* p = reinterpret_cast<const char*>(out);
        size_t left = sizeof out;
        while (left > 0 && !g_quit) {
            const ssize_t n = write(pcm, p, left);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) { g_quit = 1; break; }   // the listener has gone
            p += n;
            left -= static_cast<size_t>(n);
        }
        frames += CHUNK;
        if (frames >= nextStat) {
            report(false);
            nextStat += 60ULL * radio::RATE;
        }
        if (realtime)
            std::this_thread::sleep_until(start + std::chrono::microseconds(frames * 1000000 / radio::RATE));
    }
    report(true);
    if (stats) std::fclose(stats);
    return 0;
}
