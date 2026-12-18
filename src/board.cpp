#include "gem_match/board.hpp"

#include <algorithm>
#include <cstdlib>
#include <queue>
#include <stdexcept>
#include <utility>
#include <vector>

namespace gem_match {
namespace {

constexpr int kDr[4] = {-1, 1, 0, 0};
constexpr int kDc[4] = {0, 0, -1, 1};

std::bitset<kCellCount> matchMaskOf(const Grid& grid) {
    std::bitset<kCellCount> matched;
    std::array<std::array<bool, kBoardSize>, kBoardSize> visited{};

    for (int startRow = 0; startRow < kBoardSize; ++startRow) {
        for (int startCol = 0; startCol < kBoardSize; ++startCol) {
            const GemType color = grid[startRow][startCol];
            if (color == GemType::Empty || visited[startRow][startCol]) {
                continue;
            }

            // BFS over the four-neighbour graph finds one same-color connected component.
            std::queue<Pos> pending;
            std::vector<Pos> component;
            pending.push({startRow, startCol});
            visited[startRow][startCol] = true;

            while (!pending.empty()) {
                const Pos current = pending.front();
                pending.pop();
                component.push_back(current);

                for (int direction = 0; direction < 4; ++direction) {
                    const int nextRow = current.row + kDr[direction];
                    const int nextCol = current.col + kDc[direction];
                    if (nextRow < 0 || nextRow >= kBoardSize || nextCol < 0 ||
                        nextCol >= kBoardSize) {
                        continue;
                    }
                    if (visited[nextRow][nextCol] || grid[nextRow][nextCol] != color) {
                        continue;
                    }
                    visited[nextRow][nextCol] = true;
                    pending.push({nextRow, nextCol});
                }
            }

            // A gem is clearable only when it itself belongs to a straight run of 3+.
            // An L-shaped appendage with no qualifying line is therefore left alone.
            for (const Pos pos : component) {
                int horizontal = 1;
                for (int col = pos.col - 1;
                     col >= 0 && grid[pos.row][col] == color;
                     --col) {
                    ++horizontal;
                }
                for (int col = pos.col + 1;
                     col < kBoardSize && grid[pos.row][col] == color;
                     ++col) {
                    ++horizontal;
                }

                int vertical = 1;
                for (int row = pos.row - 1;
                     row >= 0 && grid[row][pos.col] == color;
                     --row) {
                    ++vertical;
                }
                for (int row = pos.row + 1;
                     row < kBoardSize && grid[row][pos.col] == color;
                     ++row) {
                    ++vertical;
                }

                if (horizontal >= 3 || vertical >= 3) {
                    matched.set(cellIndex(pos));
                }
            }
        }
    }

    return matched;
}

bool makesThreeInRow(const Grid& grid, GemType gem, int row, int col) noexcept {
    if (col >= 2 && grid[row][col - 1] == gem && grid[row][col - 2] == gem) {
        return true;
    }
    if (row >= 2 && grid[row - 1][col] == gem && grid[row - 2][col] == gem) {
        return true;
    }
    return false;
}

}  // namespace

Board::Board(std::uint32_t seed) : rng_(seed) {
    generatePlayableBoard();
}

Board::Board(const Grid& initial, std::uint32_t seed) : grid_(initial), rng_(seed) {}

void Board::reset(std::uint32_t seed) {
    rng_.seed(seed);
    generatePlayableBoard();
}

const Grid& Board::grid() const noexcept {
    return grid_;
}

GemType Board::gemAt(Pos pos) const noexcept {
    if (!inBounds(pos)) {
        return GemType::Empty;
    }
    return grid_[pos.row][pos.col];
}

bool Board::inBounds(Pos pos) const noexcept {
    return pos.row >= 0 && pos.row < kBoardSize && pos.col >= 0 &&
           pos.col < kBoardSize;
}

bool Board::areAdjacent(Pos a, Pos b) const noexcept {
    if (!inBounds(a) || !inBounds(b) || a == b) {
        return false;
    }
    return std::abs(a.row - b.row) + std::abs(a.col - b.col) == 1;
}

void Board::swapCells(Pos a, Pos b) noexcept {
    std::swap(grid_[a.row][a.col], grid_[b.row][b.col]);
}

std::bitset<kCellCount> Board::findMatches() const {
    return matchMaskOf(grid_);
}

int Board::clear(const std::bitset<kCellCount>& cells) noexcept {
    int cleared = 0;
    for (int index = 0; index < kCellCount; ++index) {
        if (!cells.test(static_cast<std::size_t>(index))) {
            continue;
        }
        GemType& cell = grid_[index / kBoardSize][index % kBoardSize];
        if (cell != GemType::Empty) {
            cell = GemType::Empty;
            ++cleared;
        }
    }
    return cleared;
}

CollapseResult Board::collapseAndRefill() {
    CollapseResult result;

    for (int col = 0; col < kBoardSize; ++col) {
        int writeRow = kBoardSize - 1;
        for (int row = kBoardSize - 1; row >= 0; --row) {
            const GemType gem = grid_[row][col];
            if (gem == GemType::Empty) {
                continue;
            }
            if (writeRow != row) {
                grid_[writeRow][col] = gem;
                grid_[row][col] = GemType::Empty;
                result.falls.push_back({{row, col}, {writeRow, col}, gem});
            }
            --writeRow;
        }

        for (int row = 0; row <= writeRow; ++row) {
            const GemType gem = randomGem();
            grid_[row][col] = gem;
            result.spawns.push_back({{row, col}, gem});
        }
    }

    return result;
}

std::optional<Move> Board::findHint() const {
    for (int row = 0; row < kBoardSize; ++row) {
        for (int col = 0; col < kBoardSize; ++col) {
            if (grid_[row][col] == GemType::Empty) {
                continue;
            }

            if (col + 1 < kBoardSize && grid_[row][col + 1] != GemType::Empty) {
                Grid candidate = grid_;
                std::swap(candidate[row][col], candidate[row][col + 1]);
                if (matchMaskOf(candidate).any()) {
                    return Move{{row, col}, {row, col + 1}};
                }
            }

            if (row + 1 < kBoardSize && grid_[row + 1][col] != GemType::Empty) {
                Grid candidate = grid_;
                std::swap(candidate[row][col], candidate[row + 1][col]);
                if (matchMaskOf(candidate).any()) {
                    return Move{{row, col}, {row + 1, col}};
                }
            }
        }
    }
    return std::nullopt;
}

bool Board::hasLegalMove() const {
    return findHint().has_value();
}

Rearrangement Board::rearrangeUntilPlayable() {
    Rearrangement result{grid_, grid_};
    if (tryShuffleExisting()) {
        result.after = grid_;
        return result;
    }

    generatePlayableBoard();
    result.after = grid_;
    return result;
}

GemType Board::randomGem() {
    std::uniform_int_distribution<int> distribution(0, kGemTypeCount - 1);
    return static_cast<GemType>(distribution(rng_));
}

void Board::fillWithoutMatches() {
    for (auto& row : grid_) {
        row.fill(GemType::Empty);
    }

    for (int row = 0; row < kBoardSize; ++row) {
        for (int col = 0; col < kBoardSize; ++col) {
            bool placed = false;
            for (int attempt = 0; attempt < 32; ++attempt) {
                const GemType candidate = randomGem();
                if (!makesThreeInRow(grid_, candidate, row, col)) {
                    grid_[row][col] = candidate;
                    placed = true;
                    break;
                }
            }

            // At most two color choices are forbidden here, so this always succeeds
            // with six colors even if the bounded random attempts all collided.
            if (!placed) {
                for (int type = 0; type < kGemTypeCount; ++type) {
                    const GemType candidate = static_cast<GemType>(type);
                    if (!makesThreeInRow(grid_, candidate, row, col)) {
                        grid_[row][col] = candidate;
                        placed = true;
                        break;
                    }
                }
            }

            if (!placed) {
                throw std::logic_error("Unable to place a gem without making a match");
            }
        }
    }
}

void Board::generatePlayableBoard() {
    constexpr int kMaxGenerationAttempts = 1000;
    for (int attempt = 0; attempt < kMaxGenerationAttempts; ++attempt) {
        fillWithoutMatches();
        if (findHint().has_value()) {
            return;
        }
    }
    throw std::runtime_error("Unable to generate a playable board");
}

bool Board::tryShuffleExisting() {
    const Grid original = grid_;
    std::vector<GemType> gems;
    gems.reserve(kCellCount);
    for (const auto& row : grid_) {
        for (const GemType gem : row) {
            if (gem == GemType::Empty) {
                return false;
            }
            gems.push_back(gem);
        }
    }

    constexpr int kMaxShuffleAttempts = 500;
    for (int attempt = 0; attempt < kMaxShuffleAttempts; ++attempt) {
        std::shuffle(gems.begin(), gems.end(), rng_);
        std::size_t index = 0;
        for (auto& row : grid_) {
            for (GemType& gem : row) {
                gem = gems[index++];
            }
        }
        if (matchMaskOf(grid_).none() && findHint().has_value()) {
            return true;
        }
    }

    grid_ = original;
    return false;
}

}  // namespace gem_match
