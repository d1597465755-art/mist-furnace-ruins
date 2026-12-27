# 《余烬行者》AI 开发记录

以下记录按成员和开发主题整理。A 和 C 的公开版保留发言顺序，已省略本机路径、下载链接和网络地址。B 的记录沿用成员原提交。各阶段的测试结果见[最终构建与测试记录](../构建与测试记录.txt)。

| 成员 | 对话记录 | 对应代码与说明 |
| --- | --- | --- |
| 魏东初（A） | [职业特效、进阶攻击和结算动画](A.md) · [JSONL](A.jsonl) | [特效与动画源码导读](../魏东初_特效与动画源码导读.md) |
| 王宏铭（B） | [地图、卡面与交互开发对话](../../contributions/%E7%8E%8B%E5%AE%8F%E9%93%AD_2552667/01_%E7%A8%8B%E5%BA%8F%E6%BA%90%E7%A0%81%E4%B8%8E%E5%BC%80%E5%8F%91%E8%AF%B4%E6%98%8E/AI%E5%BC%80%E5%8F%91%E5%AF%B9%E8%AF%9D%E8%AE%B0%E5%BD%95/%E7%8E%8B%E5%AE%8F%E9%93%AD2552667_AI%E5%BC%80%E5%8F%91%E7%9C%9F%E5%AE%9E%E5%AF%B9%E8%AF%9D%E9%87%8D%E7%82%B9%E8%8A%82%E9%80%89.md) | [个人开发与 AI 使用说明](../../contributions/%E7%8E%8B%E5%AE%8F%E9%93%AD_2552667/01_%E7%A8%8B%E5%BA%8F%E6%BA%90%E7%A0%81%E4%B8%8E%E5%BC%80%E5%8F%91%E8%AF%B4%E6%98%8E/%E4%B8%AA%E4%BA%BA%E5%BC%80%E5%8F%91%E4%B8%8EAI%E4%BD%BF%E7%94%A8%E8%AF%B4%E6%98%8E.md) |
| 唐盛鑫（C） | [双人合作、联机和跨平台开发](C.md) · [JSONL](C.jsonl) | [联机模块说明](../member-c-lan.md) · [Mac 启动说明](../../mac/README_Mac端联机与运行说明.md) |

## 与最终工程的对应关系

| 对话范围 | 代码位置 |
| --- | --- |
| A · 消息 1–12 | [出牌表现](../../src/View.hpp)中的 Session::playedCard、[动作数据](../../src/Impact.hpp)、[职业特效](../../Classes/RoleEffects.hpp) |
| A · 消息 13–19 | [进阶特效](../../Classes/AdvancedEffects.hpp)、[战斗结算](../../src/Battle.cpp)中的 Battle::resolveCard、[音效映射](../../src/Sound.hpp) |
| A · 消息 20–27 | [首领过场](../../Classes/Finale.hpp)、[场景控制](../../Classes/EmberScene.cpp)中的 startFinale 和 endFinale、[过场测试](../../tests/FinalePlay.hpp) |
| B · 地图和卡面 | [路线判定](../../src/RouteMap.hpp)、[地图与手牌交互](../../src/View.hpp)、[场景绘制](../../Classes/CocosPainter.hpp)、[设计素材](../../design/) |
| C · 第 0–4 轮 | [合作竞技场](../../coop/)、[战斗适配](../../coop/integration/AdventureBattle.cpp) |
| C · 第 5–10 轮 | [房间状态](../../src/lan/Party.cpp)、[消息编解码](../../src/lan/Wire.cpp)、[战斗视图](../../src/lan/CoopSession.inl) |
| C · 第 11–17 轮 | E5 版本核对、联机助手和跨平台测试。期末运行包使用[手动直连](../../Run/00-双人直连说明.txt)，Mac 启动器见 [mac](../../mac/) |
| C · 第 20–21 轮 | [双人远征 TCP](../../src/lan/Tcp.cpp)、[合作竞技场 TCP](../../coop/src/Tcp.cpp)、[传输测试](../../tests/lan-check/) |

## 收录范围

A 收录 27 条消息，集中在特效和结算动画。B 为组员提交的重点节选。C 收录 20 轮中的 89 条消息，略去第 18、19 轮的演示检查与答辩资料整理，以及一条界面问答。早期原型、独立助手和最终工程的文件结构有差异。其余涉及 AI 生成代码的对话仍需按课程要求核对。
