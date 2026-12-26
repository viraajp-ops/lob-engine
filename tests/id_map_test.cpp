#include "lob/id_map.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <random>
#include <unordered_map>

namespace {

using lob::IdMap;

TEST(IdMap, FindsWhatWasInserted) {
    IdMap map;
    EXPECT_EQ(map.find(0), IdMap::kNotFound);  // 0 is a valid id, not a marker
    map.insert(0, 7);
    map.insert(42, 9);
    EXPECT_EQ(map.find(0), 7u);
    EXPECT_EQ(map.find(42), 9u);
    map.erase(0);
    EXPECT_EQ(map.find(0), IdMap::kNotFound);
    EXPECT_EQ(map.find(42), 9u);
}

TEST(IdMap, MatchesUnorderedMap) {
    std::mt19937_64 rng(7);
    IdMap map;
    std::unordered_map<std::uint64_t, std::uint32_t> expected;
    for (std::uint32_t op = 0; op < 300'000; ++op) {
        const std::uint64_t id = rng() % 5'000;  // few ids, so the same ones come and go
        const auto it = expected.find(id);
        if (it == expected.end()) {
            ASSERT_EQ(map.find(id), IdMap::kNotFound) << "operation " << op;
            map.insert(id, op);
            expected.emplace(id, op);
        } else {
            ASSERT_EQ(map.find(id), it->second) << "operation " << op;
            map.erase(id);
            expected.erase(it);
        }
        ASSERT_EQ(map.size(), expected.size());
    }
    for (const auto& [id, value] : expected) EXPECT_EQ(map.find(id), value);
}

}  // namespace
