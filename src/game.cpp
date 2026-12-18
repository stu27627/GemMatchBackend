#include "gem_match/game.hpp"

#include <utility>

namespace gem_match {

Game::Game(std::uint32_t seed) : board_(seed) {}

Game::Game(const Grid& initial, std::uint32_t seed) : board_(initial, seed) {}

void Game::reset(std::uint32_t seed) {
    board_.reset(seed);
    score_ = 0;
}

TurnResult Game::trySwap(Pos a, Pos b) {
    TurnResult result;

    if (!board_.inBounds(a) || !board_.inBounds(b)) {
        result.reason = RejectReason::OutOfBounds;
        return result;
    }
    if (!board_.areAdjacent(a, b)) {
        result.reason = RejectReason::NotAdjacent;
        return result;
    }
    if (board_.gemAt(a) == GemType::Empty || board_.gemAt(b) == GemType::Empty) {
        result.reason = RejectReason::EmptyCell;
        return result;
    }

    board_.swapCells(a, b);
    result.events.emplace_back(SwappedEvent{a, b});

    if (board_.findMatches().none()) {
        board_.swapCells(a, b);
        result.events.emplace_back(SwapRevertedEvent{a, b});
        result.reason = RejectReason::NoMatch;
        return result;
    }

    result.accepted = true;
    int chain = 1;

    // Resolve the initial match and every accidental cascade produced by refills.
    for (;;) {
        const std::bitset<kCellCount> matched = board_.findMatches();
        if (matched.none()) {
            break;
        }

        std::vector<Pos> cells;
        std::int64_t basePoints = 0;
        for (int index = 0; index < kCellCount; ++index) {
            if (!matched.test(static_cast<std::size_t>(index))) {
                continue;
            }
            const Pos pos{index / kBoardSize, index % kBoardSize};
            cells.push_back(pos);
            basePoints += gemBaseScore(board_.gemAt(pos));
        }

        board_.clear(matched);
        const std::int64_t points = basePoints * chain;
        score_ += points;
        result.gainedScore += points;
        result.events.emplace_back(GemsClearedEvent{std::move(cells), chain, points});
        result.events.emplace_back(ScoreChangedEvent{points, score_});

        const CollapseResult collapsed = board_.collapseAndRefill();
        for (const GemFall& fall : collapsed.falls) {
            result.events.emplace_back(GemFellEvent{fall.from, fall.to, fall.gem});
        }
        for (const GemSpawn& spawn : collapsed.spawns) {
            result.events.emplace_back(GemSpawnedEvent{spawn.at, spawn.gem});
        }

        ++chain;
    }

    if (!board_.hasLegalMove()) {
        Rearrangement arrangement = board_.rearrangeUntilPlayable();
        result.events.emplace_back(
            BoardRearrangedEvent{std::move(arrangement.before), std::move(arrangement.after)});
    }

    return result;
}

std::optional<Move> Game::hint() const {
    return board_.findHint();
}

const Grid& Game::grid() const noexcept {
    return board_.grid();
}

std::int64_t Game::score() const noexcept {
    return score_;
}

const char* rejectReasonName(RejectReason reason) noexcept {
    switch (reason) {
        case RejectReason::None:
            return "none";
        case RejectReason::OutOfBounds:
            return "out of bounds";
        case RejectReason::NotAdjacent:
            return "not adjacent";
        case RejectReason::EmptyCell:
            return "empty cell";
        case RejectReason::NoMatch:
            return "no match";
    }
    return "unknown";
}

}  // namespace gem_match
