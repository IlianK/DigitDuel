#pragma once

#include "artist.h"

#include <array>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

// Ten artists, one per digit, practising in the background while the screens show them.
// Safe to use from the main thread at any time.
class Studio {
public:
    static constexpr std::array<float, 3> INK_COSTS = {0.0f, 0.3f, 1.0f};  // free, cheap, expensive
    static constexpr int ENOUGH = 60;  // rounds until a digit is usually readable

    // `path`: where the artists are kept between two games, empty = nowhere
    Studio(const Reader& reader, std::string path, std::uint32_t seed);
    ~Studio();

    // Practise all digits at a pace people can follow
    void setRunning(bool running);
    bool running() const { return running_; }

    // Practise as fast as possible until every digit had ENOUGH rounds
    void prepare();
    float prepared() const;  // 0 to 1

    void setInk(int index);
    int ink() const { return ink_; }

    void like(int digit, const Artist::Attempt& attempt);
    void likeCurrent(int digit);
    void reject(int digit);
    void startOver();

    // A copy of one artist, and a number that goes up whenever something changed
    Artist artist(int digit) const;
    long version() const { return version_; }
    long attempts() const { return attempts_; }

private:
    Reader reader_;
    std::string path_;
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::vector<Artist> artists_;
    std::array<long, DIGITS> edits_{};   // counts changes by people, so that old work is thrown away
    std::array<bool, DIGITS> wanted_{};  // by prepare()
    std::atomic<bool> running_{false}, quit_{false};
    std::atomic<int> ink_{1};
    std::atomic<long> version_{0}, attempts_{0};
    std::thread worker_;

    void work();
    void edit(int digit);
    bool load();
    void save() const;
};
