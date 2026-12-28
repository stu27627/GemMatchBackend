"""Windows 下先编译 engine/rebuild.cmd，再运行 python tests/campaign.py。"""
import json
from pathlib import Path
import subprocess as sp

EXE = Path(__file__).resolve().parents[1] / "bin" / "campaign.exe"
# 各关目标、步数，以及开局自带的特殊宝石编号
LEVELS = [(300, 12, []), (700, 15, [1, 2]), (900, 16, [3, 3]),
          (5500, 18, [3, 4]), (5600, 20, [4, 4])]


def query(history, expected_code=0):
    result = sp.run([str(EXE), *map(str, history)], capture_output=True, timeout=10,
                    creationflags=sp.CREATE_NO_WINDOW | sp.BELOW_NORMAL_PRIORITY_CLASS)
    assert result.returncode == expected_code, (history, result.returncode, result.stderr)
    if expected_code == 0:
        return json.loads(result.stdout)


def check_turn(before, after):
    assert after["accepted"] and after["rounds"]
    assert after["steps"] == before["steps"] - 1
    board = before["board"].copy()
    a, b = before["hint"]
    board[a], board[b] = board[b], board[a]
    score = before["score"]
    expected_chain = 1
    for wave in after["rounds"]:
        cells = set(wave["clear"])
        assert len(cells) == len(wave["clear"]) and cells <= set(range(64))
        assert set(wave["created"]) <= cells
        assert set(wave["triggered"]) == {i for i in cells if board[i] >= 6}
        assert wave["chain"] == expected_chain
        assert wave["points"] == 10 * len(cells) * expected_chain
        assert wave["fever"] == (expected_chain >= after["fever_chain"])
        assert not wave["fever"] or len(cells) == 64
        assert wave["bonus"] == (1000 * after["level"] if len(cells) == 64 else 0)
        score += wave["points"] + wave["bonus"]
        board = wave["after"]
        assert len(board) == 64 and all(0 <= gem < 30 for gem in board)
        expected_chain = 1 if wave["bonus"] else expected_chain + 1
    assert board == after["board"] or after["shuffled"]
    assert score == after["score"]


def check_level_select():
    for index, (goal, steps, specials) in enumerate(LEVELS, 1):
        path = [4, "level", index]
        start = query(path)
        assert start["level_options"][index - 1] == dict(level=index, goal=goal, steps=steps)
        assert (start["level"], start["goal"], start["steps"]) == (index, goal, steps)
        assert start["state"] == start["score"] == 0 and not start["rounds"]
        assert sorted(g // 6 for g in start["board"] if g >= 6) == specials
        check_turn(start, query(path + start["hint"]))
        assert query(path) == start
    for bad in ([], [0], [-1], [6], ["4x"], [4, "level", 2]):
        query([4, "level", *bad], expected_code=2)
    print("PASS direct selection, moves, retry and invalid levels")


def play(seed, failure_level=None):
    history = [seed]
    seen = set()
    for level, (goal, steps, specials) in enumerate(LEVELS, 1):
        prefix = history.copy()
        start = game = query(history)
        assert game == query([seed, "level", level])
        assert game["protocol"] == 2 and game["levels"] == len(LEVELS)
        assert game["level"] == level and game["state"] == game["score"] == 0
        assert (game["goal"], game["steps"]) == (goal, steps)
        assert game["values"] == [10] * 6 and game["fever_chain"] == 5
        assert sorted(gem // 6 for gem in game["board"] if gem >= 6) == specials
        assert not game["rounds"] and not game["accepted"]
        while game["state"] == 0:
            assert game["steps"] > 0 and len(game["hint"]) == 2
            history.extend(game["hint"])
            previous, game = game, query(history)
            check_turn(previous, game)
            for wave in game["rounds"]:
                seen.update(k for k in ("created", "triggered", "bonus", "fever") if wave[k])
        assert not game["hint"]
        print(f"seed={seed} level={level} score={game['score']}/{goal} steps={game['steps']}")
        if level == failure_level:
            assert game["state"] == 2 and game["steps"] == 0 and game["score"] < goal
            query(history + ["next"], expected_code=3)
            assert query(prefix) == start  # 重试时丢弃本关操作，保留前几关
            return
        assert game["state"] == 1 and game["score"] >= goal
        assert game["has_next"] == (level < len(LEVELS))
        history.append("next")
    query(history, expected_code=3)  # 第五关之后不能再前进
    assert seen == {"created", "triggered", "bonus", "fever"}


if __name__ == "__main__":
    if not __debug__ or not EXE.is_file():
        raise SystemExit("请先运行 engine/rebuild.cmd，并使用未开启 -O 的 Python。")
    assert query([4, 1, 2]) == query([4])  # 相邻但未消除
    assert query([4, 0, 63]) == query([4])  # 非相邻
    query([4, "next"], expected_code=3)
    check_level_select()
    play(4)
    play(1, failure_level=3)
    print("PASS")
