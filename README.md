# 宝石迷阵后端 · GemMatchBackend

C++17 三消游戏规则层，带五关战役、特殊宝石、连消 FEVER 和全屏 PERFECT 清场。
不依赖 GUI；前端通过 `GameEvent` 事件流即可播放交换、爆炸、消屏和过关动画。

## 打开和运行

用 Visual Studio 2022 打开 `GemMatchBackend.sln`，解决方案配置为 `Release | x64`，
启动项目是 `gem_match_cli`，按 **F5** 编译并运行。

```text
swap r1 c1 r2 c2    交换两个相邻宝石（行列从 1 开始）
hint                推荐一步，优先推荐能全屏清场的特殊组合
next                本关达标后进入下一关
level N             直接选择第 N 关（1～5），不用从第一关重打
retry               重开当前关（同一随机种子）
new [seed]          从第 1 关开始新的五关战役
help
quit
```

棋盘符号：`R=红 O=橙 Y=黄 G=绿 B=蓝 P=紫`。
特殊标记：`R-` 横向清屏、`R|` 纵向清屏、`R*` 炸弹、`**` 彩虹宝石。

## 五个关卡

- 第 1 关 **First Spark**：目标 300 分，12 步，认识普通三消。
- 第 2 关 **Line Storm**：目标 700 分，15 步，开局送横向、纵向火箭各一颗。
- 第 3 关 **Blast Carnival**：目标 900 分，16 步，开局送两颗炸弹。
- 第 4 关 **Rainbow Rush**：目标 5500 分，18 步，开局彩虹+炸弹相邻；
  按 `hint` 会直接推荐全屏组合，第一发就能炸出 PERFECT，继续连消还能触发 FEVER。
- 第 5 关 **Perfect Finale**：目标 5600 分，20 步，开局两颗彩虹相邻；
  一次交换全屏清空，PERFECT 终结。

每关有步数上限；达标就过关，步数用完还没达标则失败，可以 `retry`。
过关后调用 `nextLevel()`，打穿五关后 `nextLevel()` 返回 `false`。
想直接体验彩虹关，输入 `level 4` 或 `level 5` 即可跳到对应关卡。

## 特殊宝石

- 横向四连 → `RowBlaster`（`X-`，清除整行）。
- 纵向四连 → `ColumnBlaster`（`X|`，清除整列）。
- 横竖同时三连（T/L 交叉）→ `Bomb`（`X*`，清除 3×3）。
- 同色五连 → `ColorBomb` 彩虹宝石（`**`）。
- 彩虹 + 普通宝石：清除全场与该普通宝石同色的全部宝石。
- 两颗火箭 / 火箭+炸弹：都要触发；炸弹+炸弹炸 5×5；火箭+炸弹清3行+3列。
- **彩虹 + 任意特殊宝石：全屏清空，触发 PERFECT。**
- 单回合消到第 5 轮（连消中仍有匹配）会触发 **FEVER**，强制全屏再清，
  同样判定 PERFECT。**任何一次全屏清除后，连消计数都重置为 1**，
  补满的新棋盘若还能消，就从新一轮重新累计。

计分：每颗被消除宝石基础 10 分，本轮第 n 次消除再乘 n；
全屏 PERFECT 额外加 `1000 × 当前关卡数`。触发特殊宝石会继续引爆被波及的
其他特殊宝石，形成自动连锁。

## 代码结构

- `include/gem_match/types.hpp`：宝石、特殊类型、棋盘数组、坐标。
- `include/gem_match/board.hpp` / `src/board.cpp`：棋盘、BFS 匹配、提示、下落、重排。
- `include/gem_match/game.hpp` / `src/game.cpp`：五关、特殊组合、全屏效果、事件流、计分。
- `src/main.cpp`：命令行演示。
- `tests/test_main.cpp`：12 组自动测试，覆盖特殊宝石创建/触发/组合、
  五关自动战役、FEVER、PERFECT、失败重试和计分一致性。

对外读取关卡和特殊宝石：

```cpp
gem_match::Game game(seed);
game.levelNumber();  game.levelInfo();  game.movesLeft();
game.status();       game.score();      game.specialAt(pos);
gem_match::TurnResult result = game.trySwap(a, b);
game.startLevel(4);  game.nextLevel();  game.restartLevel();
```

新增事件：`SpecialCreatedEvent`、`SpecialTriggeredEvent`、`PerfectClearEvent`
（`bonus`、`fever` 字段）、`LevelClearedEvent`、`LevelFailedEvent`；
`GemFellEvent` 和 `BoardRearrangedEvent` 也带上了特殊宝石信息。

## 运行测试

把 `gem_match_tests` 设为启动项目后 `Ctrl+F5`，或运行
`bin\Release\gem_match_tests.exe`。当前 **13/13 组测试通过**。
