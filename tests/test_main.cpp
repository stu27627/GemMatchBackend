#include "gem_match/game.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <cstdint>
#include <exception>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace {

using namespace gem_match;

int gChecks = 0;

class TestFailure : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

#define CHECK(...)                                                                            \
    do {                                                                                      \
        ++gChecks;                                                                            \
        if (!(__VA_ARGS__)) {                                                                 \
            throw TestFailure(std::string("CHECK failed: ") + #__VA_ARGS__ + " (line " +     \
                              std::to_string(__LINE__) + ")");                                \
        }                                                                                     \
    } while (false)

Grid emptyGrid() {
    Grid grid{};
    for (auto& row : grid) {
        row.fill(GemType::Empty);
    }
    return grid;
}

Grid constantGrid(GemType gem) {
    Grid grid{};
    for (auto& row : grid) {
        row.fill(gem);
    }
    return grid;
}

SpecialGrid noSpecials() {
    SpecialGrid specials{};
    for (auto& row : specials) {
        row.fill(SpecialType::None);
    }
    return specials;
}

int specialCount(const SpecialGrid& specials) {
    int count = 0;
    for (const auto& row : specials) {
        for (const SpecialType special : row) {
            if (special != SpecialType::None) {
                ++count;
            }
        }
    }
    return count;
}

std::array<int, kGemTypeCount> colorCounts(const Grid& grid) {
    std::array<int, kGemTypeCount> counts{};
    for (const auto& row : grid) {
        for (const GemType gem : row) {
            if (isGem(gem)) {
                ++counts[static_cast<std::size_t>(gem)];
            }
        }
    }
    return counts;
}

bool isFull(const Grid& grid) {
    for (const auto& row : grid) {
        for (const GemType gem : row) {
            if (gem == GemType::Empty) {
                return false;
            }
        }
    }
    return true;
}

bool isStableFullBoardWithMove(const Grid& grid) {
    if (!isFull(grid)) {
        return false;
    }
    Board board(grid);
    return board.findMatches().none() && board.hasLegalMove();
}

template <typename T>
std::vector<const T*> eventsOfType(const TurnResult& result) {
    std::vector<const T*> events;
    for (const GameEvent& event : result.events) {
        if (const auto* typed = std::get_if<T>(&event)) {
            events.push_back(typed);
        }
    }
    return events;
}

std::bitset<kCellCount> maskOf(const GemsClearedEvent& event) {
    std::bitset<kCellCount> mask;
    for (const Pos pos : event.cells) {
        CHECK(pos.row >= 0 && pos.row < kBoardSize);
        CHECK(pos.col >= 0 && pos.col < kBoardSize);
        mask.set(static_cast<std::size_t>(cellIndex(pos)));
    }
    return mask;
}

bool hasTrigger(const TurnResult& result, Pos at, SpecialType special) {
    for (const SpecialTriggeredEvent* event : eventsOfType<SpecialTriggeredEvent>(result)) {
        if (event->at == at && event->special == special) {
            return true;
        }
    }
    return false;
}

std::vector<const SpecialCreatedEvent*> creationsBeforeRefill(const TurnResult& result) {
    std::vector<const SpecialCreatedEvent*> events;
    for (const GameEvent& event : result.events) {
        if (std::get_if<GemFellEvent>(&event) != nullptr ||
            std::get_if<GemSpawnedEvent>(&event) != nullptr) {
            break;
        }
        if (const auto* created = std::get_if<SpecialCreatedEvent>(&event)) {
            events.push_back(created);
        }
    }
    return events;
}

std::int64_t verifyScoringEvents(const TurnResult& result, int* maxChain = nullptr,
                                 std::int64_t initialTotal = 0, int expectedLevel = 1,
                                 int* perfectCount = nullptr, bool* feverSeen = nullptr) {
    std::int64_t runningTotal = 0;
    int expectedChain = 1;
    int bestChain = 0;
    int perfects = 0;
    bool fever = false;

    for (const GameEvent& event : result.events) {
        if (const auto* cleared = std::get_if<GemsClearedEvent>(&event)) {
            CHECK(cleared->chain == expectedChain);
            CHECK(cleared->cells.size() >= 3);
            CHECK(cleared->points ==
                  static_cast<std::int64_t>(cleared->cells.size()) * 10 * cleared->chain);

            std::bitset<kCellCount> seen;
            for (const Pos pos : cleared->cells) {
                CHECK(pos.row >= 0 && pos.row < kBoardSize);
                CHECK(pos.col >= 0 && pos.col < kBoardSize);
                const std::size_t index = static_cast<std::size_t>(cellIndex(pos));
                CHECK(!seen.test(index));
                seen.set(index);
            }

            runningTotal += cleared->points;
            bestChain = cleared->chain;
            ++expectedChain;
        } else if (const auto* perfect = std::get_if<PerfectClearEvent>(&event)) {
            CHECK(perfect->level == expectedLevel);
            CHECK(perfect->bonus == 1000LL * expectedLevel);
            CHECK(perfect->chain >= 1);
            runningTotal += perfect->bonus;
            ++perfects;
            fever = fever || perfect->fever;
            // A full-screen clear starts a brand-new chain on the refilled board.
            expectedChain = 1;
        } else if (const auto* score = std::get_if<ScoreChangedEvent>(&event)) {
            CHECK(score->gained > 0);
            CHECK(score->total == initialTotal + runningTotal);
        }
    }

    CHECK(runningTotal == result.gainedScore);
    if (maxChain != nullptr) {
        *maxChain = bestChain;
    }
    if (perfectCount != nullptr) {
        *perfectCount = perfects;
    }
    if (feverSeen != nullptr) {
        *feverSeen = fever;
    }
    return runningTotal;
}

struct MatchSetup {
    Grid before{};
    Grid after{};
    Move move{};
    Pos cell{};
};

std::optional<MatchSetup> findSpecialMatchSetup(std::uint32_t firstSeed) {
    for (std::uint32_t seed = firstSeed; seed < firstSeed + 300; ++seed) {
        Board probe(seed);
        const std::optional<Move> hint = probe.findHint();
        if (!hint) {
            continue;
        }
        MatchSetup setup;
        setup.before = probe.grid();
        setup.after = setup.before;
        std::swap(setup.after[hint->from.row][hint->from.col],
                  setup.after[hint->to.row][hint->to.col]);
        setup.move = *hint;

        const std::bitset<kCellCount> matched = Board(setup.after).findMatches();
        for (int index = 0; index < kCellCount; ++index) {
            if (!matched.test(static_cast<std::size_t>(index))) {
                continue;
            }
            const Pos pos{index / kBoardSize, index % kBoardSize};
            if (pos == hint->from || pos == hint->to) {
                continue;
            }
            if (pos.row == 0 || pos.row == kBoardSize - 1 || pos.col == 0 ||
                pos.col == kBoardSize - 1) {
                continue;
            }
            setup.cell = pos;
            return setup;
        }
    }
    return std::nullopt;
}

void testInitialGeneration() {
    for (const std::uint32_t seed : {0u, 1u, 7u, 42u, 2026u}) {
        Board board(seed);
        CHECK(isFull(board.grid()));
        CHECK(board.findMatches().none());
        CHECK(specialCount(board.specials()) == 0);

        const std::optional<Move> hint = board.findHint();
        CHECK(hint.has_value());
        CHECK(board.areAdjacent(hint->from, hint->to));

        Grid swapped = board.grid();
        std::swap(swapped[hint->from.row][hint->from.col],
                  swapped[hint->to.row][hint->to.col]);
        CHECK(Board(swapped).findMatches().any());
    }

    Board first(42);
    Board second(42);
    Board different(43);
    CHECK(first.grid() == second.grid());
    CHECK(first.grid() != different.grid());
    CHECK(first.findHint() == second.findHint());

    Board resettable(99);
    const Grid generated = resettable.grid();
    resettable.reset(99);
    CHECK(resettable.grid() == generated);
    CHECK(specialCount(resettable.specials()) == 0);

    std::array<long long, kGemTypeCount> totals{};
    constexpr int kSampleBoards = 120;
    for (int index = 0; index < kSampleBoards; ++index) {
        Board board(static_cast<std::uint32_t>(index));
        CHECK(board.findMatches().none());
        CHECK(board.hasLegalMove());
        for (int row = 0; row < kBoardSize; ++row) {
            for (int col = 0; col < kBoardSize; ++col) {
                const GemType gem = board.gemAt({row, col});
                CHECK(isGem(gem));
                ++totals[static_cast<std::size_t>(gem)];
            }
        }
    }
    constexpr long long kTotalSampleGems =
        static_cast<long long>(kSampleBoards) * kCellCount;
    const long long expectedPerColor = kTotalSampleGems / kGemTypeCount;
    for (const long long count : totals) {
        CHECK(count > expectedPerColor * 3 / 4);
        CHECK(count < expectedPerColor * 5 / 4);
    }
}

void testMatchShapes() {
    {
        Grid grid = emptyGrid();
        grid[3][1] = GemType::Red;
        grid[3][2] = GemType::Red;
        grid[3][3] = GemType::Red;
        const std::bitset<kCellCount> matched = Board(grid).findMatches();
        CHECK(matched.count() == 3);
        CHECK(matched.test(static_cast<std::size_t>(cellIndex({3, 1}))));
        CHECK(matched.test(static_cast<std::size_t>(cellIndex({3, 2}))));
        CHECK(matched.test(static_cast<std::size_t>(cellIndex({3, 3}))));
    }

    {
        Grid grid = emptyGrid();
        for (int col = 0; col < 4; ++col) {
            grid[1][col] = GemType::Orange;
        }
        for (int row = 0; row < 5; ++row) {
            grid[row][6] = GemType::Blue;
        }
        const std::bitset<kCellCount> matched = Board(grid).findMatches();
        CHECK(matched.count() == 9);
        CHECK(matched.test(static_cast<std::size_t>(cellIndex({1, 3}))));
        CHECK(matched.test(static_cast<std::size_t>(cellIndex({4, 6}))));
    }

    {
        // The extra arm of a single L is not itself a line and must not be cleared.
        Grid grid = emptyGrid();
        grid[2][2] = GemType::Red;
        grid[2][3] = GemType::Red;
        grid[2][4] = GemType::Red;
        grid[1][2] = GemType::Red;
        const std::bitset<kCellCount> matched = Board(grid).findMatches();
        CHECK(matched.count() == 3);
        CHECK(!matched.test(static_cast<std::size_t>(cellIndex({1, 2}))));
        CHECK(matched.test(static_cast<std::size_t>(cellIndex({2, 4}))));
    }

    {
        // Crossing horizontal and vertical lines share the center without double-counting.
        Grid grid = emptyGrid();
        grid[2][2] = GemType::Red;
        grid[2][3] = GemType::Red;
        grid[2][4] = GemType::Red;
        grid[1][3] = GemType::Red;
        grid[3][3] = GemType::Red;
        const std::bitset<kCellCount> matched = Board(grid).findMatches();
        CHECK(matched.count() == 5);
        CHECK(matched.test(static_cast<std::size_t>(cellIndex({1, 3}))));
        CHECK(matched.test(static_cast<std::size_t>(cellIndex({2, 2}))));
        CHECK(matched.test(static_cast<std::size_t>(cellIndex({3, 3}))));
    }

    {
        Grid grid = emptyGrid();
        grid[0][0] = GemType::Green;
        grid[0][1] = GemType::Green;
        grid[1][0] = GemType::Green;
        CHECK(Board(grid).findMatches().none());
        CHECK(Board(emptyGrid()).findMatches().none());
    }
}

void testClearGravityAndSpecialMovement() {
    Grid grid = emptyGrid();
    grid[0][0] = GemType::Yellow;
    grid[0][1] = GemType::Yellow;
    grid[0][2] = GemType::Yellow;
    grid[7][7] = GemType::Purple;
    SpecialGrid specials = noSpecials();
    specials[0][0] = SpecialType::RowBlaster;
    Board clearBoard(grid, 0, specials);

    const std::bitset<kCellCount> matched = clearBoard.findMatches();
    CHECK(matched.count() == 3);
    CHECK(clearBoard.clear(matched) == 3);
    CHECK(clearBoard.gemAt({0, 0}) == GemType::Empty);
    CHECK(clearBoard.specialAt({0, 0}) == SpecialType::None);
    CHECK(clearBoard.gemAt({7, 7}) == GemType::Purple);
    CHECK(clearBoard.clear(matched) == 0);

    Grid falling = emptyGrid();
    falling[5][0] = GemType::Red;
    falling[7][0] = GemType::Blue;
    falling[6][1] = GemType::Yellow;
    for (int row = 0; row < kBoardSize; ++row) {
        for (int col = 2; col < kBoardSize; ++col) {
            falling[row][col] = GemType::Green;
        }
    }
    SpecialGrid fallingSpecials = noSpecials();
    fallingSpecials[5][0] = SpecialType::Bomb;
    fallingSpecials[7][0] = SpecialType::ColumnBlaster;
    Board board(falling, 123, fallingSpecials);

    const CollapseResult result = board.collapseAndRefill();
    CHECK(isFull(board.grid()));
    CHECK(result.falls.size() == 2);
    CHECK(result.falls[0].from == Pos{5, 0});
    CHECK(result.falls[0].to == Pos{6, 0});
    CHECK(result.falls[0].gem == GemType::Red);
    CHECK(result.falls[0].special == SpecialType::Bomb);
    CHECK(result.falls[1].from == Pos{6, 1});
    CHECK(result.falls[1].to == Pos{7, 1});
    CHECK(result.falls[1].gem == GemType::Yellow);
    CHECK(result.falls[1].special == SpecialType::None);

    CHECK(board.gemAt({6, 0}) == GemType::Red);
    CHECK(board.specialAt({6, 0}) == SpecialType::Bomb);
    CHECK(board.gemAt({7, 0}) == GemType::Blue);
    CHECK(board.specialAt({7, 0}) == SpecialType::ColumnBlaster);
    CHECK(board.gemAt({7, 1}) == GemType::Yellow);
    CHECK(board.specialAt({7, 1}) == SpecialType::None);
    CHECK(result.spawns.size() == 13);

    int columnZeroSpawns = 0;
    int columnOneSpawns = 0;
    for (const GemSpawn& spawn : result.spawns) {
        CHECK(isGem(spawn.gem));
        CHECK(board.specialAt(spawn.at) == SpecialType::None);
        if (spawn.at.col == 0) {
            CHECK(spawn.at.row <= 5);
            ++columnZeroSpawns;
        } else if (spawn.at.col == 1) {
            CHECK(spawn.at.row <= 6);
            ++columnOneSpawns;
        } else {
            CHECK(false);
        }
    }
    CHECK(columnZeroSpawns == 6);
    CHECK(columnOneSpawns == 7);
}

void testRearrangement() {
    Board plain(77);
    const Grid beforePlain = plain.grid();
    const Rearrangement plainChange = plain.rearrangeUntilPlayable();
    CHECK(plainChange.before == beforePlain);
    CHECK(plainChange.after == plain.grid());
    CHECK(plainChange.after != plainChange.before);
    CHECK(isStableFullBoardWithMove(plainChange.after));

    SpecialGrid specials = noSpecials();
    specials[0][0] = SpecialType::RowBlaster;
    specials[7][7] = SpecialType::Bomb;
    Board board(beforePlain, 77, specials);
    const auto beforeCounts = colorCounts(beforePlain);
    const Rearrangement change = board.rearrangeUntilPlayable();
    CHECK(change.before == beforePlain);
    CHECK(change.after == board.grid());
    CHECK(change.specialsBefore == specials);
    CHECK(change.specialsAfter == board.specials());
    CHECK(specialCount(change.specialsAfter) == 2);
    CHECK(isStableFullBoardWithMove(change.after));
    CHECK(colorCounts(change.after) == beforeCounts);

    const Grid allRed = constantGrid(GemType::Red);
    Board impossible(allRed, 5);
    const Rearrangement fallback = impossible.rearrangeUntilPlayable();
    CHECK(fallback.before == allRed);
    CHECK(fallback.after == impossible.grid());
    CHECK(isStableFullBoardWithMove(fallback.after));
    CHECK(specialCount(fallback.specialsAfter) == 0);
    CHECK(colorCounts(fallback.after)[static_cast<std::size_t>(GemType::Red)] < kCellCount);
}

void testSpecialCreation() {
    auto checkCreation = [](Grid grid, Move move, SpecialType expectedSpecial,
                            Pos expectedPos, GemType expectedGem) {
        Game game(grid, 7);
        const TurnResult result = game.trySwap(move.from, move.to);
        CHECK(result.accepted);
        const auto created = creationsBeforeRefill(result);
        CHECK(!created.empty());
        CHECK(created.front()->special == expectedSpecial);
        CHECK(created.front()->at == expectedPos);
        CHECK(created.front()->gem == expectedGem);
        CHECK(verifyScoringEvents(result) == result.gainedScore);
        CHECK(game.score() == result.gainedScore);
    };

    {
        // Horizontal four -> row blaster at the destination of the moved gem.
        Grid grid = emptyGrid();
        grid[3][0] = GemType::Red;
        grid[3][1] = GemType::Red;
        grid[3][2] = GemType::Red;
        grid[3][3] = GemType::Blue;
        grid[4][3] = GemType::Red;
        checkCreation(grid, Move{{4, 3}, {3, 3}}, SpecialType::RowBlaster, {3, 3},
                      GemType::Red);
    }
    {
        Grid grid = emptyGrid();
        grid[0][2] = GemType::Purple;
        grid[1][2] = GemType::Purple;
        grid[2][2] = GemType::Purple;
        grid[3][2] = GemType::Blue;
        grid[3][1] = GemType::Purple;
        checkCreation(grid, Move{{3, 1}, {3, 2}}, SpecialType::ColumnBlaster, {3, 2},
                      GemType::Purple);
    }
    {
        // Straight five -> rainbow gem.
        Grid grid = emptyGrid();
        grid[4][0] = GemType::Red;
        grid[4][1] = GemType::Red;
        grid[4][2] = GemType::Red;
        grid[4][3] = GemType::Red;
        grid[4][4] = GemType::Blue;
        grid[5][4] = GemType::Red;
        checkCreation(grid, Move{{5, 4}, {4, 4}}, SpecialType::ColorBomb, {4, 4},
                      GemType::Red);
    }
    {
        // Crossing horizontal and vertical three -> bomb at the intersection.
        Grid grid = emptyGrid();
        grid[1][3] = GemType::Red;
        grid[2][3] = GemType::Red;
        grid[3][2] = GemType::Red;
        grid[3][3] = GemType::Blue;
        grid[3][4] = GemType::Red;
        grid[4][3] = GemType::Red;
        checkCreation(grid, Move{{4, 3}, {3, 3}}, SpecialType::Bomb, {3, 3},
                      GemType::Red);
    }
    {
        Grid grid = emptyGrid();
        grid[0][0] = GemType::Red;
        grid[0][1] = GemType::Red;
        grid[0][2] = GemType::Blue;
        grid[1][2] = GemType::Red;
        Game game(grid, 7);
        const TurnResult result = game.trySwap({1, 2}, {0, 2});
        CHECK(result.accepted);
        CHECK(creationsBeforeRefill(result).empty());
    }
}

void testSpecialActivations() {
    const std::optional<MatchSetup> found = findSpecialMatchSetup(1);
    CHECK(found.has_value());
    const MatchSetup& setup = *found;

    for (const SpecialType type : {SpecialType::RowBlaster, SpecialType::ColumnBlaster,
                                   SpecialType::Bomb, SpecialType::ColorBomb}) {
        SpecialGrid specials = noSpecials();
        specials[setup.cell.row][setup.cell.col] = type;
        Game game(setup.before, specials, 13);
        const TurnResult result = game.trySwap(setup.move.from, setup.move.to);
        CHECK(result.accepted);
        CHECK(hasTrigger(result, setup.cell, type));

        const auto clearedEvents = eventsOfType<GemsClearedEvent>(result);
        CHECK(!clearedEvents.empty());
        const std::bitset<kCellCount> cleared = maskOf(*clearedEvents.front());
        if (type == SpecialType::RowBlaster) {
            for (int col = 0; col < kBoardSize; ++col) {
                CHECK(cleared.test(static_cast<std::size_t>(
                    cellIndex({setup.cell.row, col}))));
            }
        } else if (type == SpecialType::ColumnBlaster) {
            for (int row = 0; row < kBoardSize; ++row) {
                CHECK(cleared.test(static_cast<std::size_t>(
                    cellIndex({row, setup.cell.col}))));
            }
        } else if (type == SpecialType::Bomb) {
            for (int row = setup.cell.row - 1; row <= setup.cell.row + 1; ++row) {
                for (int col = setup.cell.col - 1; col <= setup.cell.col + 1; ++col) {
                    CHECK(cleared.test(static_cast<std::size_t>(cellIndex({row, col}))));
                }
            }
        } else {
            const GemType targetColor = setup.after[setup.cell.row][setup.cell.col];
            for (int row = 0; row < kBoardSize; ++row) {
                for (int col = 0; col < kBoardSize; ++col) {
                    if (setup.after[row][col] == targetColor) {
                        CHECK(cleared.test(
                            static_cast<std::size_t>(cellIndex({row, col}))));
                    }
                }
            }
        }

        const std::int64_t accounted = verifyScoringEvents(result);
        CHECK(accounted == result.gainedScore);
        CHECK(game.score() == result.gainedScore);
    }
}

void testSpecialSwapCombos() {
    const Grid start = Board(77).grid();

    {
        SpecialGrid specials = noSpecials();
        specials[3][3] = SpecialType::RowBlaster;
        specials[3][4] = SpecialType::ColumnBlaster;
        Game game(start, specials, 5);
        const TurnResult result = game.trySwap({3, 3}, {3, 4});
        CHECK(result.accepted);
        CHECK(game.movesLeft() == game.levelInfo().moves - 1);
        CHECK(hasTrigger(result, {3, 3}, SpecialType::ColumnBlaster));
        CHECK(hasTrigger(result, {3, 4}, SpecialType::RowBlaster));
        const auto clearedEvents = eventsOfType<GemsClearedEvent>(result);
        CHECK(!clearedEvents.empty());
        const std::bitset<kCellCount> cleared = maskOf(*clearedEvents.front());
        for (int index = 0; index < kBoardSize; ++index) {
            CHECK(cleared.test(static_cast<std::size_t>(cellIndex({3, index}))));
            CHECK(cleared.test(static_cast<std::size_t>(cellIndex({index, 3}))));
        }
        CHECK(verifyScoringEvents(result) == result.gainedScore);
    }

    {
        SpecialGrid specials = noSpecials();
        specials[3][3] = SpecialType::Bomb;
        specials[3][4] = SpecialType::Bomb;
        Game game(start, specials, 5);
        const TurnResult result = game.trySwap({3, 3}, {3, 4});
        CHECK(result.accepted);
        CHECK(hasTrigger(result, {3, 3}, SpecialType::Bomb));
        CHECK(hasTrigger(result, {3, 4}, SpecialType::Bomb));
        const auto clearedEvents = eventsOfType<GemsClearedEvent>(result);
        CHECK(!clearedEvents.empty());
        const std::bitset<kCellCount> cleared = maskOf(*clearedEvents.front());
        for (int row = 1; row <= 5; ++row) {
            for (int col = 2; col <= 6; ++col) {
                CHECK(cleared.test(static_cast<std::size_t>(cellIndex({row, col}))));
            }
        }
        CHECK(verifyScoringEvents(result) == result.gainedScore);
    }

    {
        SpecialGrid specials = noSpecials();
        specials[3][3] = SpecialType::RowBlaster;
        specials[3][4] = SpecialType::Bomb;
        Game game(start, specials, 5);
        const TurnResult result = game.trySwap({3, 3}, {3, 4});
        CHECK(result.accepted);
        CHECK(hasTrigger(result, {3, 3}, SpecialType::Bomb));
        CHECK(hasTrigger(result, {3, 4}, SpecialType::RowBlaster));
        const auto clearedEvents = eventsOfType<GemsClearedEvent>(result);
        CHECK(!clearedEvents.empty());
        const std::bitset<kCellCount> cleared = maskOf(*clearedEvents.front());
        for (int col = 0; col < kBoardSize; ++col) {
            for (int row = 2; row <= 4; ++row) {
                CHECK(cleared.test(static_cast<std::size_t>(cellIndex({row, col}))));
            }
        }
        for (int row = 0; row < kBoardSize; ++row) {
            for (int col = 2; col <= 4; ++col) {
                CHECK(cleared.test(static_cast<std::size_t>(cellIndex({row, col}))));
            }
        }
        CHECK(verifyScoringEvents(result) == result.gainedScore);
    }

    {
        SpecialGrid specials = noSpecials();
        specials[3][3] = SpecialType::ColorBomb;
        Game game(start, specials, 5);
        Grid afterSwap = start;
        std::swap(afterSwap[3][3], afterSwap[3][4]);
        const GemType targetColor = afterSwap[3][3];
        const TurnResult result = game.trySwap({3, 3}, {3, 4});
        CHECK(result.accepted);
        CHECK(hasTrigger(result, {3, 4}, SpecialType::ColorBomb));
        const auto clearedEvents = eventsOfType<GemsClearedEvent>(result);
        CHECK(!clearedEvents.empty());
        const std::bitset<kCellCount> cleared = maskOf(*clearedEvents.front());
        int targetCount = 0;
        for (int row = 0; row < kBoardSize; ++row) {
            for (int col = 0; col < kBoardSize; ++col) {
                if (afterSwap[row][col] == targetColor) {
                    ++targetCount;
                    CHECK(cleared.test(static_cast<std::size_t>(cellIndex({row, col}))));
                }
            }
        }
        CHECK(targetCount > 0);
        CHECK(verifyScoringEvents(result) == result.gainedScore);
    }

    {
        SpecialGrid specials = noSpecials();
        specials[3][3] = SpecialType::ColorBomb;
        specials[3][4] = SpecialType::Bomb;
        Game game(start, specials, 5);
        const TurnResult result = game.trySwap({3, 3}, {3, 4});
        CHECK(result.accepted);
        CHECK(hasTrigger(result, {3, 4}, SpecialType::ColorBomb));
        CHECK(hasTrigger(result, {3, 3}, SpecialType::Bomb));
        const auto clearedEvents = eventsOfType<GemsClearedEvent>(result);
        CHECK(!clearedEvents.empty());
        CHECK(clearedEvents.front()->cells.size() == kCellCount);
        const auto perfects = eventsOfType<PerfectClearEvent>(result);
        CHECK(!perfects.empty());
        CHECK(perfects.front()->level == 1);
        CHECK(perfects.front()->bonus == 1000);
        CHECK(perfects.front()->chain == 1);
        CHECK(!perfects.front()->fever);
        CHECK(verifyScoringEvents(result) == result.gainedScore);
    }

    {
        SpecialGrid specials = noSpecials();
        specials[3][3] = SpecialType::ColorBomb;
        specials[3][4] = SpecialType::ColorBomb;
        Game game(start, specials, 5, 5);
        const TurnResult result = game.trySwap({3, 3}, {3, 4});
        CHECK(result.accepted);
        const auto clearedEvents = eventsOfType<GemsClearedEvent>(result);
        CHECK(!clearedEvents.empty());
        CHECK(clearedEvents.front()->cells.size() == kCellCount);
        const auto perfects = eventsOfType<PerfectClearEvent>(result);
        CHECK(!perfects.empty());
        CHECK(perfects.front()->level == 5);
        CHECK(perfects.front()->bonus == 5000);
        CHECK(verifyScoringEvents(result, nullptr, 0, 5) == result.gainedScore);
    }

    {
        // A normal gem cannot trigger a line gem directly; an unmatched swap reverts.
        const Grid base = Board(99).grid();
        const Pos specialPos{0, 0};
        std::optional<Pos> partner;
        for (const Pos candidate : {Pos{0, 1}, Pos{1, 0}}) {
            Grid afterSwap = base;
            std::swap(afterSwap[specialPos.row][specialPos.col],
                      afterSwap[candidate.row][candidate.col]);
            if (Board(afterSwap).findMatches().none()) {
                partner = candidate;
                break;
            }
        }
        CHECK(partner.has_value());
        SpecialGrid specials = noSpecials();
        specials[specialPos.row][specialPos.col] = SpecialType::RowBlaster;
        Game game(base, specials, 3);
        const int moves = game.movesLeft();
        const TurnResult result = game.trySwap(specialPos, *partner);
        CHECK(!result.accepted);
        CHECK(result.reason == RejectReason::NoMatch);
        CHECK(result.events.size() == 2);
        CHECK(game.grid() == base);
        CHECK(game.specials() == specials);
        CHECK(game.movesLeft() == moves);
    }

    {
        const Grid base = Board(0).grid();
        SpecialGrid specials = noSpecials();
        specials[0][0] = SpecialType::ColorBomb;
        specials[0][1] = SpecialType::Bomb;
        const Board board(base, 0, specials);
        const std::optional<Move> hint = board.findHint();
        CHECK(hint.has_value());
        CHECK(*hint == (Move{{0, 0}, {0, 1}}));
    }
}

void testLevelsAndAutoplay() {
    static_assert(kLevelCount == 5, "the campaign must contain five levels");
    CHECK(allLevelConfigs().size() == kLevelCount);
    for (int level = 1; level <= kLevelCount; ++level) {
        const LevelConfig& config = levelConfig(level);
        CHECK(config.number == level);
        CHECK(config.name != nullptr);
        CHECK(config.name[0] != '\0');
        CHECK(config.targetScore > 0);
        CHECK(config.moves > 0);
        if (level > 1) {
            CHECK(config.targetScore > levelConfig(level - 1).targetScore);
        }
    }
    bool configRangeThrows = false;
    try {
        (void)levelConfig(0);
    } catch (const std::out_of_range&) {
        configRangeThrows = true;
    }
    CHECK(configRangeThrows);

    Game game(4);
    int allPerfects = 0;
    bool sawFever = false;
    int maxPerfectsPerTurn = 0;
    for (int level = 1; level <= kLevelCount; ++level) {
        CHECK(game.levelNumber() == level);
        CHECK(game.status() == LevelStatus::Playing);
        CHECK(game.score() == 0);
        CHECK(game.levelInfo().number == level);
        CHECK(game.levelInfo().targetScore == levelConfig(level).targetScore);
        CHECK(game.movesLeft() == levelConfig(level).moves);

        if (level == 1) {
            CHECK(specialCount(game.specials()) == 0);
        } else if (level == 2) {
            CHECK(game.specialAt({2, 2}) == SpecialType::RowBlaster);
            CHECK(game.specialAt({5, 5}) == SpecialType::ColumnBlaster);
            CHECK(specialCount(game.specials()) == 2);
        } else if (level == 3) {
            CHECK(game.specialAt({2, 2}) == SpecialType::Bomb);
            CHECK(game.specialAt({5, 5}) == SpecialType::Bomb);
            CHECK(specialCount(game.specials()) == 2);
        } else if (level == 4) {
            CHECK(game.specialAt({3, 3}) == SpecialType::ColorBomb);
            CHECK(game.specialAt({3, 4}) == SpecialType::Bomb);
            CHECK(specialCount(game.specials()) == 2);
        } else {
            CHECK(game.specialAt({3, 3}) == SpecialType::ColorBomb);
            CHECK(game.specialAt({3, 4}) == SpecialType::ColorBomb);
            CHECK(specialCount(game.specials()) == 2);
        }

        int turns = 0;
        while (game.status() == LevelStatus::Playing) {
            CHECK(game.movesLeft() > 0);
            const int movesBefore = game.movesLeft();
            const std::int64_t scoreBefore = game.score();
            const std::optional<Move> move = game.hint();
            CHECK(move.has_value());

            const TurnResult result = game.trySwap(move->from, move->to);
            CHECK(result.accepted);
            CHECK(game.movesLeft() == movesBefore - 1);

            int maxChain = 0;
            int perfects = 0;
            bool fever = false;
            const std::int64_t accounted = verifyScoringEvents(
                result, &maxChain, scoreBefore, level, &perfects, &fever);
            CHECK(maxChain >= 1);
            CHECK(accounted == result.gainedScore);
            CHECK(game.score() == scoreBefore + result.gainedScore);
            CHECK(isFull(game.grid()));
            CHECK(Board(game.grid()).findMatches().none());
            allPerfects += perfects;
            sawFever = sawFever || fever;
            CHECK(perfects <= 1);
            if (perfects > maxPerfectsPerTurn) {
                maxPerfectsPerTurn = perfects;
            }

            if (game.status() == LevelStatus::Playing) {
                CHECK(game.hint().has_value());
            } else if (game.status() == LevelStatus::Cleared) {
                const auto cleared = eventsOfType<LevelClearedEvent>(result);
                CHECK(cleared.size() == 1);
                CHECK(cleared.front()->level == level);
                CHECK(cleared.front()->score == game.score());
            } else {
                const auto failed = eventsOfType<LevelFailedEvent>(result);
                CHECK(failed.size() == 1);
                CHECK(failed.front()->level == level);
            }
            ++turns;
        }

        std::cout << "  level " << level << " (" << game.levelInfo().name << "): score "
                  << game.score() << "/" << game.levelInfo().targetScore << " in " << turns
                  << "/" << game.levelInfo().moves << " moves, status="
                  << levelStatusName(game.status()) << "\n";
        CHECK(game.status() == LevelStatus::Cleared);
        CHECK(game.movesLeft() == game.levelInfo().moves - turns);

        if (level < kLevelCount) {
            CHECK(game.hasNextLevel());
            CHECK(game.nextLevel());
        } else {
            CHECK(!game.hasNextLevel());
            CHECK(!game.nextLevel());
        }
    }
    CHECK(allPerfects >= 2);
    CHECK(sawFever);
    std::cout << "  autoplay observed " << allPerfects << " PERFECT clear(s), fever="
              << (sawFever ? "yes" : "no") << ", max perfects per turn="
              << maxPerfectsPerTurn << "\n";
}

void testLevelSelect() {
    Game game(4);
    const Grid initialGrid = game.grid();
    const SpecialGrid initialSpecials = game.specials();

    CHECK(game.startLevel(4));
    CHECK(game.levelNumber() == 4);
    CHECK(game.status() == LevelStatus::Playing);
    CHECK(game.score() == 0);
    CHECK(game.movesLeft() == levelConfig(4).moves);
    CHECK(game.grid() == Board(4u + 3u * 7919u).grid());
    CHECK(game.specialAt({3, 3}) == SpecialType::ColorBomb);
    CHECK(game.specialAt({3, 4}) == SpecialType::Bomb);
    const std::optional<Move> level4Hint = game.hint();
    CHECK(level4Hint.has_value());
    CHECK(*level4Hint == (Move{{3, 3}, {3, 4}}));

    const Grid beforeInvalid = game.grid();
    const int movesBeforeInvalid = game.movesLeft();
    CHECK(!game.startLevel(0));
    CHECK(!game.startLevel(-1));
    CHECK(!game.startLevel(6));
    CHECK(game.levelNumber() == 4);
    CHECK(game.grid() == beforeInvalid);
    CHECK(game.score() == 0);
    CHECK(game.movesLeft() == movesBeforeInvalid);
    CHECK(game.status() == LevelStatus::Playing);

    const TurnResult level4Move = game.trySwap(level4Hint->from, level4Hint->to);
    CHECK(level4Move.accepted);
    CHECK(!eventsOfType<PerfectClearEvent>(level4Move).empty());
    CHECK(game.score() >= 4640);
    CHECK(game.status() == LevelStatus::Playing);

    CHECK(game.startLevel(5));
    CHECK(game.levelNumber() == 5);
    CHECK(game.status() == LevelStatus::Playing);
    CHECK(game.score() == 0);
    CHECK(game.movesLeft() == levelConfig(5).moves);
    CHECK(game.grid() == Board(4u + 4u * 7919u).grid());
    CHECK(game.specialAt({3, 3}) == SpecialType::ColorBomb);
    CHECK(game.specialAt({3, 4}) == SpecialType::ColorBomb);
    const std::optional<Move> level5Hint = game.hint();
    CHECK(level5Hint.has_value());
    CHECK(*level5Hint == (Move{{3, 3}, {3, 4}}));
    const TurnResult finale = game.trySwap(level5Hint->from, level5Hint->to);
    CHECK(finale.accepted);
    const auto perfects = eventsOfType<PerfectClearEvent>(finale);
    CHECK(!perfects.empty());
    CHECK(perfects.front()->level == 5);
    CHECK(perfects.front()->bonus == 5000);
    CHECK(game.status() == LevelStatus::Cleared);
    CHECK(game.hasNextLevel() == false);
    CHECK(!game.nextLevel());

    CHECK(game.startLevel(2));
    CHECK(game.levelNumber() == 2);
    CHECK(game.status() == LevelStatus::Playing);
    CHECK(game.score() == 0);
    CHECK(game.movesLeft() == levelConfig(2).moves);
    CHECK(game.specialAt({2, 2}) == SpecialType::RowBlaster);
    CHECK(game.specialAt({5, 5}) == SpecialType::ColumnBlaster);

    CHECK(game.startLevel(1));
    CHECK(game.levelNumber() == 1);
    CHECK(game.status() == LevelStatus::Playing);
    CHECK(game.score() == 0);
    CHECK(game.movesLeft() == levelConfig(1).moves);
    CHECK(game.grid() == initialGrid);
    CHECK(game.specials() == initialSpecials);
}

void testLevelFailureAndRetry() {
    bool foundFailure = false;
    for (std::uint32_t seed = 0; seed < 300 && !foundFailure; ++seed) {
        Game game(seed);
        for (int level = 1; level <= kLevelCount && !foundFailure; ++level) {
            CHECK(game.levelNumber() == level);
            CHECK(game.status() == LevelStatus::Playing);
            CHECK(game.score() == 0);
            const Grid initialGrid = game.grid();
            const SpecialGrid initialSpecials = game.specials();
            const int initialMoves = game.movesLeft();
            CHECK(initialMoves == levelConfig(level).moves);
            TurnResult lastResult;

            while (game.status() == LevelStatus::Playing) {
                const std::optional<Move> move = game.hint();
                CHECK(move.has_value());
                const std::int64_t before = game.score();
                lastResult = game.trySwap(move->from, move->to);
                CHECK(lastResult.accepted);
                verifyScoringEvents(lastResult, nullptr, before, level);
            }

            if (game.status() == LevelStatus::Failed) {
                foundFailure = true;
                CHECK(game.levelNumber() == level);
                CHECK(game.movesLeft() == 0);
                CHECK(game.score() < game.levelInfo().targetScore);
                CHECK(!game.hint().has_value());
                const auto failed = eventsOfType<LevelFailedEvent>(lastResult);
                CHECK(failed.size() == 1);
                CHECK(failed.front()->level == level);
                CHECK(failed.front()->score == game.score());
                CHECK(failed.front()->targetScore == game.levelInfo().targetScore);

                const TurnResult finished = game.trySwap({0, 0}, {0, 1});
                CHECK(!finished.accepted);
                CHECK(finished.reason == RejectReason::LevelFinished);
                CHECK(finished.events.empty());
                CHECK(!game.nextLevel());
                CHECK(game.levelNumber() == level);

                CHECK(game.restartLevel());
                CHECK(game.status() == LevelStatus::Playing);
                CHECK(game.levelNumber() == level);
                CHECK(game.score() == 0);
                CHECK(game.movesLeft() == initialMoves);
                CHECK(game.grid() == initialGrid);
                CHECK(game.specials() == initialSpecials);
                break;
            }

            if (level < kLevelCount) {
                CHECK(game.status() == LevelStatus::Cleared);
                CHECK(game.nextLevel());
            }
        }
    }
    CHECK(foundFailure);
}

void testGameSwapAndRevert() {
    Board genesis(42);
    const Grid start = genesis.grid();
    const std::optional<Move> goodMove = genesis.findHint();
    CHECK(goodMove.has_value());

    {
        Game game(start, 42);
        const int moves = game.movesLeft();
        const TurnResult result = game.trySwap(goodMove->from, goodMove->to);
        CHECK(result.accepted);
        CHECK(result.reason == RejectReason::None);
        CHECK(result.gainedScore > 0);
        CHECK(verifyScoringEvents(result) == game.score());
        CHECK(game.movesLeft() == moves - 1);
        CHECK(!result.events.empty());

        const auto* swapped = std::get_if<SwappedEvent>(&result.events.front());
        CHECK(swapped != nullptr);
        CHECK(swapped->from == goodMove->from);
        CHECK(swapped->to == goodMove->to);
        CHECK(isStableFullBoardWithMove(game.grid()));
    }

    {
        Game game(start, 42);
        const int moves = game.movesLeft();
        const TurnResult outside = game.trySwap({-1, 0}, {0, 0});
        CHECK(!outside.accepted);
        CHECK(outside.reason == RejectReason::OutOfBounds);
        CHECK(outside.gainedScore == 0);
        CHECK(outside.events.empty());

        const TurnResult diagonal = game.trySwap({0, 0}, {1, 1});
        CHECK(!diagonal.accepted);
        CHECK(diagonal.reason == RejectReason::NotAdjacent);

        const TurnResult sameCell = game.trySwap({2, 2}, {2, 2});
        CHECK(!sameCell.accepted);
        CHECK(sameCell.reason == RejectReason::NotAdjacent);
        CHECK(game.grid() == start);
        CHECK(game.score() == 0);
        CHECK(game.movesLeft() == moves);
    }

    {
        std::optional<Move> badMove;
        for (int row = 0; row < kBoardSize && !badMove; ++row) {
            for (int col = 0; col < kBoardSize && !badMove; ++col) {
                if (col + 1 < kBoardSize) {
                    Board probe(start);
                    probe.swapCells({row, col}, {row, col + 1});
                    if (probe.findMatches().none()) {
                        badMove = Move{{row, col}, {row, col + 1}};
                        break;
                    }
                }
                if (row + 1 < kBoardSize) {
                    Board probe(start);
                    probe.swapCells({row, col}, {row + 1, col});
                    if (probe.findMatches().none()) {
                        badMove = Move{{row, col}, {row + 1, col}};
                        break;
                    }
                }
            }
        }
        CHECK(badMove.has_value());

        Game game(start, 42);
        const int moves = game.movesLeft();
        const TurnResult result = game.trySwap(badMove->from, badMove->to);
        CHECK(!result.accepted);
        CHECK(result.reason == RejectReason::NoMatch);
        CHECK(result.gainedScore == 0);
        CHECK(result.events.size() == 2);
        CHECK(std::get_if<SwappedEvent>(&result.events[0]) != nullptr);
        CHECK(std::get_if<SwapRevertedEvent>(&result.events[1]) != nullptr);
        CHECK(game.grid() == start);
        CHECK(game.score() == 0);
        CHECK(game.movesLeft() == moves);
    }

    {
        Grid withEmpty = start;
        withEmpty[0][0] = GemType::Empty;
        Game game(withEmpty, 42);
        const TurnResult result = game.trySwap({0, 0}, {0, 1});
        CHECK(!result.accepted);
        CHECK(result.reason == RejectReason::EmptyCell);
        CHECK(result.events.empty());
        CHECK(game.grid() == withEmpty);
        CHECK(game.score() == 0);
    }
}

void testCascadeAndScoring() {
    bool foundCascade = false;
    std::uint32_t foundSeed = 0;

    for (std::uint32_t seed = 1; seed <= 2000 && !foundCascade; ++seed) {
        Board probe(seed);
        const std::optional<Move> move = probe.findHint();
        if (!move) {
            continue;
        }
        Game game(probe.grid(), seed);
        const TurnResult result = game.trySwap(move->from, move->to);
        if (!result.accepted) {
            continue;
        }

        int maxChain = 0;
        const std::int64_t accounted = verifyScoringEvents(result, &maxChain);
        CHECK(accounted == game.score());
        CHECK(isFull(game.grid()));
        CHECK(Board(game.grid()).findMatches().none());
        if (maxChain >= 2) {
            foundCascade = true;
            foundSeed = seed;
        }
    }
    CHECK(foundCascade);
    std::cout << "  (found a cascade on seed " << foundSeed << ")\n";
}

void testResetAndReproducibility() {
    Game first(123);
    Game second(123);
    CHECK(first.grid() == second.grid());
    CHECK(first.specials() == second.specials());
    CHECK(first.hint() == second.hint());
    CHECK(first.score() == 0);

    const std::optional<Move> move = first.hint();
    CHECK(move.has_value());
    const int initialMoves = first.movesLeft();
    const TurnResult firstResult = first.trySwap(move->from, move->to);
    const TurnResult secondResult = second.trySwap(move->from, move->to);
    CHECK(firstResult.accepted);
    CHECK(secondResult.accepted);
    CHECK(firstResult.gainedScore == secondResult.gainedScore);
    CHECK(firstResult.events.size() == secondResult.events.size());
    CHECK(first.grid() == second.grid());
    CHECK(first.specials() == second.specials());
    CHECK(first.score() == second.score());
    CHECK(first.movesLeft() == initialMoves - 1);
    CHECK(first.score() > 0);

    Board fresh(123);
    first.reset(123);
    CHECK(first.levelNumber() == 1);
    CHECK(first.status() == LevelStatus::Playing);
    CHECK(first.grid() == fresh.grid());
    CHECK(first.specials() == fresh.specials());
    CHECK(first.hint() == fresh.findHint());
    CHECK(first.score() == 0);
    CHECK(first.movesLeft() == levelConfig(1).moves);
}

struct TestCase {
    const char* name;
    void (*run)();
};

}  // namespace

int main() {
    const std::vector<TestCase> tests = {
        {"initial generation", testInitialGeneration},
        {"match shapes", testMatchShapes},
        {"clear, gravity and special movement", testClearGravityAndSpecialMovement},
        {"rearrangement", testRearrangement},
        {"special creation", testSpecialCreation},
        {"special activations", testSpecialActivations},
        {"special swap combos", testSpecialSwapCombos},
        {"levels and autoplay", testLevelsAndAutoplay},
        {"level select", testLevelSelect},
        {"level failure and retry", testLevelFailureAndRetry},
        {"game swap and revert", testGameSwapAndRevert},
        {"cascade and scoring", testCascadeAndScoring},
        {"reset and reproducibility", testResetAndReproducibility},
    };

    int failed = 0;
    for (const TestCase& test : tests) {
        try {
            test.run();
            std::cout << "[PASS] " << test.name << "\n";
        } catch (const std::exception& error) {
            ++failed;
            std::cerr << "[FAIL] " << test.name << ": " << error.what() << "\n";
        }
    }

    std::cout << tests.size() - static_cast<std::size_t>(failed) << "/" << tests.size()
              << " tests passed, " << gChecks << " checks executed.\n";
    return failed == 0 ? 0 : 1;
}
