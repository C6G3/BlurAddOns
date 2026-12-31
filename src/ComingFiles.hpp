#pragma once
// Files that the game may open before they are here: the 3D models of other players' cars come over the network while it is loading the race already
// (Exchange.hpp). They are in their folders from the start, but empty. Whoever wants to open one waits here until it has come. The game has a thread of
// its own for opening files, so the loading screen goes on meanwhile: it just takes longer. From any thread.

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace addon {

class ComingFiles {
public:
    /// There is nothing in it, yet or again.
    void add(const std::filesystem::path& file);
    /// It is here now. Or there never will be such a file.
    void remove(const std::filesystem::path& file);

    /// Another piece of it has come, so waiting makes sense.
    void hasNews(const std::filesystem::path& file);
    /// Whether anybody brings files now. Without that nobody waits.
    void setBrought(bool isBrought);

    /// Those that somebody is waiting for.
    std::vector<std::filesystem::path> waitedFor() const;

    struct Patience {
        std::chrono::milliseconds all{60'000};
        std::chrono::milliseconds withoutNews{8'000};
    };
    /// Waits until this file is here, and returns true; at once when it isn't one of them. False: it doesn't come, or not in time.
    bool wait(std::string_view file, const Patience& patience = {});

private:
    using Clock = std::chrono::steady_clock;
    struct Entry {
        std::filesystem::path file;
        Clock::time_point news{};   ///< when a piece has come
        Clock::time_point wanted{}; ///< when somebody was waiting
    };
    static std::string keyOf(std::string text);

    mutable std::mutex m_mutex;
    std::condition_variable m_changed;
    std::map<std::string, Entry> m_files; ///< by their paths in small letters
    bool m_isBrought = false;
    std::atomic<bool> m_isEmpty = true; ///< the game opens many files, and hardly ever one of these
};

} // namespace addon
