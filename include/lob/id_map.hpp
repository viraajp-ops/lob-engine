#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace lob {

// Hash map from order id to pool index. Open addressing: entries sit directly in
// one array, and a collision moves on to the next slot (linear probing).
class IdMap {
public:
    static constexpr std::uint32_t kNotFound = 0xFFFF'FFFF;

    IdMap() : entries_(kInitialCapacity) {}

    [[nodiscard]] std::size_t size() const { return size_; }

    [[nodiscard]] std::uint32_t find(std::uint64_t id) const {
        std::size_t i = home(id);  // where the id should be if nothing collided
        while (entries_[i].value != kNotFound) {  // an empty slot ends the search
            if(entries_[i].id == id) return entries_[i].value;
            else i=next(i);
        }
        return kNotFound;
    }

    // `id` must not be in the map already, and `value` must not be kNotFound.
    void insert(std::uint64_t id, std::uint32_t value) {
        if (2 * (size_ + 1) > entries_.size()) grow();  // stay at most half full
        std::size_t i = home(id);
        while (entries_[i].value != kNotFound) i = next(i);
        entries_[i] = Entry{id, value};
        ++size_;
    }

    // `id` must be in the map.
    void erase(std::uint64_t id) {
        std::size_t hole = home(id);
        while (entries_[hole].id != id || entries_[hole].value == kNotFound) hole = next(hole);

        // A search stops at the first empty slot, so we can't just leave a gap. Move
        // later entries back into the hole when that brings them closer to home.
        for (std::size_t i = next(hole); entries_[i].value != kNotFound; i = next(i)) {
            const std::size_t distance_from_home = (i - home(entries_[i].id)) & mask();
            const std::size_t distance_from_hole = (i - hole) & mask();
            if (distance_from_home >= distance_from_hole) {
                entries_[hole] = entries_[i];
                hole = i;
            }
        }
        entries_[hole] = Entry{};
        --size_;
    }

private:
    static constexpr std::size_t kInitialCapacity = 1024;  // always a power of two

    struct Entry {
        std::uint64_t id = 0;
        std::uint32_t value = kNotFound;  // kNotFound marks an empty slot
    };

    [[nodiscard]] std::size_t mask() const { return entries_.size() - 1; }
    [[nodiscard]] std::size_t next(std::size_t i) const { return (i + 1) & mask(); }

    // Preferred slot. Multiplying spreads ids out; the high bits are the best mixed.
    [[nodiscard]] std::size_t home(std::uint64_t id) const {
        return static_cast<std::size_t>((id * 0x9E37'79B9'7F4A'7C15ULL) >> 32) & mask();
    }

    void grow() {
        std::vector<Entry> old(entries_.size() * 2);
        std::swap(old, entries_);
        size_ = 0;
        for (const Entry& entry : old) {
            if (entry.value != kNotFound) insert(entry.id, entry.value);
        }
    }

    std::vector<Entry> entries_;
    std::size_t size_ = 0;
};

}  // namespace lob
