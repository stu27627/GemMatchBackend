#pragma once

#include "gem_match/board.hpp"

#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

namespace gem_match {

struct SwappedEvent {
    Pos from{};
    Pos to{};
};

struct SwapRevertedEvent {
    Pos from{};
    Pos to{};
};

struct GemsClearedEvent {
    std::vector<Pos> cells;
    int chain = 1;
    std::int64_t points = 0;
};

struct GemFellEvent {
    Pos from{};
    Pos to{};
    GemType gem = GemType::Empty;
};

struct GemSpawnedEvent {
    Pos at{};
    GemType gem = GemType::Empty;
};

struct ScoreChangedEvent {
    std::int64_t gained = 0;
    std::int64_t total = 0;
};

struct BoardRearrangedEvent {
    Grid before{};
    Grid after{};
};

using GameEvent = std::variant<
    SwappedEvent,
    SwapRevertedEvent,
    GemsClearedEvent,
    GemFellEvent,
    GemSpawnedEvent,
    ScoreChangedEvent,
    BoardRearrangedEvent>;

enum class RejectReason : std::uint8_t {
    None = 0,
    OutOfBounds,
    NotAdjacent,
    EmptyCell,
    NoMatch
};

struct TurnResult {
    bool accepted = false;
    RejectReason reason = RejectReason::None;
    std::int64_t gainedScore = 0;
    // Ordered from the requested swap to the final stable board.
    std::vector<GameEvent> events;
};

class Game {
public:
    explicit Game(std::uint32_t seed);
    explicit Game(const Grid& initial, std::uint32_t seed = 0);

    void reset(std::uint32_t seed);

    // Applies a swap. An unmatched swap is rolled back and leaves score/board unchanged.
    TurnResult trySwap(Pos a, Pos b);

    [[nodiscard]] std::optional<Move> hint() const;
    [[nodiscard]] const Grid& grid() const noexcept;
    [[nodiscard]] std::int64_t score() const noexcept;

private:
    Board board_;
    std::int64_t score_ = 0;
};

[[nodiscard]] const char* rejectReasonName(RejectReason reason) noexcept;

}  // namespace gem_match
