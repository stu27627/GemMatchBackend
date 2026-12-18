# 宝石迷阵后端

## 打开和运行

用 Visual Studio 2022 打开 `GemMatchBackend.sln`。解决方案已经只配置了
`Release | x64`，启动项目是 `gem_match_cli`，按 **F5** 会编译并运行命令行演示。

```text
swap 2 8 3 8    交换两个相邻宝石（行列从 1 开始）
hint            显示一步合法交换
new 42          用固定随机种子重开
new             用随机种子重开
help
quit
```

棋盘符号：`R=红 O=橙 Y=黄 G=绿 B=蓝 P=紫`。

## 运行测试

在解决方案资源管理器里把 `gem_match_tests` 设为启动项目，按 `Ctrl+F5` 即可看到
9 组测试结果；也可以直接运行编译出的 `bin\Release\gem_match_tests.exe`。
`gem_match_cli` 不需要手动改回启动项目，重新打开解决方案后默认还是它。

## 当前功能

- 8×8 棋盘、6 种颜色，固定种子可复现；初始无三连且保证有解。
- 只交换上下左右相邻宝石；只认横向或纵向至少三连，L 型不误消。
- BFS 找同色连通块；支持交叉、消除、下落、补子、自动连锁。
- 每颗宝石 10 分，一轮第 n 次连锁再乘 n；无步可走自动重排。
- 每次成功交换会返回按顺序排列的事件，供以后前端接入动画。

暂不包含：GUI、倒计时、关卡、道具、特殊宝石、排行榜、数据库和联机。

## 文件分工

- `include\gem_match\types.hpp`：宝石类型、棋盘数组、坐标。
- `include\gem_match\board.hpp`、`src\board.cpp`：棋盘规则。
- `include\gem_match\game.hpp`、`src\game.cpp`：回合、计分、事件流。
- `src\main.cpp`：命令行演示。
- `tests\test_main.cpp`：自动测试。
- `gem_match_core.vcxproj`：规则层静态库。
- `gem_match_cli.vcxproj`：命令行程序。
- `gem_match_tests.vcxproj`：测试程序。
