// Bluesglow – which pedals stand on the board, and in which order the signal goes through them (11.0, shelf: 12.0,
// types and pedals that stay: 13.0)
//
// Every pedal has a parameter that says where it stands: the smaller the value, the earlier. Two with the same value
// stand in the order of the table below. So every set of values is an order, also the ones in between while a host
// sends them one after the other, and a pedal added later only needs a value of its own.
//
// The board has room for eight. The others stand on the shelf (kOnShelf) and are not in the way of the signal, whatever
// their switch says. If a host puts more than eight on the board, the last ones do not fit and stay on the shelf.
//
// The boost was the only pedal with a choice before: "Pure Boost Position" puts it in front of the first drive pedal
// (Pre) or behind the last one (Post). That holds until it gets a place of its own (kOrderBoost, 0: none). Projects
// from before 11.0 say Post or Pre and have no places: so they keep their sound. New ones start with Pre.
#pragma once

#include "Params.hpp"

#include <array>
#include <cstddef>
#include <initializer_list>

namespace bf {

enum Pedal : int { kPedalWah, kPedalComp, kPedalFuzz, kPedalScreamer, kPedalHorse, kPedalBoost, kPedalVibe, kPedalEcho, kPedalTreble, kPedalRadio,
    kPedalBreaker, kPedalOctave, kNumPedals };
// how the shelf is sorted
enum PedalType : int { kTypeFilter, kTypeBoost, kTypeDrive, kTypeFuzz, kTypeTime, kNumPedalTypes };

struct PedalPlace {
    int orderParam, onParam;
    int type;
    int usual;    // rank in the usual order
    // a boost in "Pre" stands in front of the first of these
    constexpr bool drive() const noexcept { return type == kTypeDrive || type == kTypeFuzz; }
};
inline constexpr PedalPlace kPedalPlaces[kNumPedals] = {
    { kOrderWah, kWahOn, kTypeFilter, 2 }, { kOrderComp, kCompOn, kTypeFilter, 3 }, { kOrderFuzz, kFuzzOn, kTypeFuzz, 5 },
    { kOrderScreamer, kTsOn, kTypeDrive, 7 }, { kOrderHorse, kHorseOn, kTypeDrive, 9 }, { kOrderBoost, kBoostOn, kTypeBoost, 4 },
    { kOrderVibe, kVibeOn, kTypeTime, 10 }, { kOrderEcho, kEchoOn, kTypeTime, 11 },
    { kOrderTreble, kTrebleOn, kTypeBoost, 0 },    // it wants the guitar itself
    { kOrderRadio, kRadioOn, kTypeBoost, 1 },      // the way from the guitar to all others
    { kOrderBreaker, kBreakerOn, kTypeDrive, 8 }, { kOrderOctave, kOctaveOn, kTypeFuzz, 6 },
};
constexpr int kBoardRoom = 8;
constexpr float kOnShelf = 16.0f;            // the largest value there is

// The pedals on the board from the guitar to the amp, then those on the shelf in the order of the table
class PedalOrder {
public:
    PedalOrder() noexcept : PedalOrder(std::initializer_list<int> {}) {}
    PedalOrder(std::initializer_list<int> onBoard) noexcept
    {
        for (int pedal : onBoard) all_[static_cast<size_t>(count_++)] = pedal;
        fillShelf();
    }
    size_t size() const noexcept { return static_cast<size_t>(count_); }         // on the board
    int operator[](size_t i) const noexcept { return all_[i]; }                  // from size() on: on the shelf
    const int* begin() const noexcept { return all_.data(); }
    const int* end() const noexcept { return all_.data() + count_; }
    const int* shelf() const noexcept { return end(); }
    const int* shelfEnd() const noexcept { return all_.data() + kNumPedals; }
    bool operator==(const PedalOrder& o) const noexcept { return count_ == o.count_ && all_ == o.all_; }
    bool operator!=(const PedalOrder& o) const noexcept { return !(*this == o); }

    int find(int pedal) const noexcept   // its place on the board, below 0: on the shelf
    {
        for (int i = 0; i < count_; ++i) if (all_[static_cast<size_t>(i)] == pedal) return i;
        return -1;
    }
    // a pedal goes to another place, the others close up
    void move(int from, int to) noexcept
    {
        if (from < 0 || to < 0 || from >= kNumPedals || to >= kNumPedals) return;
        const int pedal = all_[static_cast<size_t>(from)], step = from < to ? 1 : -1;
        for (; from != to; from += step) all_[static_cast<size_t>(from)] = all_[static_cast<size_t>(from + step)];
        all_[static_cast<size_t>(to)] = pedal;
    }
    void putAway(int pedal) noexcept
    {
        const int at = find(pedal);
        if (at < 0) return;
        move(at, count_ - 1);
        --count_;
        fillShelf();
    }
    void putOn(int pedal, int at) noexcept   // from the shelf, if there is room
    {
        if (find(pedal) >= 0 || count_ >= kBoardRoom) return;
        for (int k = count_; k < kNumPedals; ++k) {
            if (all_[static_cast<size_t>(k)] != pedal) continue;
            move(k, count_);
            move(count_++, at);
            return;
        }
    }
    // to a place on the board (below 0: onto the shelf), from wherever it is. On a full board it takes the place of
    // the one that stands there, and that one goes to the shelf
    void place(int pedal, int at) noexcept
    {
        const int from = find(pedal);
        if (at < 0) return putAway(pedal);
        if (from >= 0) return move(from, at);
        if (count_ >= kBoardRoom) putAway(all_[static_cast<size_t>(at)]);
        putOn(pedal, at);
    }
    // where a pedal from the shelf usually belongs among those on the board
    int usualPlace(int pedal) const noexcept
    {
        int at = 0;
        while (at < count_ && kPedalPlaces[all_[static_cast<size_t>(at)]].usual < kPedalPlaces[pedal].usual) ++at;
        return at;
    }
    // the same pedals in the usual order
    PedalOrder usual() const noexcept
    {
        PedalOrder o = *this;
        for (int i = 1; i < count_; ++i)
            for (int k = i; k > 0 && kPedalPlaces[o.all_[static_cast<size_t>(k)]].usual < kPedalPlaces[o.all_[static_cast<size_t>(k - 1)]].usual; --k) o.move(k, k - 1);
        return o;
    }

private:
    void fillShelf() noexcept
    {
        int n = count_;
        for (int pedal = 0; pedal < kNumPedals; ++pedal) if (find(pedal) < 0) all_[static_cast<size_t>(n++)] = pedal;
    }
    std::array<int, kNumPedals> all_ {};
    int count_ = 0;
    friend PedalOrder pedalPlaces(const AmpParams&) noexcept;
};

inline bool boostHasPlace(const AmpParams& p) noexcept { return p[kOrderBoost] >= 0.5f; }
inline float placeValue(const AmpParams& p, int pedal) noexcept
{
    constexpr float kBoostPost = 6.0f;   // between the horse and the vibe
    return pedal == kPedalBoost && !boostHasPlace(p) ? kBoostPost : p[kPedalPlaces[pedal].orderParam];
}
inline bool onShelf(const AmpParams& p, int pedal) noexcept { return placeValue(p, pedal) >= kOnShelf - 0.5f; }
inline bool anyDrive(const AmpParams& p) noexcept
{
    for (int pedal = 0; pedal < kNumPedals; ++pedal) if (kPedalPlaces[pedal].drive() && !onShelf(p, pedal)) return true;
    return false;
}
// in front of the first drive pedal, wherever that stands
inline bool boostInFront(const AmpParams& p) noexcept
{
    return !boostHasPlace(p) && p[kBoostPos] <= 0.5f && anyDrive(p);
}

inline bool isOrderParam(int id) noexcept
{
    for (const PedalPlace& t : kPedalPlaces) if (id == t.orderParam) return true;
    return id == kBoostPos;
}

// by their own places alone
inline PedalOrder pedalPlaces(const AmpParams& p) noexcept
{
    PedalOrder o;
    int n = 0;
    for (int i = 0; i < kNumPedals; ++i) {   // insertion sort: equal ones keep their order
        const float v = placeValue(p, i);
        if (v >= kOnShelf - 0.5f) continue;
        int k = n++;
        for (; k > 0 && placeValue(p, o.all_[static_cast<size_t>(k - 1)]) > v; --k) o.all_[static_cast<size_t>(k)] = o.all_[static_cast<size_t>(k - 1)];
        o.all_[static_cast<size_t>(k)] = i;
    }
    o.count_ = n < kBoardRoom ? n : kBoardRoom;
    o.fillShelf();
    return o;
}
// as one hears it
inline PedalOrder pedalOrder(const AmpParams& p) noexcept
{
    PedalOrder o = pedalPlaces(p);
    const int boost = o.find(kPedalBoost), n = static_cast<int>(o.size());
    if (!boostInFront(p) || boost < 0) return o;
    int drive = 0;
    while (drive < n && !kPedalPlaces[o[static_cast<size_t>(drive)]].drive()) ++drive;
    o.move(boost, boost < drive ? drive - 1 : drive);
    return o;
}
// the settings for an order
inline void setPedalOrder(AmpParams& p, const PedalOrder& o) noexcept
{
    for (size_t k = 0; k < static_cast<size_t>(kNumPedals); ++k) p[kPedalPlaces[o[k]].orderParam] = k < o.size() ? static_cast<float>(k + 1) : kOnShelf;
}
// only the pedals that sound: those that are off go to the shelf
inline PedalOrder usedPedals(const AmpParams& p) noexcept
{
    PedalOrder o = pedalOrder(p);
    for (int pedal = 0; pedal < kNumPedals; ++pedal) if (p[kPedalPlaces[pedal].onParam] <= 0.5f) o.putAway(pedal);
    return o;
}
// the pedals that are on in `p` stand in the same order in both
inline bool sameOrderOfThoseOn(const AmpParams& p, const PedalOrder& a, const PedalOrder& b) noexcept
{
    size_t i = 0, k = 0;
    const auto next = [&](const PedalOrder& o, size_t& at) { while (at < o.size() && p[kPedalPlaces[o[at]].onParam] <= 0.5f) ++at; };
    for (;; ++i, ++k) {
        next(a, i);
        next(b, k);
        if (i == a.size() || k == b.size()) return i == a.size() && k == b.size();
        if (a[i] != b[k]) return false;
    }
}

} // namespace bf
