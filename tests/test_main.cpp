#include "gem_match/game.hpp"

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

std::int64_t verifyScoringEvents(const TurnResult& result, int* maxChain = nullptr,
                                 std::int64_t initialTotal = 0) {
    std::int64_t runningTotal = 0;
    int expectedChain = 1;
    int bestChain = 0;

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
                const int index = cellIndex(pos);
                CHECK(!seen.test(static_cast<std::size_t>(index)));
                seen.set(static_cast<std::size_t>(index));
            }

            runningTotal += cleared->points;
            bestChain = cleared->chain;
            ++expectedChain;
        } else if (const auto* score = std::get_if<ScoreChangedEvent>(&event)) {
            CHECK(score->gained > 0);
            CHECK(score->total == initialTotal + runningTotal);
        }
    }

    CHECK(runningTotal == result.gainedScore);
    if (maxChain != nullptr) {
        *maxChain = bestChain;
    }
    return runningTotal;
}

void testInitialGeneration() {
    for (const std::uint32_t seed : {0u, 1u, 7u, 42u, 2026u}) {
        Board board(seed);
        CHECK(isFull(board.grid()));
        CHECK(board.findMatches().none());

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
        // A three-line is removed, but the extra L-shaped arm is not part of any line.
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

void testClear() {
    Grid grid = emptyGrid();
    grid[0][0] = GemType::Yellow;
    grid[0][1] = GemType::Yellow;
    grid[0][2] = GemType::Yellow;
    grid[7][7] = GemType::Purple;
    Board board(grid);

    const std::bitset<kCellCount> matched = board.findMatches();
    CHECK(matched.count() == 3);
    CHECK(board.clear(matched) == 3);
    CHECK(board.gemAt({0, 0}) == GemType::Empty);
    CHECK(board.gemAt({0, 1}) == GemType::Empty);
    CHECK(board.gemAt({0, 2}) == GemType::Empty);
    CHECK(board.gemAt({7, 7}) == GemType::Purple);
    CHECK(board.clear(matched) == 0);
}

void testGravityAndRefill() {
    Grid grid = emptyGrid();
    grid[5][0] = GemType::Red;
    grid[7][0] = GemType::Blue;
    grid[6][1] = GemType::Yellow;
    for (int row = 0; row < kBoardSize; ++row) {
        for (int col = 2; col < kBoardSize; ++col) {
            grid[row][col] = GemType::Green;
        }
    }
    Board board(grid, 123);

    const CollapseResult result = board.collapseAndRefill();
    CHECK(isFull(board.grid()));
    CHECK(result.falls.size() == 2);
    CHECK(result.falls[0].from == Pos{5, 0});
    CHECK(result.falls[0].to == Pos{6, 0});
    CHECK(result.falls[0].gem == GemType::Red);
    CHECK(result.falls[1].from == Pos{6, 1});
    CHECK(result.falls[1].to == Pos{7, 1});
    CHECK(result.falls[1].gem == GemType::Yellow);

    CHECK(board.gemAt({6, 0}) == GemType::Red);
    CHECK(board.gemAt({7, 0}) == GemType::Blue);
    CHECK(board.gemAt({7, 1}) == GemType::Yellow);
    CHECK(result.spawns.size() == 13);

    int columnZeroSpawns = 0;
    int columnOneSpawns = 0;
    for (const GemSpawn& spawn : result.spawns) {
        CHECK(isGem(spawn.gem));
        CHECK(isGem(board.gemAt(spawn.at)));
        CHECK(spawn.at.row >= 0 && spawn.at.row <= 7);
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
    Board board(77);
    const Grid before = board.grid();
    const auto beforeCounts = colorCounts(before);
    const Rearrangement change = board.rearrangeUntilPlayable();
    CHECK(change.before == before);
    CHECK(change.after == board.grid());
    CHECK(change.after != change.before);
    CHECK(isStableFullBoardWithMove(change.after));
    CHECK(colorCounts(change.after) == beforeCounts);

    const Grid allRed = constantGrid(GemType::Red);
    Board impossible(allRed, 5);
    const Rearrangement fallback = impossible.rearrangeUntilPlayable();
    CHECK(fallback.before == allRed);
    CHECK(fallback.after == impossible.grid());
    CHECK(isStableFullBoardWithMove(fallback.after));
    CHECK(colorCounts(fallback.after)[static_cast<std::size_t>(GemType::Red)] < kCellCount);
}

void testGameSwapAndRevert() {
    Board genesis(42);
    const Grid start = genesis.grid();
    const std::optional<Move> goodMove = genesis.findHint();
    CHECK(goodMove.has_value());

    {
        Game game(start, 42);
        const TurnResult result = game.trySwap(goodMove->from, goodMove->to);
        CHECK(result.accepted);
        CHECK(result.reason == RejectReason::None);
        CHECK(result.gainedScore > 0);
        CHECK(verifyScoringEvents(result) == game.score());
        CHECK(!result.events.empty());

        const auto* swapped = std::get_if<SwappedEvent>(&result.events.front());
        CHECK(swapped != nullptr);
        CHECK(swapped->from == goodMove->from);
        CHECK(swapped->to == goodMove->to);
        CHECK(isStableFullBoardWithMove(game.grid()));
    }

    {
        Game game(start, 42);
        const TurnResult outside = game.trySwap({-1, 0}, {0, 0});
        CHECK(!outside.accepted);
        CHECK(outside.reason == RejectReason::OutOfBounds);
        CHECK(outside.gainedScore == 0);
        CHECK(outside.events.empty());

        const TurnResult diagonal = game.trySwap({0, 0}, {1, 1});
        CHECK(!diagonal.accepted);
        CHECK(diagonal.reason == RejectReason::NotAdjacent);
        CHECK(diagonal.events.empty());

        const TurnResult sameCell = game.trySwap({2, 2}, {2, 2});
        CHECK(!sameCell.accepted);
        CHECK(sameCell.reason == RejectReason::NotAdjacent);
        CHECK(sameCell.events.empty());
        CHECK(game.grid() == start);
        CHECK(game.score() == 0);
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
        const TurnResult result = game.trySwap(badMove->from, badMove->to);
        CHECK(!result.accepted);
        CHECK(result.reason == RejectReason::NoMatch);
        CHECK(result.gainedScore == 0);
        CHECK(result.events.size() == 2);

        const auto* swapped = std::get_if<SwappedEvent>(&result.events[0]);
        const auto* reverted = std::get_if<SwapRevertedEvent>(&result.events[1]);
        CHECK(swapped != nullptr);
        CHECK(reverted != nullptr);
        CHECK(swapped->from == badMove->from);
        CHECK(reverted->to == badMove->to);
        CHECK(game.grid() == start);
        CHECK(game.score() == 0);
    }

    {
        Grid withEmpty = start;
        withEmpty[0][0] = GemType::Empty;
        Game game(withEmpty, 42);
        const TurnResult result = game.trySwap({0, 0}, {0, 1});
        CHECK(!result.accepted);
        CHECK(result.reason == RejectReason::EmptyCell);
        CHECK(result.events.empty());
        CHECK(result.gainedScore == 0);
        CHECK(game.grid() == withEmpty);
        CHECK(game.score() == 0);
    }
}

void testGameCascadeAndScoring() {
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
        CHECK(game.hint().has_value());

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
    CHECK(first.hint() == second.hint());
    CHECK(first.score() == 0);

    const std::optional<Move> move = first.hint();
    CHECK(move.has_value());
    const TurnResult firstResult = first.trySwap(move->from, move->to);
    const TurnResult secondResult = second.trySwap(move->from, move->to);
    CHECK(firstResult.accepted);
    CHECK(secondResult.accepted);
    CHECK(firstResult.gainedScore == secondResult.gainedScore);
    CHECK(firstResult.events.size() == secondResult.events.size());
    CHECK(first.grid() == second.grid());
    CHECK(first.score() == second.score());
    CHECK(first.score() > 0);

    Board fresh(123);
    first.reset(123);
    CHECK(first.grid() == fresh.grid());
    CHECK(first.hint() == fresh.findHint());
    CHECK(first.score() == 0);
}

void testLongRunSimulation() {
    constexpr int kTurnsPerSeed = 2000;
    for (const std::uint32_t seed : {4u, 99u, 2026u}) {
        Game game(seed);
        std::int64_t previousScore = 0;

        for (int turn = 0; turn < kTurnsPerSeed; ++turn) {
            const std::optional<Move> move = game.hint();
            CHECK(move.has_value());

            const TurnResult result = game.trySwap(move->from, move->to);
            CHECK(result.accepted);
            CHECK(result.reason == RejectReason::None);
            CHECK(result.gainedScore > 0);

            int maxChain = 0;
            const std::int64_t accounted =
                verifyScoringEvents(result, &maxChain, previousScore);
            CHECK(maxChain >= 1);
            CHECK(accounted == result.gainedScore);
            CHECK(game.score() == previousScore + result.gainedScore);
            CHECK(isStableFullBoardWithMove(game.grid()));
            previousScore = game.score();
        }
    }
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
        {"clear", testClear},
        {"gravity and refill", testGravityAndRefill},
        {"rearrangement", testRearrangement},
        {"game swap and revert", testGameSwapAndRevert},
        {"game cascade and scoring", testGameCascadeAndScoring},
        {"reset and reproducibility", testResetAndReproducibility},
        {"long-run simulation", testLongRunSimulation},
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
