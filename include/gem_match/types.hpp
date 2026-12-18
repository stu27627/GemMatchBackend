#pragma once

#include <array>
#include <cstdint>

namespace gem_match {

inline constexpr int kBoardSize = 8;
inline constexpr int kGemTypeCount = 6;
inline constexpr int kCellCount = kBoardSize * kBoardSize;

enum class GemType : std::uint8_t {
    Red = 0,
    Orange,
    Yellow,
    Green,
    Blue,
    Purple,
    Empty
};

using Grid = std::array<std::array<GemType, kBoardSize>, kBoardSize>;

[[nodiscard]] constexpr bool isGem(GemType gem) noexcept {
    switch (gem) {
        case GemType::Red:
        case GemType::Orange:
        case GemType::Yellow:
        case GemType::Green:
        case GemType::Blue:
        case GemType::Purple:
            return true;
        case GemType::Empty:
            return false;
    }
    return false;
}

[[nodiscard]] constexpr char gemSymbol(GemType gem) noexcept {
    switch (gem) {
        case GemType::Red:
            return 'R';
        case GemType::Orange:
            return 'O';
        case GemType::Yellow:
            return 'Y';
        case GemType::Green:
            return 'G';
        case GemType::Blue:
            return 'B';
        case GemType::Purple:
            return 'P';
        case GemType::Empty:
            return '.';
    }
    return '?';
}

// All colors share the same base value in the first playable version.
// Keeping this lookup in one place lets special gems get their own values later.
[[nodiscard]] constexpr std::int64_t gemBaseScore(GemType gem) noexcept {
    return isGem(gem) ? 10 : 0;
}

struct Pos {
    int row = 0;
    int col = 0;
};

[[nodiscard]] constexpr bool operator==(const Pos& lhs, const Pos& rhs) noexcept {
    return lhs.row == rhs.row && lhs.col == rhs.col;
}

[[nodiscard]] constexpr bool operator!=(const Pos& lhs, const Pos& rhs) noexcept {
    return !(lhs == rhs);
}

struct Move {
    Pos from{};
    Pos to{};
};

[[nodiscard]] constexpr bool operator==(const Move& lhs, const Move& rhs) noexcept {
    return lhs.from == rhs.from && lhs.to == rhs.to;
}

[[nodiscard]] constexpr int cellIndex(Pos pos) noexcept {
    return pos.row * kBoardSize + pos.col;
}

}  // namespace gem_match
