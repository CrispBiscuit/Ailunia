# CachyOS 桌面体验核查

## 2026-12-12 · 第三方日历和系统页

[Issue #4](https://github.com/lovesion/Ailunia/issues/4) 报告了贴栏插件面板缺底色和系统监视器图标异常。以下是离线 CachyOS、umbriel、2560×1600、1.25× 的复现。左列来自 `master@b8d75c5`（程序 SHA-256 前缀 `c60830d1`），右列是相同位置的修复版裁片（日历 `3a6169e7`，系统页 `ef9d6392`）。原始截图基线未修改。

| 旧版 | 修复后 |
| --- | --- |
| ![透明顶栏让日历文字直接落在亮壁纸上](assets/issue4-lunar-before.png) | ![顶栏透明时日历保留实心面板底色](assets/issue4-lunar-after.png) |
| ![系统页把三个序列画成绿黑色块](assets/issue4-chart-before.png) | ![系统页显示 CPU、温度、内存和网络曲线](assets/issue4-chart-after.png) |

- **日历底板**　挂在顶栏的 `cwhirly/lunar-calendar:panel` 1.1.1 继承了顶栏的不透明度。将顶栏不透明度设为 0，zui 和 GLES 都出现问题。现在 [PanelManager](../noctalia/src/shell/panel/panel_manager.cpp) 对控制中心和第三方插件面板使用用户设定的面板透明度，打开与重载走同一条路径。实心模式下，面板空白区（物理像素 x=1080…1479，y=748…779）两种后端均为 RGB (21,22,46)，与不透明顶栏对照一致。玻璃模式仍能透出背景。
- **系统曲线**　原来的 zui 路径直接拉伸一行按通道编码的样本。现在 [GraphNode](../noctalia/src/shell/render/graph_node.cpp) 把 GLES 使用的 Hermite 插值换算为三次贝塞尔曲线，平移滚动时保留裁剪。实测曲线能随时间更新，关闭后再打开仍正常。图中的 CPU 负载和时间属于各自会话。
- **图标**　单色图标按覆盖率复用字形图集，原位更新会更换缓存条目。[命令回归](../noctalia/tests/zui_commands_test.cpp) 覆盖变色、修改遮罩、图层重放和多条曲线。[维护者补图](https://github.com/lovesion/Ailunia/issues/4#issuecomment-7647006213)明确显示 CPU 与网络为绿色竖条，内存为红色块，数值旁图标可见。这与上面的系统曲线故障吻合，未从该图发现另一处独立的小图标缺失。

[维护者在 Intel UHD 770 / i915 上复测](https://github.com/lovesion/Ailunia/pull/3#issuecomment-7647991414)了 `5f868302`。在同机无头 umbriel 中，农历插件底板连续，内置系统页的 CPU、内存恢复为曲线。用真实下载和上传产生 154.9 / 165.5 kB/s 流量时，上下行曲线和小图标均可见。该留言中的桌面内存数据采自安装 PR 之前的 `master`，见[内存对照](16-memory.md)。

离线环境没有实际网络流量。为核对双线，在单独的测试程序 `972ab740` 中仅将网络字节计数替换成两组周期性样本。系统页使用实际采样、历史队列和布局，滚动后关闭再打开，仍可看到两个不同的峰。模拟计数没有编入交付版本。

![系统页重新打开后的模拟上下行曲线](assets/issue4-network-sample.png)

另用[固定双序列](../tests/fixtures/plugins/graph-review/panel.luau)对照两种后端。取物理像素 (803,108) 起的 945×130 区域，按列取各颜色像素的纵坐标中位数。按 8 位 RGB 取色，青色用 `G>125, G-R>45, B-R>30`，紫色用 `R>125, B>140, B-G>35, R-G>25`。两种后端同时检出青色 945 列。紫色受交叉覆盖影响，修正静态末值后同时检出 907 列。中心线偏差中位数均为 0，最大分别为 0.5 和 1 像素。

初版宽图填充在分片边缘出现暗线，增加透明采样边后，局部 x=883、y=86…117 与左右各隔 2 列均值的单通道平均绝对差由 3.47 降至 0.92 级。后来又用透明度 0.5、宽度 4 的水平白线排查圆头叠色。现在按实际线宽和可用空间分片，只有不透明描边在接点补圆头。该样例 945 列中，每列红通道峰值的范围从 139…197 收敛为 139。

![静态双曲线在 1.25 倍缩放下的交叉和端点](assets/issue4-graph-zui.png)

### 边界情况与重开

复核时又找到了另一种小图标缺失。在没有顶栏、壁纸等常驻绘制表面的配置中，最后一个面板关闭会销毁共享图集。再次打开时，文字、图标和阴影缓存仍可能指向旧页。下面两图均为同一进程第二次打开系统页，分别来自 `beac6308` 与 `60a6d2a1`。这个条件与 #4 原图中的彩色条纹不同。

| 旧图集页号被复用 | 识别新图集并重传 |
| --- | --- |
| ![重开时侧栏图标消失，标题变成短线](assets/issue4-reopen-before.png) | ![重开后图标和文字正常](assets/issue4-reopen-after.png) |

每次重建共享图集分配新的代次。多个表面仍共享同一代，最后一个表面关闭后新建才会丢弃字形缓存和引用这些页的绘制层。仅含图像、曲线或矩形的层继续重放。[重开检查](../tools/check-reopened-panel.py)先确认首次前景可见和中间确实关窗，再比较标题、侧栏及卡片标签。旧版第二次打开时，标题最大通道差为 226。修复后连续 7 次打开，静态区域最大通道差为 1。

[高图样例](../tests/fixtures/plugins/graph-review/tall.luau)在 2× 下超过 1024 像素的路径遮罩上限，zui 曾丢掉整条青色线。现在仅在超出图集尺寸时降低该遮罩的采样密度，保留逻辑尺寸及裁剪。青色线从 0 列恢复到 640 列，对照 GLES 的中心线偏差中位数 0.5 像素，最大 2.5 像素。另一个紫色序列的末样本为 0.6，原先静态控件默认滚动一格，显示了外推值 0.8。现在两端都从滚动进度 0 开始，按最后一列中心反推的读数从 0.799 变为 0.597。持续更新的系统控件仍显式设置滚动进度。

### 复现

从仓库根目录运行。日历示例需要已经安装的对应插件，`LUNAR` 指向其含 `plugin.toml` 的目录。脚本创建自己的 headless 会话，可切换 `AILUNIA_RENDERER=gles` 做对照。

```bash
export NOCTALIA_BIN="$PWD/noctalia/build/ailunia" AILUNIA_RENDERER=zui
export AILUNIA_SCALE=1.25 AILUNIA_OUTPUT_MODE=2560x1600@60
export AILUNIA_BAR_OPACITY=0.0 AILUNIA_PANEL_TRANSPARENCY=solid
export LUNAR="$HOME/.local/state/noctalia/plugins/materialized/community/lunar-calendar"
AILUNIA_SURFACE=plugin-custom AILUNIA_PLUGIN_PATH="$LUNAR" \
  AILUNIA_PLUGIN_ID=cwhirly/lunar-calendar AILUNIA_PLUGIN_PANEL=cwhirly/lunar-calendar:panel \
  AILUNIA_BAR_END='["cpu","temp","ram","network_rx","network_tx","cwhirly/lunar-calendar:calendar"]' \
  AILUNIA_RUN_DIR=/tmp/opencode/issue4-lunar bash tools/zui-app-check.sh
AILUNIA_SURFACE=control-center-system AILUNIA_RUN_DIR=/tmp/opencode/issue4-system \
  bash tools/zui-app-check.sh
AILUNIA_SURFACE=plugin-custom AILUNIA_PLUGIN_PATH="$PWD/tests/fixtures/plugins/graph-review" \
  AILUNIA_PLUGIN_ID=local/graph-review AILUNIA_PLUGIN_PANEL=local/graph-review:panel \
  AILUNIA_RUN_DIR=/tmp/opencode/issue4-graph bash tools/zui-app-check.sh
AILUNIA_SCALE=2 AILUNIA_SURFACE=plugin-custom AILUNIA_PLUGIN_PATH="$PWD/tests/fixtures/plugins/graph-review" \
  AILUNIA_PLUGIN_ID=local/graph-review AILUNIA_PLUGIN_PANEL=local/graph-review:tall \
  AILUNIA_RUN_DIR=/tmp/opencode/issue4-tall bash tools/zui-app-check.sh
AILUNIA_SCALE=1 AILUNIA_OUTPUT_MODE=1280x720@60 AILUNIA_SURFACE=control-center-reopen \
  AILUNIA_RUN_DIR=/tmp/opencode/issue4-reopen bash tools/zui-app-check.sh
```

### 放大壁纸的右边缘

在相同输出条件下，1537×997 的图像经过逐级减半后是 769×499。旧图集将它存放在更大的方形槽内，放大采样会混入槽的未用区域。变更前序图片，右边两列的 3060 个像素均发生变化（去掉顶部 70 行）。现在放大壁纸使用独立、按实际尺寸分配的纹理，缩小预览仍使用原来的多级纹理。更换前序图片后相同区域差异为 0 像素。

沿用上面的输出参数，运行 `AILUNIA_WALLPAPER_BENCH=edges AILUNIA_RUN_DIR=/tmp/opencode/issue4-edges bash tools/zui-app-check.sh`。独立的纯色基准检查顶栏下的所有像素，允许每通道最多 1 级舍入误差，并要求空闲前后及恢复原图完全相同。旧实现的浅色图最大误差 87，修复后通过。另用固定随机图和独立双线性缩放复核，最右两列最大误差由 86 降到 1。

### 线程创建失败与文字测量

- [按需队列测试](../noctalia/tests/demand_queue_test.cpp)仅对测试队列模拟线程创建返回 `EAGAIN`。扩容失败时已有工作线程继续接单。脚本池没有可用线程时，保留队列，下一轮事件循环重试一次。若仍失败，后续事件可重新触发调度，没有后续事件时插件不会自行恢复。此时停用插件会移除监听并释放 VM，记录警告且跳过 `onExit`。调用线程不执行用户脚本。
- 同一份文字测试在英文界面通过、中文界面失败。1× 时 Pango 的插入省略号在英文会话宽 8 像素，在中文会话回退到 CJK 字体后宽 14 像素。后者保留 5 个字母，原来的字面样例含 6 个。现用具体等宽字体检查字面宽度，另保留系统 `monospace` 在四档缩放下的间距检查。原有 0.01 像素容差未放宽，未改系统字体或应用排版。
- `dd3cb4ef` 构建树在 CachyOS 一次运行 219 项 Meson 测试，全部通过。使用相同的 `cairo_text_renderer_test` 在中文会话单独通过。Arch SDK 的 Zig 测试通过 7/7。

### 最终包与此前回归

`5d1b2ee` 的暂存安装包（程序 `d99e14a3`）使用仓库原有阈值重测了[两组各 20 个场景](assets/release-render-checks.csv)。官方录屏插件下各通过 19 个，仅换上本地补丁后各通过 20 个。独立检查 28 个入口，27 个通过，唯一失败项仍为录屏选区遮罩，零跳过。两组归档的 272 和 228 个日志文件中，未匹配到致命退出、zui 提交失败或图片上传失败。另测 #4 的日历和系统页、固定双线、2× 高图及无常驻表面重开，5 个入口均通过。固定双线和高图区域逐像素匹配 `60a6d2a1` 的结果。

#### 此前整合构建

使用同一份 `3a6169e7` 和仓库既有阈值，比较两套各 20 个场景。[逐项结果](assets/idle-render-checks.csv) 中 `exit=0` 表示通过，失败且未进入像素比较的项保留空值。

| 检查 | 官方录屏插件 1.6.1 | 只替换本地录屏副本后 |
| --- | --- | --- |
| 历史截图 | 19/20 | 20/20，录屏平均误差 0.002% |
| zui 对照 GLES | 19/20 | 20/20，录屏平均误差 0.222% |
| 插件入口 | 27/28，零跳过 | 单独的录屏图层通过上述两项画面检查 |

官方版选区下方仍保留了 100% 的原始亮度。局部补丁只在客体的临时插件目录生效，未提交到任何仓库。历史截图组与双后端组各保留 98、80 份日志，未匹配到致命退出、zui 提交失败或图片上传失败。另在 520×238 区域核对进度环，两后端的差异像素占 1.17%，加载动画的 28×28 区域前后两帧有 176 个像素变化。

在同一 CachyOS 客体运行 Meson，首轮 216/219。修正模拟电池在属性回调内注销、控件地址复用误判和命令测试相对路径后，仅重跑这三项，3/3 通过。两批的主程序和客户端哈希一致，合计 219 项通过。随后宽图采样边改动在 `ef9d6392` 复核了 `zui_commands`、5 项 Zig 测试、内置系统页及上面的固定双序列。

缩小内置 Luau 的分配页之后，正式构建 `beac6308` 与实测候选程序 SHA-256 相同。重新链接并复测了含 Luau VM 的 29 个测试，29/29 通过。用安装包 `ea7c3d5d` 实测[受影响的五个画面场景](assets/package-plugins.csv)，两套检查各 4/5 通过，外部录屏插件只在本地修补后通过。28 个入口包含 4 个仓库测试入口，其中一个条件图层仅验证加载。结果仍为 27/28，只有 `noctalia/screen_recorder:overlay` 失败。1.25× 下还核对了 #4 的实心底色、系统页和固定双序列，固定图与上次修复后的截图逐像素一致。

## 2026-12-11 · 日历页的底板

在深色主题下，控制中心的标题、侧栏与日历卡片应坐落在同一块面板底板上。维护者公开的笔记本配置把顶栏不透明度设为 50%。旧实现让附着于顶栏的控制中心直接继承这个值。即使面板选了「实心」，亮壁纸仍会透过标题和卡片间隙。仓库原来的控制中心 parity 只裁首页开关行的 200 × 55 像素，覆盖不到日历问题。[笔记本配置快照](https://github.com/lovesion/umbriel-noctalia-dotfiles/blob/5174d2cb10c144ed287a76a2a72366e80eff6caf/config/noctalia/settings.toml#L25)

控制中心现按面板的「实心」「柔和」「玻璃」设置取主题底色。附着与悬浮布局共用这套透明度，打开面板后重载设置也会重新计算。其他附着面板继续沿用各自的透明度策略。[控制中心](../noctalia/src/shell/control_center/control_center_panel.cpp) · [面板管理](../noctalia/src/shell/panel/panel_manager.cpp)

![相同顶栏和壁纸条件下的日历截图，左侧旧版透出条纹，右侧新版有连续的深色底板](assets/calendar-background.png)

在 1280 × 720 的 umbriel 会话里，只把顶栏不透明度从 100% 调到 50%，比较截图中各区域 RGB 通道平均绝对差的最大值。单位为 0–255。测试还检查面板外壁纸、参考画面的日历和日程卡片。[日历回归入口](../tools/calendar-background-check.sh)

| 实心面板采样位置 | 旧版 | 修复后 |
| --- | ---: | ---: |
| 标题空白处 | 57.26 | 0.00 |
| 侧栏与月份卡片之间 | 60.77 | 0.00 |
| 月份与日程卡片之间 | 56.97 | 0.00 |

新版 zui 和 GLES 在这三个位置的中心像素均为 RGB(21, 22, 46)。切换为「柔和」「玻璃」后，标题相对实心底板的差值分别为 17.55 和 49.27，透明等级可以区分。在输出缩放 1× 和 1.25× 两档下，通过 Wayland 虚拟指针从 2026 年 12 月滚到 2027 年 1 月，再滚回原月，月份网格回到逐像素相同的画面。点击左侧主页图标后，两档都显示了主页。

## 仓库回归与代码审查

| 检查 | 实际结果 | 验收范围 |
| --- | --- | --- |
| 同机 zui / GLES | 20/20 通过原门限 | 状态栏、启动器、设置、控制中心、通知、OSD、锁屏与转场、壁纸、剪贴板、会话、桌面编辑、屏角、插件与录制选区。控制中心日历另做上述专测。 |
| 历史 golden | 14/20 通过 | 锁屏差异像素 0.25%，平均误差 0.085%。下列 6 项保留原图。 |
| 插件 | 28/28 个已安装入口通过 | 有条件才显示的图层只证明成功加载。取得了原清单中的 11 个插件，另含仓库 fixture 和公开的 `lovesion/liuguang`。原机的两个 `local/` 插件仍缺。 |
| Meson | 214/214 通过 | CachyOS 普通用户执行。覆盖排版、输入、配置、插件、IPC、系统服务及渲染命令等。先前构建沙箱有 24 项失败，转到具备资源路径、工具和正常系统服务的客体后通过。 |

同机 20 项与历史 20 项对应日历修复前的验证构建。日历修复后重建 Release，另做了日历、GLES、真实输入和 214 项测试。测试使用软件 Vulkan/GLES。笔记本的实体触控板、Intel GEM 占用和原用户完整配置仍需目标机数据。

**六项历史截图差异。** 启动器参考图列有应用，离线客体列表为空。控制中心参考图的若干开关启用，客体中关闭。录屏参考图没有选区边框，实际装入官方插件后，两个后端均显示了测试选区。剪贴板、插件图层、桌面小部件的同机差异像素分别为 0.07%、0.19%、0.96%，历史差异原因尚未完全定位。没有更新历史基线或放宽门限。

**随后核对录屏选区。** 第一轮只确认了边框。逐边对比录制前后的同一桌面发现，官方插件 1.6.1 在选区上、左、右侧将亮度降到约 60%，下侧仍为 100%。两个后端都会漏画，因此旧的双后端对照也会通过。插件根列缺少 `flexGrow = 1`，下方的弹性区没有得到剩余高度。只在测试副本修正这一行后，四边亮度都降到约 60%，选区内部保留原画面，GLES 对 zui 参考图的差异像素为 1.97%、平均误差为 0.220%。这不代表发行版的插件已更新。[官方插件源码快照](https://github.com/noctalia-dev/official-plugins/blob/4d299c298adda811d188f34f139eb0aa722a4614/screen_recorder/region_overlay.luau#L84)

本轮只替换录屏参考图，来源为临时修正的插件在真实 umbriel 上的截图。新增检查先核对各可见边、外侧变暗和内侧透明，再允许更新基线。原版插件仍会报下侧未变暗。其余五张基线保留原样。另三张近似画面的差分集中在剪贴板的文字和轮廓、插件图层的两行字、桌面组件的文字和指示点；仅凭这些像素无法区分原机字体、布局和渲染的各自影响。[录屏像素检查](../tools/check-recorder-frame.py)

**全量复核。** 在低内存 Release（SHA-256 前缀 `33a73546`）上，按原图、原裁剪和原阈值逐项重跑了 20 项。装官方录屏插件 1.6.1，14/20 通过（70%）。只替换录屏插件的本地副本，录屏对当前参考图 changed 和 mean 均为 0，另外 19 项共用同一轮结果，合计 15/20（75%）。剩下五项为启动器、控制中心首页、剪贴板、插件图层和桌面小部件。日历底板另有专测。

2026-12-12 在无损图片备份的正式版（`bda3824e`）上再次运行全部 20 项，并用本地补丁再次运行录屏。官方插件 **14/20**，本地补丁 **15/20**，失败项与上一轮一致。两版在同一天采集的日历全屏图逐像素相同。本轮没有更换任何参考图。

### 原生日历合并后的复验

合并版程序 SHA-256 前缀为 `950288df`。同一 CachyOS 客体先运行原有 20 项，再用最终的应用清单与字体单独复验启动器。五张历史参考图、裁剪和门限均沿用原值。下表两列指标分别为通道差超过 8 的像素比例及全图平均通道误差。

| 界面 | 差异像素 | 平均误差 | 恢复的截图条件 |
| --- | ---: | ---: | --- |
| 启动器 | 2.26% | 0.876% | 中文排序、历史全屏图中可见的九个应用、应用分类及系统 `sans-serif`。此结果使用客体自带的通用图标。 |
| 控制中心首页 | 0.17% | 0.048% | 独立系统总线提供参考图中的无线连接、蓝牙适配器和性能模式。 |
| 剪贴板 | 2.90% | 0.245% | 指定 Noto Sans 及简体中文字形，仍有轮廓阴影和文字的像素差异。 |
| 插件图层 | 0.00% | 0.002% | 指定同组字体。 |
| 桌面插件小部件 | 0.00% | 0.020% | 指定同组字体。 |

启动器单独验证了字体对布局的影响。固定九个应用、图标和分类后，强制 Noto Sans 会让后面每一行的文字逐渐下移，合并前后都是 5.25% / 1.697%。恢复历史用例的 `sans-serif` 后，四个可见应用配有发行包或上游图标时为 0.71% / 0.145%，在未补装图标的客体上也达标。[测试入口](../tools/golden-check.sh) · [早期全屏截图](assets/m3-launcher.png)

五个遗留项全部通过。使用官方录屏插件 1.6.1 共 **19/20（95%）**，唯一失败为选区下侧遮罩。只换用本地插件补丁，录屏差异像素与平均误差均为零，总计 **20/20（100%）**。这 20 项不涵盖笔记本主题或 Intel 显存。

**分数缩放裁剪。** 维护者在 1.25× 下复现了上一版的问题。101 × 103 的逻辑表面使用 127 × 129 的缓冲区，实际可见区域应为 126.25 × 128.75。旧版在没有新缓冲区时提交帧回调，却同时清掉了已有的裁剪。现在沿用旧缓冲区时会恢复它对应的裁剪，成功提交新缓冲区后才保留新裁剪。普通表面和背景表面共用这条路径。新增测试在旧版的第一个无变化帧失败，修复后通过，也覆盖了尺寸改变后暂缓和恢复提交。[维护者评审](https://github.com/lovesion/Ailunia/pull/2#pullrequestreview-6303855733) · [回归测试](../noctalia/tests/zui_commands_test.cpp)

在 CachyOS 的真实 headless umbriel 上，用同一组尺寸记录了 16 次 Wayland 提交。其中 8 次传入新缓冲区，8 次只提交回调；每次提交时的裁剪均为 126.25 × 128.75。正式版在同一客体的 1.25× 输出上分别用 zui 和 GLES 成功打开日历。

**其他已修问题。** 缓存层文字的矩形数据现在随缓存层保存，跨帧重放时仍可读取。空裁剪区域保留裁剪，字形图集在行满后继续使用同一页的下一行。[命令级回归](../noctalia/tests/zui_commands_test.cpp)

截图脚本在开启作业控制时也能清理子进程，显式指定错误的可执行文件、缺少录屏插件或必需 IPC 指令失败时会报错。测试只重用带自身标记的目录，并对并发运行加锁。实测已有文件得到保留、忙目录被拒绝，释放后可复用。[截图入口](../tools/zui-app-check.sh)

## 默认 zui 后端的进度提示和图片绘制 · 2026-12-12

以合入 PR #2 的 `master@b8d75c5` 为基线。维护者已在笔记本上[确认分数缩放修复](https://github.com/lovesion/Ailunia/pull/2#pullrequestreview-6304908132)。以下新增用例在 CachyOS 虚拟机的 headless umbriel 中运行。

### 插件进度环与加载动画

从仓库根目录执行下面的命令。用同一份脚本和测试插件，把 `NOCTALIA_BIN` 换成基线程序即可复现崩溃。把 `AILUNIA_RENDERER` 换为 `gles` 可取参考图。

```bash
NOCTALIA_BIN="$PWD/noctalia/build-rel/ailunia" AILUNIA_RUN_DIR="$(mktemp -d)" \
  AILUNIA_SECONDS=0 AILUNIA_STATIC_BAR=1 AILUNIA_RENDERER=zui \
  AILUNIA_SURFACE=plugin-custom AILUNIA_PLUGIN_ID=local/progress-review \
  AILUNIA_PLUGIN_PATH="$PWD/tests/fixtures/plugins/progress-review" \
  AILUNIA_PLUGIN_PANEL=local/progress-review:panel tools/zui-app-check.sh
```

- 旧版在 zui 下调用 GLES 的 RingProgram，报 `glCreateShader failed` 后退出。旧脚本仍把黑屏视为成功。现在截图后再次检查进程与致命错误，同一旧程序返回 1。
- 进度环按后端绘制。zui 用原生弧线，GLES 保留原有着色器。[测试插件](../tests/fixtures/plugins/progress-review/panel.luau)覆盖 0、25%、50%、75%、100%、非正方形、半透明与全透明。最终程序在 1280 × 720 输出中 `(374,66)–(894,304)` 的双后端差异为 1.17%，平均误差为 0.079%。差异像素指 RGB 任一通道相差超过 8。
- 用 `ailunia msg panel-open test` 打开内置测试面板，加载指示器原来是空白。间隔约 290 ms 截两帧，`(459,362)–(487,390)` 的 784 个像素中，旧版 0 个变化，首次修复后 178 个变化，最终程序 172 个变化。

![CachyOS 中的进度环测试面板，上排从空轨道到完整圆环，下排包含非正方形与半透明样例](assets/zui-rings.png)

### 图片、背景与阴影

- 1.25× 下的六块实色样本依次检查原色、去饱和、亮度与透明度、Alpha 遮罩、亮度遮罩、去饱和后乘色。中心 RGB 均与 GLES 一致，分别为 `255/0/0`、`54/54/54`、`64/0/0`、`0/255/0`、`0/76/0`、`0/0/54`。第三项与去饱和可复用原图，图片边框也跟随节点透明度。
- 在上节的 101 × 103 逻辑表面上重放相同的 16 帧。画面只在第 1、5、13 帧改变。旧版提交 8 个缓冲区，修复后提交 3 个，其余 13 帧仅提交回调。每次提交都保持 126.25 × 128.75 的裁剪。只改变清屏色时，旧版从黄切绿会多显示一帧黄色，修复后当帧变绿。延迟上传仍会触发重绘。
- 白底上绘制 50% 不透明度的白卡片，阴影不透明度 27.5%，模糊半径 12。影子的位置已包含方向偏移，旧版再次偏移且内部仍着色。现在复用单通道图集中的四角与四条边，宽高和颜色变化无需另存整面板遮罩。1.25× 输出中心的 122 × 124 像素与 GLES 对比如下。

| 逻辑宽高、圆角与阴影偏移 | 旧版中心灰度 → 修复后（参考 255） | 差异像素 | 平均误差 |
| --- | ---: | ---: | ---: |
| 64 × 62，半径 12，向下 2 | 220 → 255 | 40.78% → 0.52% | 5.152% → 0.132% |
| 88 × 35，半径 12，向下 2 | 221 → 255 | 31.09% → 0.30% | 3.924% → 0.100% |
| 64 × 62，四角 5/14/4/9，向左上各 2 | 220 → 255 | 47.12% → 0.42% | 5.387% → 0.101% |

这条阴影路径覆盖能容纳四角的普通凸角卡片。凹角、带额外排除区的附着边缘、过小的图形或图集不可用时沿用原路径。图片上的渐变遮色、其他自定义 GL 节点亦未纳入这组对照。[命令和缓存层测试](../noctalia/tests/zui_commands_test.cpp) · [像素测试](../noctalia/tests/zui_texture_keys_test.cpp) · [图片留存实测](16-memory.md)

### 缓存面板重放

模拟内层面板保存红色图像、外层面板引用该层。随后原纹理更新为蓝色，图集淘汰红色版本，重放外层仍能取回红图。释放外层后，图集中只剩蓝图。没有缓存层引用的流式图片原位更新时，旧键同样会释放。

测试还模拟一次重新上传返回 `AILUNIA_ZUI_ERROR_OUT_OF_MEMORY`。最初的重放代码遇到失败就返回，连独立背景也消失。现在保留同层其余内容，下次重放可以恢复图片。这是注入错误码的命令级测试，未在真实显卡上制造内存耗尽。

### 本轮验收

CachyOS 中在程序 `ffa54597` 对应的构建上运行 215 项 Meson 测试，215 项通过。随后只改主程序分配器参数和缓存层上传失败时的处理，分别重跑了 `config_validate_cli`，以及 `zui_commands`、`zui_texture_keys`、`ui_tree_reconciler`。另有 3 项 Zig 测试、无 LZ4 路径测试通过。禁用 zui 宏后检查了 3 个相关编译单元的语法。真实 GLES 绘制使用双后端构建。

录屏复验发现 `parity-check.sh` 会覆盖调用者传入的 `AILUNIA_PLUGIN_PATH`，导致标作本地补丁的测试仍然使用官方版。现在与历史截图检查共用 `zui-app-check.sh` 的路径选择。可按以下命令指定包含 `plugin.toml` 的本地副本，省略 `AILUNIA_PLUGIN_PATH` 则使用已安装的录屏插件。

```bash
AILUNIA_PARITY_ONLY=screen-recorder-overlay \
  AILUNIA_PLUGIN_PATH=/path/to/screen_recorder tools/parity-check.sh --gate
```

最终程序 `c99bea4`（二进制 SHA-256 前缀 `f69f8247`）沿用现有截图与门限。录屏使用修正后的脚本单独重测，其余项目沿用原批次。[各项裁剪区、退出状态和差异](assets/zui-render-checks.csv)

| 检查 | 已安装的官方录屏插件 1.6.1 | 仅替换本地录屏副本 |
| --- | --- | --- |
| 历史截图 | 19/20 | 20/20，录屏差异 0.00%，平均误差 0.000% |
| zui 对照 GLES | 19/20 | 20/20，录屏差异 1.97%，平均误差 0.220% |
| 插件入口 | 27/28，无跳过 | 失败的录屏图层单独重测 1/1 |

官方版选区下方的亮度仍为原图的 100%，两套画面检查都在像素比较前拒绝该图，因此表格中该项没有差异百分比。无效路径因缺少清单被拒绝。zui 与 GLES 测试目录里实际加载的 `region_overlay.luau` 均与指定副本的 SHA-256 一致，官方安装文件的测试前后哈希相同。插件修复仅留本地。

插件检查包含 10 个面板、12 个顶栏组件、4 个桌面组件和 2 个图层。条件触发的 `local/ailunia-fixture:layer` 仅核对加载。社区版 `lovesion/liuguang` 两个入口通过，笔记本的私有版本仍待核对。
