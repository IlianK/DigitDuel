#include "studio.h"

#include "model/parallel.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace {
using Clock = std::chrono::steady_clock;
constexpr auto PACE = std::chrono::milliseconds(120);  // per round, while people watch
constexpr char MAGIC[8] = {'A', 'R', 'T', 'I', 'S', 'T', '0', '1'};
}  // namespace

Studio::Studio(const Reader& reader, std::string path, std::uint32_t seed) : reader_(reader), path_(std::move(path)) {
    for (int d = 0; d < DIGITS; ++d) artists_.emplace_back(d, seed + d);
    load();
    worker_ = std::thread([this] { work(); });
}

Studio::~Studio() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        quit_ = true;
    }
    wake_.notify_all();
    worker_.join();
    save();
}

void Studio::work() {
    while (true) {
        std::vector<Artist> busy;
        std::array<long, DIGITS> before{};
        {
            std::unique_lock<std::mutex> lock(mutex_);
            auto collect = [&] {
                busy.clear();
                for (int d = 0; d < DIGITS; ++d)
                    if (wanted_[d] || (running_ && !artists_[d].settled())) busy.push_back(artists_[d]);
                return !busy.empty();
            };
            wake_.wait(lock, [&] { return quit_ || collect(); });
            if (quit_) return;
            before = edits_;
        }

        const auto started = Clock::now();
        const float cost = INK_COSTS[ink_];
        inParallel(static_cast<int>(busy.size()), [&](int i) {
            Reader own = reader_;
            busy[i].practise(own, cost);
        });

        std::unique_lock<std::mutex> lock(mutex_);
        for (Artist& a : busy) {
            const int d = a.digit();
            if (edits_[d] != before[d]) continue;  // someone changed it in the meantime
            if (a.rounds() >= ENOUGH) wanted_[d] = false;
            artists_[d] = std::move(a);
            attempts_ += Artist::ATTEMPTS;
        }
        ++version_;
        if (std::all_of(artists_.begin(), artists_.end(), [](const Artist& a) { return a.settled(); })) running_ = false;
        if (running_) wake_.wait_until(lock, started + PACE, [&] { return quit_.load(); });
    }
}

void Studio::setRunning(bool running) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        running_ = running;
        if (running)  // a rested artist gets another chance to improve
            for (int d = 0; d < DIGITS; ++d)
                if (artists_[d].settled()) {
                    edit(d);
                    artists_[d].wakeUp();
                }
    }
    wake_.notify_all();
}

void Studio::prepare() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (int d = 0; d < DIGITS; ++d) wanted_[d] = artists_[d].rounds() < ENOUGH;
    }
    wake_.notify_all();
}

float Studio::prepared() const {
    std::lock_guard<std::mutex> lock(mutex_);
    float sum = 0.0f;
    for (int d = 0; d < DIGITS; ++d) sum += std::min(artists_[d].rounds() / static_cast<float>(ENOUGH), 1.0f);
    return sum / DIGITS;
}

void Studio::edit(int digit) {
    ++edits_[digit];
    ++version_;
}

void Studio::setInk(int index) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (ink_ == index) return;
        ink_ = index;
        for (int d = 0; d < DIGITS; ++d) {
            edit(d);
            artists_[d].wakeUp();
        }
    }
    wake_.notify_all();
}

void Studio::like(int digit, const Artist::Attempt& attempt) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        edit(digit);
        artists_[digit].like(attempt);
    }
    wake_.notify_all();
}

void Studio::likeCurrent(int digit) {
    std::lock_guard<std::mutex> lock(mutex_);
    edit(digit);
    artists_[digit].likeCurrent();
}

void Studio::reject(int digit) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        edit(digit);
        artists_[digit].reject();
    }
    wake_.notify_all();
}

void Studio::startOver() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (int d = 0; d < DIGITS; ++d) {
            edit(d);
            artists_[d].startOver();
        }
        attempts_ = 0;
    }
    wake_.notify_all();
}

Artist Studio::artist(int digit) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return artists_[digit];
}

bool Studio::load() {
    std::ifstream file(path_, std::ios::binary);
    char magic[sizeof MAGIC] = {};
    std::int32_t ink = 0;
    long attempts = 0;
    file.read(magic, sizeof magic);
    file.read(reinterpret_cast<char*>(&ink), sizeof ink);
    if (!file || std::memcmp(magic, MAGIC, sizeof MAGIC) != 0 || ink < 0 || ink >= static_cast<int>(INK_COSTS.size()))
        return false;
    std::vector<Artist> loaded = artists_;
    for (Artist& a : loaded) {
        if (!a.load(file)) return false;
        attempts += static_cast<long>(a.rounds()) * Artist::ATTEMPTS;
    }
    artists_ = std::move(loaded);
    ink_ = ink;
    attempts_ = attempts;
    return true;
}

// First into a second file, so that a crash can't leave half a file behind
void Studio::save() const {
    if (path_.empty()) return;
    const std::string fresh = path_ + ".new";
    {
        std::ofstream file(fresh, std::ios::binary);
        const std::int32_t ink = ink_;
        file.write(MAGIC, sizeof MAGIC);
        file.write(reinterpret_cast<const char*>(&ink), sizeof ink);
        for (const Artist& a : artists_) a.save(file);
        if (!file.good()) return;
    }
    std::rename(fresh.c_str(), path_.c_str());
}
