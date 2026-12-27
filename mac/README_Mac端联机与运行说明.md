# Mac 端运行与跨平台局域网联机说明（成员 C：唐盛鑫）

## 1. 与 Windows 最终版的对齐关系

- **游戏本体网络源码双端通用**：`src/lan/`（十层双人远征）与 `coop/`（合作竞技场）中的 `Tcp.cpp`、`Link.cpp` 均已原生支持 Windows（WinSock2 / `iphlpapi`）与 macOS（POSIX `fcntl` / `poll` / `getifaddrs` / `SO_NOSIGPIPE`），且两处 `Tcp.cpp` 均已包含非阻塞连接完成前延迟设置 `TCP_NODELAY` 的 `10022` 时序修复。
- **Mac 端实机运行封装**：Mac 端基于本项目 `Run/` 目录下的同一份最终可执行程序 `EmberPathCocos.exe`（SHA-256：`8bed77b78abeea7085325584ed4313090957bcdd69dd3d0b2d5e614476dcd468`）及全部 155 个游戏文件，通过自包含 Wine 11.0 + Mesa x86 软件渲染（`opengl32.dll`、`libgallium_wgl.dll`）+ macOS CoreAudio 驱动运行。
- **为何本目录仅存放轻量化源码与脚本**：自包含 Wine 11.0 发行包（`wine.tar.xz`，约 185 MB）体积超出 Git 常规托管限制，故本工程仅纳入可复现的 macOS 启动器源码与封装脚本；完整 Mac `.app` 运行包（`余烬行者-E5-Mac-8BED77B7.zip`）作为配套跨平台交付包单独分发。

## 2. 本目录文件说明

| 文件 | 作用 |
| :--- | :--- |
| `LaunchE5.m` | macOS 原生双架构（`arm64` + `x86_64`）Cocoa 启动器源码 |
| `build_mac_launcher.sh` | 一键编译 Universal Binary `LaunchE5` 的脚本 |
| `start.sh` | 首次启动自动解压 Wine/游戏、执行 `checks.sha256` 校验并注入 7 项 `Heiti SC` 中文字体替换的启动脚本 |
| `Info.plist` | macOS 应用配置（含高分屏支持 `NSHighResolutionCapable` 与本地网络权限声明 `NSLocalNetworkUsageDescription`） |
| `Mac端双端一致性与音频核验记录.txt` | Mac 与 Windows 155 个共用文件 SHA-256 一致性校验及 Apple M4 CoreAudio 35/35 WAV（33 音效 + 2 首第十层通关配乐）实测通过记录 |

## 3. Mac 与 Windows 跨平台直连步骤

1. 一台 Mac（打开配套的 `余烬行者·E5 音效直连 8BED77B7.app`）与一台 Windows 电脑（运行 `Run/EmberPathCocos.exe`）连接**同一允许设备互访的局域网或手机热点**（避开校园网 AP 隔离）。
2. 房主进入「局域网合作」→「创建房间」，确认模式一致（默认双人远征，或双方同时切到合作竞技场），将房间顶部显示的局域网 IPv4 地址告知队友。
3. 队友进入「局域网合作」，键盘输入房主 IPv4（仅数字和英文句点，不带端口），点击「加入房间」（默认使用 `TCP 42760`，协议 `EMBER_EXPEDITION_5`）。
4. 双方选择角色并点击「准备出发」即可同步开启合作远征。
