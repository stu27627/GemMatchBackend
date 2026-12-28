// Godot 只保存种子和成功的操作。这里重放输入并把最后一步的事件按轮次交给动画层。
#include "gem_match/game.hpp"
#include <charconv>
#include <cstring>
#include <iostream>
#include <utility>
using namespace gem_match;

static int number(const char* str) {
    int value = -1;
    const auto end = str + std::strlen(str);
    auto result = std::from_chars(str, end, value);
    return result.ec == std::errc{} && result.ptr == end ? value : -1;
}

static Pos pos(int id) { return {id / kBoardSize, id % kBoardSize}; }

// 低位保留原色。普通、横、竖、炸弹、彩虹各占一组六种贴图。
struct Picture {
    Grid colors;
    SpecialGrid specials;

    void put(Pos p, GemType color, SpecialType kind = SpecialType::None) {
        colors[p.row][p.col] = color;
        specials[p.row][p.col] = kind;
    }

    void write() const {
        std::cout << '[';
        for (int i = 0; i < kCellCount; ++i) {
            auto p = pos(i);
            if (i) std::cout << ',';
            std::cout << int(colors[p.row][p.col]) + kGemTypeCount * int(specials[p.row][p.col]);
        }
        std::cout << ']';
    }
};

static void cells(const std::vector<Pos>& list) {
    std::cout << '[';
    for (size_t i = 0; i < list.size(); ++i) {
        if (i) std::cout << ',';
        std::cout << cellIndex(list[i]);
    }
    std::cout << ']';
}

static void writeRounds(const TurnResult& turn, Picture picture) {
    std::vector<Pos> triggers, created;
    const GemsClearedEvent* wave = nullptr;
    std::int64_t bonus = 0;
    bool fever = false, shuffled = false;
    auto finish = [&]() {
        std::cout << ",\"created\":";
        cells(created);
        std::cout << ",\"bonus\":" << bonus << ",\"fever\":" << fever << ",\"after\":";
        picture.write();
        std::cout << '}';
        created.clear();
        bonus = 0;
        fever = false;
    };
    std::cout << ",\"rounds\":[";
    for (const auto& event : turn.events) {
        if (auto s = std::get_if<SwappedEvent>(&event)) {
            std::swap(picture.colors[s->from.row][s->from.col], picture.colors[s->to.row][s->to.col]);
            std::swap(picture.specials[s->from.row][s->from.col], picture.specials[s->to.row][s->to.col]);
        } else if (auto t = std::get_if<SpecialTriggeredEvent>(&event)) {
            // 触发事件在所属轮的消除事件之前到达。
            triggers.push_back(t->at);
        } else if (auto c = std::get_if<GemsClearedEvent>(&event)) {
            if (wave) { finish(); std::cout << ','; }
            wave = c;
            std::cout << "{\"chain\":" << c->chain << ",\"points\":" << c->points << ",\"clear\":";
            cells(c->cells);
            std::cout << ",\"triggered\":";
            cells(triggers);
            triggers.clear();
            for (auto p : c->cells) picture.put(p, GemType::Empty);
        } else if (auto made = std::get_if<SpecialCreatedEvent>(&event)) {
            picture.put(made->at, made->gem, made->special);
            created.push_back(made->at);
        } else if (auto full = std::get_if<PerfectClearEvent>(&event)) {
            bonus = full->bonus;
            fever = full->fever;
        } else if (auto fall = std::get_if<GemFellEvent>(&event)) {
            picture.put(fall->to, fall->gem, fall->special);
        } else if (auto spawn = std::get_if<GemSpawnedEvent>(&event)) {
            picture.put(spawn->at, spawn->gem);
        } else if (std::holds_alternative<BoardRearrangedEvent>(event)) {
            shuffled = true;
        }
    }
    if (wave) finish();
    std::cout << "],\"shuffled\":" << shuffled;
}

int main(int argc, char* argv[]) {
    if (argc < 2 || number(argv[1]) < 0) return 2;
    Game game(number(argv[1]));
    Picture before{game.grid(), game.specials()};
    TurnResult last;
    int i = 2;
    // 选关只允许出现在记录开头。后续交换、过关仍由原来的战役规则处理。
    if (i < argc && std::strcmp(argv[i], "level") == 0) {
        if (++i >= argc || !game.startLevel(number(argv[i]))) return 2;
        ++i;
    }
    while (i < argc) {
        if (std::strcmp(argv[i], "next") == 0) {
            if (!game.nextLevel()) return 3;
            last = {};
            ++i;
        } else {
            if (i + 1 >= argc) return 2;
            int a = number(argv[i]), b = number(argv[i + 1]);
            if (a < 0 || a >= kCellCount || b < 0 || b >= kCellCount) return 2;
            before = {game.grid(), game.specials()};
            last = game.trySwap(pos(a), pos(b));
            i += 2;
            if (i < argc && !last.accepted) return 3;
        }
    }
    auto hint = game.hint();
    const auto& level = game.levelInfo();
    std::cout << std::boolalpha << "{\"protocol\":2,\"board\":";
    Picture{game.grid(), game.specials()}.write();
    std::cout << ",\"score\":" << game.score() << ",\"accepted\":" << last.accepted
              << ",\"level\":" << level.number << ",\"levels\":" << kLevelCount
              << ",\"goal\":" << level.targetScore << ",\"steps\":" << game.movesLeft()
              << ",\"state\":" << int(game.status()) << ",\"has_next\":" << game.hasNextLevel()
              << ",\"fever_chain\":" << kFeverChain << ",\"values\":[";
    for (int i = 0; i < kGemTypeCount; ++i) {
        if (i) std::cout << ',';
        std::cout << gemBaseScore(static_cast<GemType>(i));
    }
    std::cout << "],\"level_options\":[";
    for (const auto& config : allLevelConfigs()) {
        if (config.number != 1) std::cout << ',';
        std::cout << "{\"level\":" << config.number << ",\"goal\":" << config.targetScore
                  << ",\"steps\":" << config.moves << '}';
    }
    std::cout << "],\"hint\":[";
    if (hint) std::cout << cellIndex(hint->from) << ',' << cellIndex(hint->to);
    std::cout << ']';
    writeRounds(last, before);
    std::cout << "}\n";
}
