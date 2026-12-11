# Ailunia 本地续接 · 2026-12-11

起点为 `master@59e668a`，工作分支为 `handoff/renderer-validation`。本轮范围是本机可核对的交接项。原作者记录见 [HANDOVER.md](HANDOVER.md)。

## 锁屏与测试入口

- [锁屏参考图](tests/golden/lockscreen.png) 取自维护者提交 `e70771f`。此前恢复的 `111befc` 历史截图与当前目标机画面相差 16.59%。维护者用本分支 Release 版重新采图后复测，changed 为 0.00%，mean 为 0.002%。入库 PNG 的 SHA-256 与维护者公布的值一致。[原图与复测记录](https://github.com/lovesion/Ailunia/pull/1#issuecomment-7622628848)
- 普通锁屏截图必须取得锁定确认，并在最终保存的同一帧上通过尺寸、桌面差异和默认登录面板横边检查。显式冻结的转场继续使用转场基线。[脚本](tools/zui-app-check.sh) · [判定](tools/check-lock-frame.py)
- 实际参考图通过，原桌面图、模糊桌面、黑屏、不同尺寸图均被拒绝。用固定桌面驱动 `golden-check.sh --update`，即使提供已锁定日志仍在写入前退出。未知 golden/parity 场景、空插件集返回失败。交接中提到的 `dock` 没有对应 parity 用例。

## 纹理与交互

- 同一显示上的 shell 和壁纸后端可共用 atlas。旧实现的不同管理器会生成相同的图片键，局部更新后再复用槽位也可能撞键。新实现每次创建或更新图片都取进程内唯一修订号，并直接查询共享 atlas；每个表面原先维护的上传键集合已移除。新测试在旧实现复现跨管理器碰撞，在新实现检查复用与更新。[回归测试](noctalia/tests/zui_texture_keys_test.cpp)
- 5 秒一次的内存日志现读取 trim 调用后的计数。上游两项 Zig 单测验证了仍有画布引用时保留图片，以及等待各画布的 fence 后才释放图像。192 MiB 是图片预算；这些证据无法给出 Intel 驱动的 GEM 总量。
- zui 阴影片元当前对轮廓内部也着色，GLES 会扣掉内部覆盖；尚缺卡片外沿的当前像素对照。`Scene` 比较同序位置的哈希、边界和变换，shim 当前未给绘制项传入 zui 缓动配置。每帧重新编号属实，其与点击失效的因果关系待复现。[着色器](third_party/zui/src/shaders/zui.frag) · [场景比较](third_party/zui/src/scene.zig)

## 环境与后续验收

Windows 工作区为 `D:\Github\Ailunia`。Ubuntu-Codex 中以 bubblewrap 隔离 Arch 用户空间，使用 GCC 16.2.1、Zig 0.17.1 和 umbriel 1.0.0。源码在 Linux 原生文件系统构建，Windows 挂载盘的大小写行为会让项目 `VERSION` 遮蔽 C++ 标准头 `<version>`。

Release 主程序和 PAM helper 均链接成功，`ailunia --version` 输出 `ailunia v5.7.0 [zui 0.1.2 / ailunia-zui 0.3.0]`。Meson 的 `zui_texture_keys` 为 1/1。Linux 二进制副本在本地 `scratch/handoff/bin/`；`scratch/handoff/acceptance.log` 记录 SHA-256、Meson 结果和正式锁屏入口的首个错误。可用以下命令复用本机编译环境。

```powershell
wsl -d Ubuntu-Codex --exec bash /mnt/d/Github/Ailunia/scratch/handoff/arch.sh run /work/build/ailunia --version
```

WSL 的软件 EGL 已初始化着色器，随后因缺少 `/dev/udmabuf` 无法创建 wlroots allocator。内核配置为 `# CONFIG_UDMABUF is not set`，普通用户也无 DRM 渲染节点读写权限。此机没有原作者的插件集或 i915 调试接口。

锁屏单项已有目标机复测记录。后续在具备图形设备的 umbriel 主机上执行全量 golden、`parity-check.sh --gate` 和实际安装插件的 `plugin-check.sh`，再采集交互和 GEM 数据。构建目录之外运行时请显式设置 `NOCTALIA_BIN` 指向本次构建。操作使用私有 headless 会话，原作者的 autostart 保持原配置。
