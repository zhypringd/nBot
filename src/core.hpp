#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Platform-independent .nbm format and analyzer. No Geode or OS headers.
namespace nbm {

struct Event {
    std::uint32_t frame;
    std::uint8_t button;  // 1 jump, 2 left, 3 right
    std::uint8_t player;  // 1 or 2
    bool down;
    bool operator==(const Event&) const = default;
};

struct Macro {
    std::uint32_t tps = 240;
    std::uint32_t gameVersion = 22091;
    std::int32_t levelId = 0;
    std::vector<Event> events;
};

struct Report {
    std::size_t presses = 0, releases = 0;
    std::size_t outOfOrder = 0, duplicatePresses = 0, orphanReleases = 0, unreleased = 0;
    bool clean() const { return !outOfOrder && !duplicatePresses && !orphanReleases && !unreleased; }
};

constexpr std::size_t kMaxEvents = 2'000'000;

std::vector<std::uint8_t> encode(const Macro& m);
// Returns false and sets error on bad input; out is only written on success.
bool decode(const std::vector<std::uint8_t>& data, Macro& out, std::string& error);
Report analyze(const Macro& m);

}
