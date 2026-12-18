#pragma once

#include "gem_match/types.hpp"

#include <bitset>
#include <cstdint>
#include <optional>
#include <random>
#include <vector>

namespace gem_match {

struct GemFall {
    Pos from{};
    Pos to{};
    GemType gem = GemType::Empty;
};

struct GemSpawn {
    Pos at{};
    GemType gem = GemType::Empty;
};

struct CollapseResult {
    std::vector<GemFall> falls;
    std::vector<GemSpawn> spawns;
};

struct Rearrangement {
    Grid before{};
    Grid after{};
};

class Board {
public:
    // Generates a full board with no existing match and at least one legal move.
    explicit Board(std::uint32_t seed);

    // Low-level constructor used by tests or to restore a known board.
    // It does not alter the supplied cells or verify their playability.
    explicit Board(const Grid& initial, std::uint32_t seed = 0);

    void reset(std::uint32_t seed);

    [[nodiscard]] const Grid& grid() const noexcept;
    [[nodiscard]] GemType gemAt(Pos pos) const noexcept;
    [[nodiscard]] bool inBounds(Pos pos) const noexcept;
    [[nodiscard]] bool areAdjacent(Pos a, Pos b) const noexcept;

    // Low-level operations. Callers are responsible for bounds and adjacency.
    void swapCells(Pos a, Pos b) noexcept;
    [[nodiscard]] std::bitset<kCellCount> findMatches() const;
    int clear(const std::bitset<kCellCount>& cells) noexcept;
    CollapseResult collapseAndRefill();

    // Returns the first adjacent swap that creates a line match, if one exists.
    [[nodiscard]] std::optional<Move> findHint() const;
    [[nodiscard]] bool hasLegalMove() const;

    // Preserves the current gem multiset when a playable permutation exists.
    // Falls back to a fresh playable board if the multiset is impossible to rearrange.
    Rearrangement rearrangeUntilPlayable();

private:
    [[nodiscard]] GemType randomGem();
    void fillWithoutMatches();
    void generatePlayableBoard();
    bool tryShuffleExisting();

    Grid grid_{};
    std::mt19937 rng_;
};

}  // namespace gem_match
