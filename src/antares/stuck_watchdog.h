#pragma once

#include <SDL3/SDL.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

// Test only: notices when the game thread stops making progress (no frame published, no wait loop
// ticking) for 10 s, and logs an ERROR with the last steps it took (breadcrumbs). On Windows it
// also writes a minidump of every thread into crashes\ (hang-*.dmp), so a hang that can't be
// reproduced can still be read. Added 2026-12-03 after a battle hung once after a teleport and
// never again. Header-only, like stall_trace.h.
namespace antares::stuck_watchdog {
    inline constexpr int k_stuck_seconds = 10;
    inline constexpr uint32_t k_crumbs = 16;

    inline std::atomic<uint64_t> g_pulse{0};
    inline std::atomic<const char*> g_crumb_what[k_crumbs];
    inline std::atomic<uint64_t> g_crumb_ms[k_crumbs];
    inline std::atomic<uint32_t> g_crumb_next{0};
    inline bool (*g_write_dump)() = nullptr; // set by main.cpp on Windows
    inline std::mutex g_detail_mutex;
    inline std::string g_detail; // the query or command the game thread runs now, if any

    /** The game thread is alive (a frame published, a wait loop ticked). */
    inline void Pulse() {
        g_pulse.fetch_add(1, std::memory_order_relaxed);
    }

    /** A step on the game thread; `what` must be a string literal. Also a pulse. */
    inline void Crumb(const char* what) {
        const uint32_t i = g_crumb_next.fetch_add(1, std::memory_order_relaxed) % k_crumbs;
        g_crumb_ms[i].store(SDL_GetTicks(), std::memory_order_relaxed);
        g_crumb_what[i].store(what, std::memory_order_release);
        Pulse();
    }

    /** What the game thread runs now (a query's JSON), shown with the breadcrumbs; "" when done. */
    inline void Detail(const std::string& what) {
        std::lock_guard<std::mutex> lock(g_detail_mutex);
        g_detail = what.size() > 300 ? what.substr(0, 300) + "..." : what;
    }

    inline std::string Crumbs_() {
        const uint64_t now = SDL_GetTicks();
        const uint32_t next = g_crumb_next.load();
        std::string out;
        for (uint32_t k = 0; k < k_crumbs; ++k) {
            const uint32_t i = (next + k) % k_crumbs;
            const char* what = g_crumb_what[i].load(std::memory_order_acquire);
            if (what == nullptr) {
                continue;
            }
            out += "\n    " + std::to_string((long long)(now - g_crumb_ms[i].load())) + " ms ago: " + what;
        }
        std::lock_guard<std::mutex> lock(g_detail_mutex);
        if (!g_detail.empty()) {
            out += "\n    running now: " + g_detail;
        }
        return out.empty() ? std::string("\n    (none)") : out;
    }

    inline void Watch_() {
        uint64_t last = g_pulse.load();
        int still = 0;
        for (;;) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            const uint64_t now = g_pulse.load();
            if (now != last) {
                if (still >= k_stuck_seconds) {
                    SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "watchdog: the game thread moves again after %d s", still);
                }
                last = now;
                still = 0;
                continue;
            }
            ++still;
            if (still == k_stuck_seconds) {
                SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                    "watchdog: the game thread has made no progress for %d s (stuck, or a very long load); its last steps:%s",
                    still, Crumbs_().c_str());
                if (g_write_dump != nullptr) {
                    const bool written = g_write_dump();
                    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "watchdog: %s", written
                        ? "wrote a hang dump of every thread (crashes\\hang-*.dmp beside logs\\)"
                        : "couldn't write a hang dump");
                }
            } else if (still > k_stuck_seconds && still % 30 == 0) {
                SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "watchdog: the game thread is still stuck after %d s", still);
            }
        }
    }

    /** Starts the watchdog once (the first frame published starts it). */
    inline void Start() {
        static std::once_flag started;
        std::call_once(started, [] { std::thread(Watch_).detach(); });
    }
} // namespace antares::stuck_watchdog
