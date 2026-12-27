# 成员 C · E5 双人联机源码

对应团队期末版 8BED77B7。双人远征位于 `src/lan/`，合作竞技场位于 `coop/`，联机测试位于 `tests/`。两个模式的 TCP 客户端都在连接完成后设置 `TCP_NODELAY`。Windows 与 macOS 的套接字适配共用 C++17 网络模块。最终 Mac 运行包通过 Wine 启动配套 Windows 游戏，启动器源码、编译脚本与运行说明见 [mac/](../mac/)。

独立检查可从仓库根目录运行

```sh
cmake -S tests/lan-check -B build/lan-check
cmake --build build/lan-check --config Release
ctest --test-dir build/lan-check -C Release --output-on-failure
```

合并 A、B 的源码后，同一检查入口会额外运行远征、无尽模式和竞技场的测试。构建完整游戏还需要团队的 Cocos2d-x 工程与游戏资源。
