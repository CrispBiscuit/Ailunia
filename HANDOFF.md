# Ailunia 续接 · 2026-12-12

[PR #3](https://github.com/lovesion/Ailunia/pull/3) 从 `CrispBiscuit:followup/zui-cache-and-controls` 指向 `lovesion:master@b8d75c5`。[上轮交接](https://github.com/CrispBiscuit/Ailunia/blob/2f14cbd8f18786358d7b60cb852c374d20e621b3/HANDOFF.md) 保留 PR #1、#2、#3 首批和回滚线索。[HANDOVER.md](HANDOVER.md) 是历史快照。

## 路径与复验

- Windows 源码 `D:\Github\Ailunia`。WSL 的 Ubuntu-Codex 中执行 `bash scratch/handoff/arch.sh run` 进入隔离 Arch SDK。源码快照 `/src`，Release 构建 `/work/build`。当前脚本放在 `scratch/handoff/idle4/`，前一版在 `review3/`。不直接改 SDK 内源码。
- 内存对照 `ac85f71`（`3a6169e7`），曲线接缝 `b826b11`（`ef9d6392`）。内置 Luau `6e435ce`（构建树 `beac6308`，安装树 `ea7c3d5d`），客户端 `ff36779a`。本地 `idle4/ailunia-6e435ce-linux-x86_64.tar.gz` 与同名 `.sha256`，含 `usr/local` 安装树和资源，仍需匹配 Linux 依赖。用 `meson compile -C /work/build ailunia ailuniactl noctalia-pam-helper`，`meson test -C /work/build --no-rebuild`，以及 [zui 测试](zui-shim/README.md)。
- E 盘 `E:\VMs\Ailunia-CachyOS` 独立 UEFI VHDX，7.3.7-2-cachyos，KVM 6 vCPU、8 GiB。离线启动，普通账号运行 headless umbriel。沿该机 README 的独占入口执行，脚本 `idle4/vm.py` 使用临时目录和测试介质，不替换原安装。复测上一版可用 `review3/after.tar.gz` 的 `f69f8247`，回退至上游见上轮交接。

## 证据索引

完整日志在上述虚拟机目录的 `evidence/20261212T` 下，后缀为 UTC。工程结果和复现步骤见[桌面核查](docs/15-ux-audit.md)及[内存与响应](docs/16-memory.md)。

- `052850Z-issue-base`、`053224Z-issue-panel`、`054009Z-curve`、`063914Z-issue-release` 对照 #4。壁纸释放与边缘用 `055645Z-suspend`、`060355Z-retain`、`061738Z-edge`、`062346Z-edge-gate`。图形和实际插件用 `064034Z-suite`。
- `065248Z-unit` 首轮 216/219。`070129Z-target` 仅重测三项，通过 3/3。修正模拟电池在属性回调内注销、错误比较旧地址、命令测试相对路径。主程序与客户端哈希相同，汇总用 `idle4/check-tests.py`。
- `050313Z-steady` 同机 Calico，`051555Z-allocator-pair` 分配器，`055322Z-sound-run` 音效，`060124Z-led` 键盘，`061241Z-longitudinal`、`062114Z-recovery` 断线，`062500Z-plug-gc`、`063317Z-plug-small` 插件与大页，`063028Z-client` 客户端。安装树五插件与可见响应为 `065528Z-bundle`，`065418Z-bundle` 的账号不匹配，已排除。汇总脚本 `idle4/metrics.py`。
- 旧版与候选交换顺序用 `070211Z-pair-ab`、`070734Z-pair-ba`。带时钟 `071333Z-real-clock`。系统页模拟网络计数与固定曲线 `071640Z-graph-flow`、`072630Z-tile-verify`。`072120Z-page-check` 中停用插件后匿名大页涨至 18 MiB，排除 12 KiB 的全局阈值。
- `072817Z-luapage-pair` 五插件、`073719Z-luapage-steady` 换序连续采样、`074341Z-lua-tests` 29/29、`074430Z-lua-plugins` 安装树复验。包内 112 文件与暂存树一致。回退分配页修改可单独撤销 `6e435ce` 后重建。临时测试传输包已清理。

## 未决

[维护者的 #4 补图](https://github.com/lovesion/Ailunia/issues/4#issuecomment-7647006213)对应内置系统曲线变色块。[已在 PR 请作者复验](https://github.com/lovesion/Ailunia/pull/3#issuecomment-7647346006)。原机主题、Intel DRM、私有 `local/ai-usagebar-rotate` 与 `local/liuguang` 未验证。边界复查任务见 [PLAN](PLAN.md)。屏幕录制插件补丁只留 `scratch/handoff/vm-followup/recorder-flex.patch`，不投其他仓库。
