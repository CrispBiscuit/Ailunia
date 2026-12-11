# Ailunia 常驻内存与 Calico 对照

2026-12-11，在同一台离线 CachyOS 虚拟机中逐步更换 Ailunia Release 构建。三次都使用同一静态壁纸、状态栏、日历和 1280 × 720 的 umbriel 输出，Mesa 软件 Vulkan/GLES，`LP_NUM_THREADS=2`。每次从冷启动进入空闲，打开控制中心日历，再关闭。每个状态按一秒间隔取五次，表中为中位数，单位 MiB。空闲与关闭都等过一次 30 秒的内存回收周期。三次测试的插件 VM 数和 SwapPss 均为 0。PSS 按比例计入共享页，RSS 计入本进程映射的所有驻留页；这里统计 shell 主进程，未计独立合成器。每种构建只测一个会话。[逐次采样，单位 KiB](assets/umbriel-memory.csv)

| 构建 | 空闲 PSS / RSS | 日历打开 PSS / RSS | 关闭后 PSS / RSS |
| --- | ---: | ---: | ---: |
| 原版 | 129.38 / 146.73 | 180.67 / 219.87 | 136.39 / 155.33 |
| zui 启动时只初始化 Vulkan | 99.73 / 115.38 | 151.73 / 189.31 | 108.76 / 126.22 |
| 再改用 FIFO 和按需分配图集 | 98.34 / 114.07 | 145.05 / 178.05 | 102.70 / 116.48 |

## 哪些改动有效

1. **去掉常驻的第二套图形上下文。** 原版启动 zui 时也初始化了 EGL 和共享 GLES 根上下文。zui 的 shell 与壁纸都通过 Vulkan 绘制，不使用这个根上下文。现在由同一处选择后端，显式 GLES 和仅编译 GLES 的构建仍走 EGL 初始化。第一步空闲 PSS 降低 29.65 MiB，其中匿名 PSS 从 86.85 降到 59.55 MiB。客体日志确认 GLES 对照仍会初始化 EGL。[后端选择](../noctalia/lib/render/backend/render_backend.cpp) · [启动路径](../noctalia/src/app/application_services.cpp)
2. **减少活动表面预留。** 旧 shim 请求 MAILBOX 并提前准备图集槽。试验改为 FIFO、请求驱动支持的最少交换链图像，图集按实际需要分配。在前一步基础上，日历打开时 PSS 再降 6.68 MiB，关闭后再降 6.06 MiB；其中共享内存 PSS 分别减少 4.98 和 3.64 MiB。两项策略作为一组测试，无法从这组数据拆分各自贡献。三份日历全屏截图逐像素相同。[Ailunia shim](../zui-shim/src/shim.zig) · [Calico 内存设计](https://github.com/bintis/calico/blob/df268018474bb305ccac6429b48ac4e17b57a723/docs/memory.md)

同一客体轮流运行原版与最终版，各开关日历三次。从发 IPC 到像素探针首次观察到打开画面的中位数为 104 / 100 ms，关闭后回到桌面的中位数为 186 / 184 ms。这是含截屏开销的短测，无法代表笔记本的显示延迟或持续滚动帧率。锁屏对历史图的差异像素为 0.25%，壁纸面板双后端差异像素为 0.09%，均通过原门限。最终 Release 二进制与实测版本的 SHA-256 相同。

## 还能从哪里省

- **先量剩余的匿名内存。** 最后一组的空闲 PSS 中，匿名页占 58.12 MiB，文件页占 29.86 MiB，共享内存占 10.36 MiB。下一步应在同一负载对照 jemalloc 的 `stats.allocated/active/resident`、CPU 原始图片及各着色副本的实际字节数、字形缓存占用。现在 CPU 着色副本以纹理修订和颜色为键缓存，只有收集到字节数与命中率，才能决定哪些值得保留。[纹理副本](../noctalia/lib/render/backend/zui_texture_manager.cpp)
- **追踪关闭后仍驻留的缓冲。** 全部改动后，打开日历再关闭，PSS 仍比首次空闲高 4.36 MiB。可按输出和表面记录交换链、字形页、图片及 fence 释放时刻，并测二次打开的首帧。Calico 的做法是在关闭启动器后延时释放 GPU 缓冲，短期保留可重新打开的表面。Ailunia 已有共享图集和干净文件页回收，不宜再叠一套定时扫描。[Ailunia 内存回收](../noctalia/src/system/memory_trim.cpp) · [Calico 实现](https://github.com/bintis/calico/blob/df268018474bb305ccac6429b48ac4e17b57a723/shell/src/core/memory.zig)
- **笔记本单独量原配置。** 在原机使用同一壁纸、输出缩放、插件和操作，分别记录 shell 的 `/proc/<PID>/smaps_rollup`、同一可执行文件的子进程及 i915 的 DRM fdinfo。插件负载另测启用前后与 `ailunia msg plugins stats`。本轮空闲样本没有插件 VM，不能外推到启用了全套插件的笔记本。Calico 公布的约 7.2 MiB 空闲 PSS 和 8.1 MiB 空闲 RSS 来自其 AMD 独显与精简 RADV 驱动环境，且其 soak 工具也统计同一可执行文件的后代进程。该数字适合作为长期参照。[Calico 实测条件](https://github.com/bintis/calico/blob/df268018474bb305ccac6429b48ac4e17b57a723/README.md) · [Calico 采样脚本](https://github.com/bintis/calico/blob/df268018474bb305ccac6429b48ac4e17b57a723/shell/tools/soak.sh)
