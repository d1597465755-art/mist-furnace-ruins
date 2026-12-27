# 余烬行者（Ember Path） — 2026《程序设计范式》期末项目

选题三 · 联机卡组构筑冒险。选择一位旅人，沿十层分支地图构筑牌组，挑战最终首领熔炉心。支持单人冒险和双人局域网合作。

| 姓名 | 学号 | 分工 |
|---|---|---|
| 魏东初 | 2552116 | A：战斗核心、无尽规则 |
| 王宏铭 | 2552667 | B：地图、卡面、界面交互、场景及 Cocos 整合 |
| 唐盛鑫 | 2551374 | C：双人联机、网络与合作竞技场 |

## Windows 快速试玩

[下载完整项目 ZIP](https://github.com/d1597465755-art/mist-furnace-ruins/archive/refs/heads/main.zip) · [试玩与验收指南](docs/试玩与验收指南.md) · [项目设计与验收说明](docs/项目设计与验收说明.md) · [三人 AI 开发记录](docs/ai-records/README.md)

1. 将 ZIP 完整解压到可写目录，例如 `D:\EmberPath`。打开解压后的项目文件夹，双击 **`Run\EmberPathCocos.exe`**。Windows 10/11 可直接试玩，无需安装 Python 或 Visual Studio。请把程序、DLL 和 `Resources` 留在一起。
2. 主菜单点「开始对决」，选「铸盾人」或「雾药师」，点「确认，进入冒险」。在地图上点第一层的「雾林入口」。
3. 把「攻击」拖到一只裂岭兽身上，或先点牌再点敌人。点「防御」获得护盾。按 **空格**结束回合，按 **L** 查看战斗日志，按 **H** 查看规则。
4. 击败两只敌人后选一张奖励牌。下一层可选「狩猎小径」继续战斗，或走「旅人古道」触发事件。

**双人合作**在两台电脑上打开同一版本，主菜单点「局域网合作」。房主点「创建房间」，队员输入房主的局域网 IPv4 地址并加入。双方选好角色后点「准备出发」，房主选择「雾林入口」。详见[双人直连说明](Run/00-双人直连说明.txt)。

## 查阅源码与材料

| 查看内容 | 入口 |
|---|---|
| 战斗和卡牌结算 | [Battle.cpp](src/Battle.cpp) · [Game.hpp](src/Game.hpp) |
| 界面、地图和特效 | [View.hpp](src/View.hpp) · [RouteMap.hpp](src/RouteMap.hpp) · [EmberScene.cpp](Classes/EmberScene.cpp) |
| 房间、回合与同步 | [Party.cpp](src/lan/Party.cpp) · [Link.cpp](src/lan/Link.cpp) · [联机说明](docs/member-c-lan.md) |
| 分工、C++ 特性、规则与测试 | [项目设计与验收说明](docs/项目设计与验收说明.md) · [测试记录](docs/构建与测试记录.txt) · [提交历史](https://github.com/d1597465755-art/mist-furnace-ruins/commits/main/) |
| AI 辅助开发 | [三人对话节选与源码对应表](docs/ai-records/README.md) |

## 从源码构建

环境：Windows、Python 3、Visual Studio（C++桌面开发、MSVC x86 工具链、CMake/Ninja），Cocos2d-x 3.17.2 与 v3-deps-158 已在 third_party/。建议工程保存于简短英文路径。

运行 build_windows.cmd 或 python scripts/build_windows.py。脚本配置、编译 Release、复制资源及运行依赖并执行 CTest。产物位于 build-msvc/bin/EmberPathCocos/，保留同目录资源和DLL。第三方库许可及构建补丁见 THIRD_PARTY_NOTICES.txt 与 third_party_sources.json。

本次整合从源码构建成功，13/13 项完整测试通过；另有 2/2 项 TCP 回环测试通过，源码构建程序 35 个 WAV 加载与一次播放检测通过。原最终运行版仍使用团队命名的 EXE，未替换为重新编译的二进制；二者哈希记录在 verification.json，源码中的连接修复与音频解码实现均已包含。团队已确认最终运行版通过双机局域网实测，两名玩家完成建房、加入、准备和一场合作战斗。详细测试及曾出现的动画自动检查限制见[构建与测试记录](docs/构建与测试记录.txt)。

## 项目目录

| 目录 | 内容 |
|---|---|
| src/ | 战斗、冒险、路线、状态与交互 |
| Classes/ | Cocos 窗口、输入、绘制、声音与效果 |
| src/lan/、coop/ | 双人远征、合作竞技场及通信 |
| third_party/ | 独立第三方引擎、依赖及许可证 |
| Resources/ | 构建所需资源 |
| Run/ | 最终可执行程序、运行资源与依赖 |
| tests/ | 战斗、界面、冒险、无尽和联机等测试 |
| design/ | 可编辑卡面、地图及背景素材 |
| mac/ | Mac 端通用启动器源码、封装启动脚本、跨平台直连说明及音频/一致性核验记录 |
| docs/ | 项目设计文档、实际测试记录、AI 辅助模块说明、历史说明 |

## 团队提交

团队仓库：https://github.com/d1597465755-art/mist-furnace-ruins

三位成员的分工及文件位置见[项目文档第 2 节](docs/项目设计与验收说明.md)。唐盛鑫的联机提交使用 Git 作者名 30currrrry-cmd，见[联机模块提交](https://github.com/d1597465755-art/mist-furnace-ruins/commit/4ea0df6622e24770818655b1bec8190b9f835b42)。

AI 辅助开发涉及的文件和功能见[项目设计与验收说明](docs/项目设计与验收说明.md)及[特效与动画源码导读](docs/魏东初_特效与动画源码导读.md)。三人的[公开对话节选和模块对应关系](docs/ai-records/README.md)可在仓库直接查阅。Mac 端跨平台直连与运行方式详见[Mac 端说明](mac/README_Mac端联机与运行说明.md)。
