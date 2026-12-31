#include "ComingFiles.hpp"

#include <algorithm>
#include <utility>

namespace addon {

using namespace std::chrono_literals;

static constexpr auto kLookEvery = 100ms;

/// The game writes a path in small letters.
std::string ComingFiles::keyOf(std::string text)
{
    std::ranges::transform(text, text.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c == '/' ? '\\' : c; });
    return text;
}

void ComingFiles::add(const std::filesystem::path& file)
{
    const std::scoped_lock lock(m_mutex);
    m_files.try_emplace(keyOf(file.string()), Entry{.file = file});
    m_isEmpty = false;
}

void ComingFiles::remove(const std::filesystem::path& file)
{
    {
        const std::scoped_lock lock(m_mutex);
        m_files.erase(keyOf(file.string()));
        m_isEmpty = m_files.empty();
    }
    m_changed.notify_all();
}

void ComingFiles::hasNews(const std::filesystem::path& file)
{
    const std::scoped_lock lock(m_mutex);
    if (const auto found = m_files.find(keyOf(file.string())); found != m_files.end())
        found->second.news = Clock::now();
}

void ComingFiles::setBrought(bool isBrought)
{
    {
        const std::scoped_lock lock(m_mutex);
        if (std::exchange(m_isBrought, isBrought) == isBrought)
            return;
    }
    m_changed.notify_all();
}

std::vector<std::filesystem::path> ComingFiles::waitedFor() const
{
    std::vector<std::filesystem::path> files;
    if (m_isEmpty)
        return files;
    const std::scoped_lock lock(m_mutex);
    for (const auto& [key, entry] : m_files)
        if (Clock::now() - entry.wanted < 5 * kLookEvery)
            files.push_back(entry.file);
    return files;
}

bool ComingFiles::wait(std::string_view file, const Patience& patience)
{
    if (m_isEmpty)
        return true;
    const std::string key = keyOf(std::string(file));
    const Clock::time_point start = Clock::now();
    std::unique_lock lock(m_mutex);
    for (auto found = m_files.find(key); found != m_files.end(); found = m_files.find(key)) {
        Entry& entry = found->second;
        const Clock::time_point now = Clock::now();
        if (!m_isBrought || now - start > patience.all || now - std::max(start, entry.news) > patience.withoutNews)
            return false;
        entry.wanted = now;
        m_changed.wait_for(lock, kLookEvery);
    }
    return true;
}

} // namespace addon
