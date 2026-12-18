#include "gem_match/game.hpp"

#include <chrono>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <variant>

namespace {

using namespace gem_match;

template <typename... Ts>
struct Overloaded : Ts... {
    using Ts::operator()...;
};

template <typename... Ts>
Overloaded(Ts...) -> Overloaded<Ts...>;

std::uint32_t makeRandomSeed() {
    std::random_device device;
    const std::uint64_t high = static_cast<std::uint64_t>(device());
    const std::uint64_t low = static_cast<std::uint64_t>(device());
    const auto clock = static_cast<std::uint64_t>(
        std::chrono::high_resolution_clock::now().time_since_epoch().count());
    return static_cast<std::uint32_t>((high << 32) ^ low ^ clock);
}

std::optional<std::uint32_t> parseSeed(const std::string& text) {
    try {
        std::size_t used = 0;
        const unsigned long long value = std::stoull(text, &used, 10);
        if (used != text.size() || value > std::numeric_limits<std::uint32_t>::max()) {
            return std::nullopt;
        }
        return static_cast<std::uint32_t>(value);
    } catch (...) {
        return std::nullopt;
    }
}

std::string formatPos(Pos pos) {
    return "(" + std::to_string(pos.row + 1) + "," + std::to_string(pos.col + 1) + ")";
}

void printHelp() {
    std::cout << "Commands:\n"
              << "  swap r1 c1 r2 c2  swap two adjacent gems (1-based coordinates)\n"
              << "  hint              show one legal swap\n"
              << "  new [seed]        start a new game with a deterministic seed\n"
              << "  help              show this help\n"
              << "  quit              exit\n";
}

void printBoard(const Game& game) {
    const Grid& grid = game.grid();
    std::cout << "\n    ";
    for (int col = 0; col < kBoardSize; ++col) {
        std::cout << (col + 1) << ' ';
    }
    std::cout << "\n";
    for (int row = 0; row < kBoardSize; ++row) {
        std::cout << (row + 1) << "   ";
        for (int col = 0; col < kBoardSize; ++col) {
            std::cout << gemSymbol(grid[row][col]) << ' ';
        }
        std::cout << "\n";
    }
    std::cout << "Score: " << game.score() << "\n"
              << "R=Red O=Orange Y=Yellow G=Green B=Blue P=Purple\n";
}

void printEvent(const GameEvent& event) {
    std::visit(
        Overloaded{
            [](const SwappedEvent& e) {
                std::cout << "  swap " << formatPos(e.from) << " <-> " << formatPos(e.to)
                          << "\n";
            },
            [](const SwapRevertedEvent& e) {
                std::cout << "  swap reverted: " << formatPos(e.from) << " <-> "
                          << formatPos(e.to) << "\n";
            },
            [](const GemsClearedEvent& e) {
                std::cout << "  chain " << e.chain << ": cleared " << e.cells.size()
                          << " gems";
                for (const Pos pos : e.cells) {
                    std::cout << ' ' << formatPos(pos);
                }
                std::cout << " (+" << e.points << ")\n";
            },
            [](const GemFellEvent& e) {
                std::cout << "  fall " << formatPos(e.from) << " -> " << formatPos(e.to)
                          << " [" << gemSymbol(e.gem) << "]\n";
            },
            [](const GemSpawnedEvent& e) {
                std::cout << "  spawn " << formatPos(e.at) << " [" << gemSymbol(e.gem)
                          << "]\n";
            },
            [](const ScoreChangedEvent& e) {
                std::cout << "  score +" << e.gained << " (total " << e.total << ")\n";
            },
            [](const BoardRearrangedEvent&) {
                std::cout << "  no legal move left: board rearranged\n";
            }},
        event);
}

}  // namespace

int main(int argc, char** argv) {
    std::uint32_t initialSeed = 0;
    if (argc > 1) {
        const std::optional<std::uint32_t> parsed = parseSeed(argv[1]);
        if (!parsed || argc > 2) {
            std::cerr << "Usage: gem_match_cli [seed]\n";
            return 2;
        }
        initialSeed = *parsed;
    } else {
        initialSeed = makeRandomSeed();
    }

    Game game(initialSeed);
    std::cout << "Gem Match backend CLI. seed=" << initialSeed << "\n"
              << "Type 'help' for commands.\n";
    printBoard(game);

    std::string line;
    while (true) {
        std::cout << "\n> " << std::flush;
        if (!std::getline(std::cin, line)) {
            break;
        }

        std::istringstream input(line);
        std::string command;
        if (!(input >> command)) {
            continue;
        }

        if (command == "quit" || command == "exit") {
            break;
        }
        if (command == "help") {
            printHelp();
            continue;
        }
        if (command == "hint") {
            const std::optional<Move> hint = game.hint();
            if (hint) {
                std::cout << "Hint: swap " << formatPos(hint->from) << " <-> "
                          << formatPos(hint->to) << "\n";
            } else {
                std::cout << "No legal move.\n";
            }
            continue;
        }
        if (command == "new") {
            std::string seedText;
            std::uint32_t nextSeed = 0;
            if (input >> seedText) {
                const std::optional<std::uint32_t> parsed = parseSeed(seedText);
                if (!parsed) {
                    std::cout << "Invalid seed. Usage: new [seed]\n";
                    continue;
                }
                nextSeed = *parsed;
            } else {
                nextSeed = makeRandomSeed();
            }
            game.reset(nextSeed);
            std::cout << "New game. seed=" << nextSeed << "\n";
            printBoard(game);
            continue;
        }
        if (command == "swap") {
            int r1 = 0;
            int c1 = 0;
            int r2 = 0;
            int c2 = 0;
            if (!(input >> r1 >> c1 >> r2 >> c2)) {
                std::cout << "Usage: swap r1 c1 r2 c2  (coordinates are 1-based)\n";
                continue;
            }

            const TurnResult result =
                game.trySwap({r1 - 1, c1 - 1}, {r2 - 1, c2 - 1});
            for (const GameEvent& event : result.events) {
                printEvent(event);
            }
            if (result.accepted) {
                std::cout << "Accepted: +" << result.gainedScore << " points.\n";
            } else {
                std::cout << "Rejected: " << rejectReasonName(result.reason) << ".\n";
            }
            printBoard(game);
            continue;
        }

        std::cout << "Unknown command. Type 'help' for commands.\n";
    }

    return 0;
}
