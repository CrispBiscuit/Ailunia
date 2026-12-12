# Ailunia 续接 · 2026-12-12

[PR #3](https://github.com/lovesion/Ailunia/pull/3) 从 `CrispBiscuit:followup/zui-cache-and-controls` 指向 `lovesion:master@b8d75c5`。按 [PLAN](PLAN.md) 续接。[前次证据索引](https://github.com/CrispBiscuit/Ailunia/blob/d0058ea1bdc8869cb0832c66da0fac5bd4bf3c68/HANDOFF.md) 保留了 PR #1、#2、#3 的回滚、对照版本和早期测量。原始 [HANDOVER.md](HANDOVER.md) 不随迭代改写。

## 环境和构建

- Windows `D:\Github\Ailunia`。WSL Ubuntu-Codex 用 `bash scratch/handoff/arch.sh run` 进入隔离 Arch SDK。源码快照 `/src`，构建 `/work/build`。本轮脚本在 `scratch/handoff/idle4/`。通过 `meson compile -C /work/build ailunia ailuniactl noctalia-pam-helper`、`meson test -C /work/build --no-rebuild` 和 [Zig 测试](zui-shim/README.md) 复核。图集和设备查询要求同步构建 shim。
- 应用提交 `5d1b2ee`，SHA-256 前缀为构建树 `dd3cb4ef`、安装树 `d99e14a3`、客户端 `ff36779a`。本地 `idle4/ailunia-5d1b2ee-linux-x86_64.tar.gz` 与同名 `.sha256`，含 `usr/local` 安装树、资源及许可证。112 个文件、兼容链接已对照，仍需 Linux 依赖。未在笔记本部署。撤销软件 Vulkan 引用保留可单独回退 `5d1b2ee` 并重建。
- E 盘 `E:\VMs\Ailunia-CachyOS` 独立 UEFI VHDX、KVM 6 vCPU、8 GiB、7.3.7-2-cachyos。普通用户运行无头 umbriel，离线软件 Vulkan。沿虚拟机 README 的独占入口运行，`idle4/vm.py` 使用临时介质，不替换原安装。

## 复验记录

[画面与复现命令](docs/15-ux-audit.md) · [内存与响应](docs/16-memory.md)。原始日志在上述虚拟机目录的 `evidence/20261212T` 下，后缀为 UTC。

- `075531Z-tall-before`、`075812Z-solo-before`、`080404Z-rebind-check` 覆盖高图与图集重建。前端提交 `e3e8585`，工作线程异常处理 `ebd49ba`。
- `080657Z-solo-retain`、`081028Z-driver-life`、`081211Z-mapping`、`081658Z-solo-lvp` 对照七轮关窗、独立绘制、保留驱动引用。`083703Z-open-pair` 换序测量首帧。汇总用 `surface-metrics.py` 和 `open-results.py`。
- `081924Z-ellipsis` 核对中英文字体回退。`082340Z-final-unit` 一次通过 Meson 219/219，另测中文排版。`082500Z-release-check` 核查安装包，脚本 `release-table.py` 与 `release-scenes.py`。测试传输包已清理。外部录屏插件补丁只保留在 `scratch/handoff/vm-followup/recorder-flex.patch`。

## 原机与长测

[原机画面](https://github.com/lovesion/Ailunia/pull/3#issuecomment-7647991414)及[同配置短测](https://github.com/lovesion/Ailunia/pull/3#issuecomment-7648328250)对应 `5f868302`。作者已恢复 master。[后续原机长测请求](https://github.com/lovesion/Ailunia/pull/3#issuecomment-7648363894)待回复。客体的 12 个公开插件不包含笔记本私有插件。
