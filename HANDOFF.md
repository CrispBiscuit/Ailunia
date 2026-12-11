# Ailunia 续接 · 2026-12-12

当前分支 `followup/umbriel-validation`，基于 `master@d731782`。原交接来自 `master@59e668a`。PR #1 的锁屏原图、校验器和跨管理器纹理键修复已合并。目标机锁屏 changed 0.00%、mean 0.002%。[PR #1](https://github.com/lovesion/Ailunia/pull/1) · [维护者原图](https://github.com/lovesion/Ailunia/pull/1#issuecomment-7622628848)

本轮修复、日历三处像素对照、六个未通过的历史 golden 及剩余体验风险集中在[桌面体验审查](docs/15-ux-audit.md)。分支可单独交付，回退本轮提交即可恢复基线行为。测试未改动笔记本配置。

## 本机路径

- 源码位于 `D:\Github\Ailunia`。核查日志与工作介质索引位于 `scratch/handoff/vm-followup/`。
- 虚拟机位于 `E:\VMs\Ailunia-CachyOS`，说明见该目录的 `README.md`。独立 UEFI VHDX 使用 7.3.7-2-cachyos 内核和 umbriel 1.0.0，虚拟化类型为 KVM。测试期间客体无网卡，Wayland 客户端使用普通用户。
- `evidence/20261211T150353Z-audit` 保存 golden、parity 与插件原始截图归档、日志及插件版本。该轮 Meson 日志目录缺失，测试在启动前退出。
- `evidence/20261211T151814Z-followup` 保存新旧版日历截图、两个缩放的滚轮/点击前后图、214 项客体测试日志与独立返回码。`evidence/20261211T152144Z-styles` 保存柔和/玻璃截图、目录保护和失败 IPC 验证。二者均自动关机。
- Windows 命令可从虚拟机目录执行。控制台用 `.\Start-CachyOS.ps1 -Mode Console`，日历用 `-Mode Calendar`，单测用 `-Mode Unit`。VHDX 使用独占锁。验证入口在客体暂时授予测试用户软件渲染所需的 `/dev/udmabuf` 访问权，退出时撤回。客体修改可由新旧二进制包对照，宿主未注册 Hyper-V 机器。

## 原机验收

用实际笔记本主题、顶栏与显示器打开日历，核对标题、侧栏和两张卡片之间的底板。虚拟机使用软件渲染，无法提供 Intel i915 GEM 测量。原机的 `local/ai-usagebar-rotate` 与 `local/liuguang` 需要原版本。

录屏插件四边遮罩的原版与修正截图保存在 `evidence/20261211T153435Z-recorder`。本地补丁为 `recorder-flex.patch`，只替换了 Ailunia 的录屏参考图。用未修改的官方插件 1.6.1 测试时，检查会指出下侧未变暗。补丁未提交到插件仓库。

内存三组运行目录为 `evidence/20261211T153205Z-memory`、`153621Z-memory-trial`、`153951Z-memory-fifo`（同日）。旧版归档为 `tools/payload/before-memory-release.tar`，复制回 `tools/release.tar` 后执行 Smoke 可回滚。[内存实测](docs/16-memory.md)

2026-12-12 的图片备份优化在正式版 `bda3824eb3c55da9e1e141dfe0a84c2ca06dbab2076e09157e80f3f68a32c60e` 上复验。客体 `evidence/20261211T160441Z-ship` 存本轮无探针采样、同日原图与全量 golden。带计数器的基线、图集试验、图片备份试验分别在 `155119Z-profile`、`155441Z-tuned`、`160052Z-accept`（同一 UTC 日期前缀）。临时计数器只在隔离编译副本使用。虚拟机要回退到上一轮低内存版，将 `tools/payload/before-anonymous-release.tar` 复制回 `tools/release.tar` 再执行 Smoke。[原始计数](docs/assets/anonymous-memory.csv)

隔离 Release 构建入口为 `scratch/handoff/arch.sh run`。原生日历包为 `scratch/handoff/vm-followup/merged-release.tar.gz`。同目录的 `viewport-release.tar.gz` 含 1.25× 评审修复（主程序 SHA-256 前缀 `c60830d1`）。客体在临时目录运行，默认安装可照常启动。协议与双后端截图在 `evidence/20261211T185411Z-viewport`，红绿测试日志在 `scratch/handoff/vm-followup/viewport-*-test.log`。[体验审查](docs/15-ux-audit.md)

同一客体的证据目录统一以 `evidence/20261211T` 开头。全量截图为 `162708Z-allfive`，最终启动器为 `163628Z-launchercheck`，插件启停两轮分别为 `162306Z-fivecheck` 和 `162932Z-lunarcompare`。
