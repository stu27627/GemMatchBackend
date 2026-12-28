#include "gem_match/game.hpp"

#include <algorithm>
#include <array>
#include <climits>
#include <cstdlib>
#include <cstdint>
#include <queue>
#include <stdexcept>
#include <utility>
#include <vector>

namespace gem_match {
namespace {

constexpr int kDr[4] = {-1, 1, 0, 0};
constexpr int kDc[4] = {0, 0, -1, 1};
constexpr std::int64_t kPerfectBonusPerLevel = 1000;

const std::array<LevelConfig, kLevelCount>& levelTable() {
    static const std::array<LevelConfig, kLevelCount> levels = {{
        {1, "First Spark", 300, 12},
        {2, "Line Storm", 700, 15},
        {3, "Blast Carnival", 900, 16},
        {4, "Rainbow Rush", 5500, 18},
        {5, "Perfect Finale", 5600, 20},
    }};
    return levels;
}

bool inside(int row, int col) noexcept {
    return row >= 0 && row < kBoardSize && col >= 0 && col < kBoardSize;
}

struct SpecialCreation {
    Pos at{};
    GemType gem = GemType::Empty;
    SpecialType special = SpecialType::None;
};

int matchedRunLength(const Grid& grid, const std::bitset<kCellCount>& matched,
                     Pos pos, int dr, int dc) {
    const GemType color = grid[pos.row][pos.col];
    int length = 1;
    for (int row = pos.row - dr, col = pos.col - dc;
         inside(row, col) && matched.test(static_cast<std::size_t>(cellIndex({row, col}))) &&
         grid[row][col] == color;
         row -= dr, col -= dc) {
        ++length;
    }
    for (int row = pos.row + dr, col = pos.col + dc;
         inside(row, col) && matched.test(static_cast<std::size_t>(cellIndex({row, col}))) &&
         grid[row][col] == color;
         row += dr, col += dc) {
        ++length;
    }
    return length;
}

bool containsPos(const std::vector<Pos>& positions, Pos target) {
    return std::find(positions.begin(), positions.end(), target) != positions.end();
}

std::vector<SpecialCreation> findSpecialCreations(
    const Board& board, const std::bitset<kCellCount>& matched, Pos swapA, Pos swapB) {
    std::vector<SpecialCreation> creations;
    const Grid& grid = board.grid();
    std::array<std::array<bool, kBoardSize>, kBoardSize> visited{};

    for (int startRow = 0; startRow < kBoardSize; ++startRow) {
        for (int startCol = 0; startCol < kBoardSize; ++startCol) {
            if (visited[startRow][startCol] ||
                !matched.test(static_cast<std::size_t>(
                    cellIndex({startRow, startCol})))) {
                continue;
            }

            const GemType color = grid[startRow][startCol];
            std::vector<Pos> component;
            std::queue<Pos> pending;
            pending.push({startRow, startCol});
            visited[startRow][startCol] = true;

            while (!pending.empty()) {
                const Pos current = pending.front();
                pending.pop();
                component.push_back(current);
                for (int direction = 0; direction < 4; ++direction) {
                    const int row = current.row + kDr[direction];
                    const int col = current.col + kDc[direction];
                    if (!inside(row, col) || visited[row][col] || grid[row][col] != color ||
                        !matched.test(static_cast<std::size_t>(cellIndex({row, col})))) {
                        continue;
                    }
                    visited[row][col] = true;
                    pending.push({row, col});
                }
            }

            struct CellInfo {
                Pos pos{};
                int horizontal = 1;
                int vertical = 1;
            };
            std::vector<CellInfo> info;
            info.reserve(component.size());
            bool hasColorBomb = false;
            bool hasIntersection = false;
            bool hasHorizontalFour = false;
            bool hasVerticalFour = false;

            for (const Pos pos : component) {
                const int horizontal = matchedRunLength(grid, matched, pos, 0, 1);
                const int vertical = matchedRunLength(grid, matched, pos, 1, 0);
                info.push_back({pos, horizontal, vertical});
                hasColorBomb = hasColorBomb || horizontal >= 5 || vertical >= 5;
                hasIntersection = hasIntersection ||
                                  (horizontal >= 3 && vertical >= 3);
                hasHorizontalFour = hasHorizontalFour || horizontal >= 4;
                hasVerticalFour = hasVerticalFour || vertical >= 4;
            }

            SpecialType special = SpecialType::None;
            if (hasColorBomb) {
                special = SpecialType::ColorBomb;
            } else if (hasIntersection) {
                special = SpecialType::Bomb;
            } else if (hasHorizontalFour) {
                special = SpecialType::RowBlaster;
            } else if (hasVerticalFour) {
                special = SpecialType::ColumnBlaster;
            }
            if (special == SpecialType::None) {
                continue;
            }

            std::vector<Pos> candidates;
            for (const CellInfo& cell : info) {
                const bool qualifies =
                    (special == SpecialType::ColorBomb &&
                     (cell.horizontal >= 5 || cell.vertical >= 5)) ||
                    (special == SpecialType::Bomb && cell.horizontal >= 3 &&
                     cell.vertical >= 3) ||
                    (special == SpecialType::RowBlaster && cell.horizontal >= 4) ||
                    (special == SpecialType::ColumnBlaster && cell.vertical >= 4);
                if (qualifies && board.specialAt(cell.pos) == SpecialType::None &&
                    isGem(board.gemAt(cell.pos))) {
                    candidates.push_back(cell.pos);
                }
            }
            if (candidates.empty()) {
                continue;
            }

            Pos chosen{-1, -1};
            if (containsPos(candidates, swapB)) {
                chosen = swapB;
            } else if (containsPos(candidates, swapA)) {
                chosen = swapA;
            } else {
                int sumRows = 0;
                int sumCols = 0;
                for (const Pos pos : component) {
                    sumRows += pos.row;
                    sumCols += pos.col;
                }
                const int count = static_cast<int>(component.size());
                int bestDistance = INT_MAX;
                for (const Pos candidate : candidates) {
                    const int distance =
                        std::abs(candidate.row * count - sumRows) +
                        std::abs(candidate.col * count - sumCols);
                    if (distance < bestDistance) {
                        bestDistance = distance;
                        chosen = candidate;
                    }
                }
            }
            creations.push_back({chosen, board.gemAt(chosen), special});
        }
    }
    return creations;
}

class EffectResolver {
public:
    explicit EffectResolver(const Board& board) : board_(board) {}

    void addCell(Pos pos) {
        if (!inside(pos.row, pos.col) || board_.gemAt(pos) == GemType::Empty) {
            return;
        }
        const std::size_t index = static_cast<std::size_t>(cellIndex(pos));
        cleared_.set(index);
        if (board_.specialAt(pos) != SpecialType::None && !queued_.test(index)) {
            queued_.set(index);
            pending_.push({pos, board_.specialAt(pos), board_.gemAt(pos)});
        }
    }

    void addEffect(Pos pos, SpecialType special, GemType gem) {
        if (!inside(pos.row, pos.col)) {
            return;
        }
        const std::size_t index = static_cast<std::size_t>(cellIndex(pos));
        cleared_.set(index);
        if (!queued_.test(index)) {
            queued_.set(index);
            pending_.push({pos, special, gem});
        }
    }

    void addRectangle(int minRow, int maxRow, int minCol, int maxCol) {
        for (int row = std::max(0, minRow); row <= std::min(kBoardSize - 1, maxRow);
             ++row) {
            for (int col = std::max(0, minCol); col <= std::min(kBoardSize - 1, maxCol);
                 ++col) {
                addCell({row, col});
            }
        }
    }

    void addAllCells() {
        for (int row = 0; row < kBoardSize; ++row) {
            for (int col = 0; col < kBoardSize; ++col) {
                addCell({row, col});
            }
        }
    }

    void resolve() {
        while (!pending_.empty()) {
            const PendingEffect effect = pending_.front();
            pending_.pop();
            triggered_.push_back({effect.at, effect.gem, effect.special});

            switch (effect.special) {
                case SpecialType::RowBlaster:
                    for (int col = 0; col < kBoardSize; ++col) {
                        addCell({effect.at.row, col});
                    }
                    break;
                case SpecialType::ColumnBlaster:
                    for (int row = 0; row < kBoardSize; ++row) {
                        addCell({row, effect.at.col});
                    }
                    break;
                case SpecialType::Bomb:
                    for (int row = effect.at.row - 1; row <= effect.at.row + 1; ++row) {
                        for (int col = effect.at.col - 1; col <= effect.at.col + 1; ++col) {
                            addCell({row, col});
                        }
                    }
                    break;
                case SpecialType::ColorBomb:
                    for (int row = 0; row < kBoardSize; ++row) {
                        for (int col = 0; col < kBoardSize; ++col) {
                            if (board_.gemAt({row, col}) == effect.gem) {
                                addCell({row, col});
                            }
                        }
                    }
                    break;
                case SpecialType::None:
                    break;
            }
        }
    }

    [[nodiscard]] const std::bitset<kCellCount>& cleared() const noexcept {
        return cleared_;
    }
    [[nodiscard]] const std::vector<SpecialTriggeredEvent>& triggered() const noexcept {
        return triggered_;
    }

private:
    struct PendingEffect {
        Pos at{};
        SpecialType special = SpecialType::None;
        GemType gem = GemType::Empty;
    };

    const Board& board_;
    std::bitset<kCellCount> cleared_{};
    std::bitset<kCellCount> queued_{};
    std::queue<PendingEffect> pending_;
    std::vector<SpecialTriggeredEvent> triggered_;
};

void applySwapCombo(EffectResolver& resolver, const Board& board, Pos a, Pos b) {
    const SpecialType first = board.specialAt(a);
    const SpecialType second = board.specialAt(b);
    const bool firstRainbow = first == SpecialType::ColorBomb;
    const bool secondRainbow = second == SpecialType::ColorBomb;

    if (firstRainbow || secondRainbow) {
        const Pos rainbowPos = firstRainbow ? a : b;
        const Pos otherPos = firstRainbow ? b : a;
        if (board.specialAt(otherPos) == SpecialType::None) {
            // Rainbow + normal: use the normal gem's color, not the rainbow's
            // underlying board color.
            resolver.addEffect(rainbowPos, SpecialType::ColorBomb, board.gemAt(otherPos));
        } else {
            // Rainbow + any special: the whole board goes up in fireworks.
            resolver.addAllCells();
        }
        return;
    }

    const bool firstBomb = first == SpecialType::Bomb;
    const bool secondBomb = second == SpecialType::Bomb;
    if (firstBomb && secondBomb) {
        resolver.addRectangle(b.row - 2, b.row + 2, b.col - 2, b.col + 2);
        return;
    }
    if (firstBomb || secondBomb) {
        const Pos center = firstBomb ? a : b;
        resolver.addRectangle(center.row - 1, center.row + 1, 0, kBoardSize - 1);
        resolver.addRectangle(0, kBoardSize - 1, center.col - 1, center.col + 1);
        return;
    }

    // Two line blasters (or same-orientation pair) trigger both cross-wise effects.
    resolver.addCell(a);
    resolver.addCell(b);
}

}  // namespace

const std::array<LevelConfig, kLevelCount>& allLevelConfigs() noexcept {
    return levelTable();
}

const LevelConfig& levelConfig(int levelNumber) {
    if (levelNumber < 1 || levelNumber > kLevelCount) {
        throw std::out_of_range("level number must be between 1 and 5");
    }
    return levelTable()[static_cast<std::size_t>(levelNumber - 1)];
}

const char* levelStatusName(LevelStatus status) noexcept {
    switch (status) {
        case LevelStatus::Playing:
            return "playing";
        case LevelStatus::Cleared:
            return "cleared";
        case LevelStatus::Failed:
            return "failed";
    }
    return "unknown";
}

Game::Game(std::uint32_t seed) : board_(seed) {
    baseSeed_ = seed;
    levelNumber_ = 1;
    score_ = 0;
    movesLeft_ = levelTable()[0].moves;
    status_ = LevelStatus::Playing;
    applyStartingSpecials();
}

Game::Game(const Grid& initial, std::uint32_t seed)
    : board_(initial, seed), baseSeed_(seed) {
    levelNumber_ = 1;
    score_ = 0;
    movesLeft_ = levelTable()[0].moves;
    status_ = LevelStatus::Playing;
}

Game::Game(const Grid& initial, const SpecialGrid& specials, std::uint32_t seed,
           int levelNumber)
    : board_(initial, seed, specials), baseSeed_(seed), levelNumber_(levelNumber) {
    if (levelNumber < 1 || levelNumber > kLevelCount) {
        throw std::out_of_range("level number must be between 1 and 5");
    }
    score_ = 0;
    movesLeft_ = levelTable()[static_cast<std::size_t>(levelNumber_ - 1)].moves;
    status_ = LevelStatus::Playing;
}

void Game::reset(std::uint32_t seed) {
    baseSeed_ = seed;
    levelNumber_ = 1;
    beginLevel(seed);
}

bool Game::startLevel(int levelNumber) {
    if (levelNumber < 1 || levelNumber > kLevelCount) {
        return false;
    }
    levelNumber_ = levelNumber;
    beginLevel(seedForLevel(levelNumber_));
    return true;
}

void Game::beginLevel(std::uint32_t seed) {
    board_.reset(seed);
    score_ = 0;
    movesLeft_ = levelTable()[static_cast<std::size_t>(levelNumber_ - 1)].moves;
    status_ = LevelStatus::Playing;
    applyStartingSpecials();
}

void Game::applyStartingSpecials() {
    switch (levelNumber_) {
        case 2:
            board_.setSpecial({2, 2}, SpecialType::RowBlaster);
            board_.setSpecial({5, 5}, SpecialType::ColumnBlaster);
            break;
        case 3:
            board_.setSpecial({2, 2}, SpecialType::Bomb);
            board_.setSpecial({5, 5}, SpecialType::Bomb);
            break;
        case 4:
            board_.setSpecial({3, 3}, SpecialType::ColorBomb);
            board_.setSpecial({3, 4}, SpecialType::Bomb);
            break;
        case 5:
            board_.setSpecial({3, 3}, SpecialType::ColorBomb);
            board_.setSpecial({3, 4}, SpecialType::ColorBomb);
            break;
        default:
            break;
    }
}

std::uint32_t Game::seedForLevel(int levelNumber) const noexcept {
    return baseSeed_ + static_cast<std::uint32_t>(levelNumber - 1) * 7919u;
}

bool Game::nextLevel() {
    if (status_ != LevelStatus::Cleared || levelNumber_ >= kLevelCount) {
        return false;
    }
    ++levelNumber_;
    beginLevel(seedForLevel(levelNumber_));
    return true;
}

bool Game::restartLevel() {
    beginLevel(seedForLevel(levelNumber_));
    return true;
}

TurnResult Game::trySwap(Pos a, Pos b) {
    TurnResult result;
    if (status_ != LevelStatus::Playing) {
        result.reason = RejectReason::LevelFinished;
        return result;
    }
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

    const bool comboSwap =
        specialComboTriggers(board_.specialAt(a), board_.specialAt(b));
    board_.swapCells(a, b);
    result.events.emplace_back(SwappedEvent{a, b});

    if (!comboSwap && board_.findMatches().none()) {
        board_.swapCells(a, b);
        result.events.emplace_back(SwapRevertedEvent{a, b});
        result.reason = RejectReason::NoMatch;
        return result;
    }

    result.accepted = true;
    --movesLeft_;
    bool firstWave = true;
    int chain = 1;

    for (;;) {
        const std::bitset<kCellCount> matched = board_.findMatches();
        if (matched.none() && !(firstWave && comboSwap)) {
            break;
        }

        std::vector<SpecialCreation> creations =
            findSpecialCreations(board_, matched, a, b);
        EffectResolver resolver(board_);

        // Custom swap effects must be registered before matched cells so that a
        // rainbow+normal swap uses the target color rather than its own color.
        if (firstWave && comboSwap) {
            applySwapCombo(resolver, board_, a, b);
        }
        for (int index = 0; index < kCellCount; ++index) {
            if (matched.test(static_cast<std::size_t>(index))) {
                resolver.addCell({index / kBoardSize, index % kBoardSize});
            }
        }
        const bool fever = chain >= kFeverChain;
        if (fever) {
            resolver.addAllCells();
        }
        resolver.resolve();

        const std::bitset<kCellCount>& clearedMask = resolver.cleared();
        if (clearedMask.none()) {
            break;
        }
        const bool perfect = clearedMask.count() == static_cast<std::size_t>(kCellCount);

        for (const SpecialTriggeredEvent& event : resolver.triggered()) {
            result.events.emplace_back(event);
        }

        std::vector<Pos> cells;
        std::int64_t basePoints = 0;
        for (int index = 0; index < kCellCount; ++index) {
            if (!clearedMask.test(static_cast<std::size_t>(index))) {
                continue;
            }
            const Pos pos{index / kBoardSize, index % kBoardSize};
            const GemType gem = board_.gemAt(pos);
            if (gem == GemType::Empty) {
                continue;
            }
            cells.push_back(pos);
            basePoints += gemBaseScore(gem);
        }

        board_.clear(clearedMask);
        const std::int64_t points = basePoints * chain;
        score_ += points;
        result.gainedScore += points;
        result.events.emplace_back(GemsClearedEvent{std::move(cells), chain, points});
        result.events.emplace_back(ScoreChangedEvent{points, score_});

        for (const SpecialCreation& creation : creations) {
            board_.placeSpecial(creation.at, creation.gem, creation.special);
            result.events.emplace_back(SpecialCreatedEvent{
                creation.at, creation.gem, creation.special});
        }

        if (perfect) {
            const std::int64_t bonus =
                kPerfectBonusPerLevel * static_cast<std::int64_t>(levelNumber_);
            score_ += bonus;
            result.gainedScore += bonus;
            result.events.emplace_back(
                PerfectClearEvent{chain, levelNumber_, bonus, fever});
            result.events.emplace_back(ScoreChangedEvent{bonus, score_});
        }

        const CollapseResult collapsed = board_.collapseAndRefill();
        for (const GemFall& fall : collapsed.falls) {
            result.events.emplace_back(
                GemFellEvent{fall.from, fall.to, fall.gem, fall.special});
        }
        for (const GemSpawn& spawn : collapsed.spawns) {
            result.events.emplace_back(GemSpawnedEvent{spawn.at, spawn.gem});
        }

        firstWave = false;
        // A full-screen clear ends the current chain. Any further matches from
        // the refilled board start again at chain 1 instead of snowballing.
        chain = perfect ? 1 : chain + 1;
    }

    if (!board_.hasLegalMove()) {
        Rearrangement arrangement = board_.rearrangeUntilPlayable();
        result.events.emplace_back(BoardRearrangedEvent{
            std::move(arrangement.before), std::move(arrangement.after),
            std::move(arrangement.specialsBefore), std::move(arrangement.specialsAfter)});
    }

    const LevelConfig& config = levelTable()[static_cast<std::size_t>(levelNumber_ - 1)];
    if (score_ >= config.targetScore) {
        status_ = LevelStatus::Cleared;
        result.events.emplace_back(LevelClearedEvent{levelNumber_, score_, movesLeft_});
    } else if (movesLeft_ == 0) {
        status_ = LevelStatus::Failed;
        result.events.emplace_back(LevelFailedEvent{levelNumber_, score_, config.targetScore});
    }

    return result;
}

std::optional<Move> Game::hint() const {
    if (status_ != LevelStatus::Playing) {
        return std::nullopt;
    }
    return board_.findHint();
}

const Grid& Game::grid() const noexcept {
    return board_.grid();
}

const SpecialGrid& Game::specials() const noexcept {
    return board_.specials();
}

SpecialType Game::specialAt(Pos pos) const noexcept {
    return board_.specialAt(pos);
}

std::int64_t Game::score() const noexcept {
    return score_;
}

int Game::levelNumber() const noexcept {
    return levelNumber_;
}

const LevelConfig& Game::levelInfo() const noexcept {
    return levelTable()[static_cast<std::size_t>(levelNumber_ - 1)];
}

int Game::movesLeft() const noexcept {
    return movesLeft_;
}

LevelStatus Game::status() const noexcept {
    return status_;
}

bool Game::hasNextLevel() const noexcept {
    return levelNumber_ < kLevelCount;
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
        case RejectReason::LevelFinished:
            return "level finished";
    }
    return "unknown";
}

}  // namespace gem_match
