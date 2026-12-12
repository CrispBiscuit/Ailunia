# Ailunia 续接 · 2026-12-12

本轮分支 `followup/zui-cache-and-controls` 基于 `master@b8d75c5`。[PR #1](https://github.com/lovesion/Ailunia/pull/1) 已恢复锁屏基线并修正跨管理器纹理键。[PR #2](https://github.com/lovesion/Ailunia/pull/2) 含日历底板、原生农历、首轮内存优化与分数缩放修复，维护者复测后已批准合并。[原交接](HANDOVER.md) 是历史快照。当前证据以[桌面体验审查](docs/15-ux-audit.md)和[内存实测](docs/16-memory.md)为准。

## Windows 与 Linux 路径

- 源码 `D:\Github\Ailunia`。WSL 的 Ubuntu-Codex 内用 `bash scratch/handoff/arch.sh run` 启动隔离的 Arch SDK，`/src` 对应源码快照，`/work/build` 是启用测试的 Release 构建。增量脚本与测试介质在 `scratch/handoff/review3/`，上一轮在 `scratch/handoff/vm-followup/`。
- `E:\VMs\Ailunia-CachyOS` 有独立 UEFI VHDX，7.3.7-2-cachyos、umbriel 1.0.0、KVM、6 vCPU、8 GiB。按其 README 从独占锁入口启动。测试时离线，普通用户运行 Wayland，临时授权软件图形所需的 `/dev/udmabuf`，退出时撤回。本轮用临时目录，无需替换原安装。恢复基线用 `vm-followup/viewport-release.tar.gz`（程序 SHA-256 前缀 `c60830d1`），或从合并前的 master 构建。

## 本轮证据

以下目录位于虚拟机目录下的 `evidence/20261212T`，后缀按 UTC。完整图片与日志仅保存在本机。

- `021641Z-initial`、`022250Z-controls` 保存进度环崩溃、截图脚本漏报与修复后双后端截图。`023902Z-frames` 保存 1.25× Wayland 提交、清屏色与图片着色。阴影前后为 `025005Z-shadows`、`025723Z-shadowtest`。
- `024423Z-paired` 与 `025048Z-reverse` 按相反顺序测上游与修复版。`024111Z-paired` 因计时脚本错误提前结束，排除。CPU 图片副本探针在 `review3/tintprobe.cpp` 与 `review3/tintbench.py`。
- `025815Z-unit` 的程序为 `ffa54597`，215 项 Meson 全过。可复验 `meson test -C /work/build --no-rebuild zui_commands zui_texture_keys ui_tree_reconciler`，设置 `NOCTALIA_APP_ASSETS_DIR=/src/noctalia/assets` 与 `NOCTALIA_LIBRARY_ASSETS_DIR=/src/noctalia/lib/assets`。Zig 在 `zui-shim` 下执行 `zig build test --release=fast`，缓存和输出指向可写目录。
- `025933Z-thp` 对比同程序三次启动。`030914Z-release-ab` 与 `031504Z-release-ba` 对比上游和 `6a9fbf5`（`65ff048c`，本地 `review3/release-memory.tar.gz`）。`032026Z-ship` 用 `c99bea4`（`f69f8247`，本地 `review3/after.tar.gz`）复测单图回退后的程序。包内只有主程序与 PAM 辅助程序，运行时另需对应的资产和依赖。两次针对性回归分别核对 CLI 及图层重新上传。表格生成入口为 `review3/metrics.py`。

- `032026Z-ship` 还保存截图和插件结果。`033425Z-recorder-path` 校验录屏脚本修复后的默认、无效与显式路径，并复测本地图层。以[逐项结果](docs/assets/zui-render-checks.csv)为准。

## 交付与剩余验收

已从 `CrispBiscuit:followup/zui-cache-and-controls` 提交 [PR #3](https://github.com/lovesion/Ailunia/pull/3)。后续先检查评审意见，按反馈更新同一分支。测试传输包和客体临时工作目录已清理，证据与程序包保留。

原机仍需实际主题、顶栏、日历、两个私有插件 `local/ai-usagebar-rotate` 和 `local/liuguang`，以及 Intel i915 GEM 曲线。软件 Vulkan 的 PSS 不能代替显存。官方录屏插件 1.6.1 的下侧遮罩修正仅留本地 `vm-followup/recorder-flex.patch`，未向插件仓库提交。

[此前虚拟机回滚与证据索引](https://github.com/lovesion/Ailunia/blob/b8d75c52ff0e8dab3e62ce3f7a8021c5044715d6/HANDOFF.md)保留旧版归档、农历、截图与插件测试路径。
