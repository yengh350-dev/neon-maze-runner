# 霓光迷宫 · Neon Maze Runner

数据结构课程设计作业二。原创回合制迷宫追逐游戏。沿三张原创地图收集能量碎片，躲避巡逻哨兵，随能量累积解锁技能。地图、角色、规则文字和显示全部由本项目设计。

## 运行

需要 macOS 或 Linux、C++17 编译器和 Make。测试另用 Python 3 标准库。

```sh
make test
./build/neon-maze --player "Aster"
```

每行可以输入多个动作。下一级会丢弃本行剩余动作，让玩家先看到新地图。 `@ ` 是玩家，`X` 是哨兵，`.` 是碎片，`#` 是墙。

| 操作 | 输入 |
| --- | --- |
| 移动、原地等待 | `W A S D`，`.` |
| 查看本局技能、排行榜 | `skills`，`scores` |
| 结束试玩 | `quit` |
| 命令行查询 | `--skills`，`--leaderboard` |
| 选择关卡或排行榜文件 | 可重复传入 `--level FILE`，使用 `--scores FILE` 指定记录位置 |

可重复的通关演示：

```sh
DEMO="$(mktemp -d)"
printf 'ddddd\nddddd\n' | ./build/neon-maze --player "Aster" --scores "$DEMO/scores.txt" \
  --level levels/practice.txt --level levels/practice.txt --quiet
./build/neon-maze --scores "$DEMO/scores.txt" --leaderboard
```

## 规则与数据结构

- 初始 3 点生命。碎片每个计 10 分和 10 XP。撞上哨兵会掉血并重置双方位置，已收集碎片保留。护盾每关抵消一次碰撞。
- 哨兵通常每两回合移动一格，按最新玩家位置自动追踪。展开四邻接隐式网格图时，循环队列从玩家出发做 BFS，每个顶点只入队一次。所有哨兵共享距离场，选更近的邻点，同距离按上、左、下、右稳定决策。
- 碎片使用池式双向链表。格编号作为节点索引，插入和删除为常数时间，绘制只遍历仍存在的碎片，计数也为常数时间。
- 榜单用向量顺序表保存，使用稳定插入排序，依次比较分数、通关数和回合数，前三项完全相同保留写入次序。正常胜负会保存，主动退出不会登记。保留前 200 条，显示前 10 条。
- 技能树用二叉树表示分支与前置关系，递归展示并统计节点、深度和叶子。采集 XP 后依次可获得距离提示、一次护盾、追踪减速和通关奖励。
- 关卡为矩形文本地图。解析时验证符号、玩家起点、哨兵与碎片可达性。单步绘制受地图大小约束，批处理可用 `--quiet`。

## 交付

- [实验报告](docs/实验报告.docx)
- [讲解视频](docs/讲解视频.mp4)
- [课程玩法与数据结构要求](https://my.feishu.cn/wiki/NPmVw42VfiVelqka9kBcdV7gnqd)
