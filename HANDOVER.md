# Ailunia 交接说明

> 快照日期：2026-12-11  
> 仓库：<https://github.com/lovesion/Ailunia>（public，欢迎 PR / Issue）  
> 分支：`master`  
> 目标：用 **zui（Zig/Vulkan）** 替换 Noctalia 的 GLES + Cairo/Pango 渲染层，保留
> Noctalia 的功能、配置、插件 API 和外观；第一阶段只支持 **umbriel** 合成器。

## 1. 项目是什么

Ailunia 不是重写 Noctalia，也不是换 UI 框架，而是**只换渲染后端**：

- C++ 的 Noctalia shell/UI/config/plugin 层继续复用。
- 渲染后端实现 `RenderBackend` 接口，把每一帧转成 zui 的 command array。
- C ABI 只传 POD 和不透明指针，跨 `noctalia/lib/render/backend/zui_render_backend.*`
  与 `zui-shim/src/shim.zig`。
- zui 自己拥有 Vulkan 设备、swapchain、纹理和 command buffer。

三层结构：

```text
noctalia (C++ shell/UI/config/plugin)
   └── lib/render/backend/zui_render_backend.cpp
          └── zui-shim (Zig, C ABI)
                 └── third_party/zui (Zig/Vulkan renderer)
```

关键文件：

| 路径 | 作用 |
|---|---|
| `noctalia/lib/render/backend/zui_render_backend.cpp/.h` | C++ 侧 zui 后端：命令收集、离屏层、glyph atlas、scissor、图片上传 |
| `noctalia/lib/render/backend/zui_texture_manager.cpp/.h` | C++ 纹理记录 → zui picture key；负责 tint / 像素格式转换 |
| `zui-shim/include/ailunia_zui.h` | 对外 C ABI（POD struct + API） |
| `zui-shim/src/shim.zig` | ABI 实现：C struct → zui Scene |
| `third_party/zui/` | zui 渲染库（MIT，见其 `AGENTS.md` 的修改规则） |
| `tools/zui-app-check.sh` | 单面 headless 截图 harness |
| `tools/golden-check.sh` | 20 个 shell 面的 golden image 回归 |
| `tools/parity-check.sh` | zui vs GLES 同场景像素对比，`--gate` 是门禁 |
| `tools/plugin-check.sh` | 枚举本机插件 entry 并逐项渲染验证 |

## 2. 当前状态（先看这一节）

### 已完成

- `ailunia` 是主命令；安装时同时创建 `noctalia` 兼容软链接，二者等价。
- 包/应用 ID 统一为 `icu.mismiaow.ailunia`。
- 默认渲染器已经是 **zui**；`NOCTALIA_RENDERER=gles` 可回退到旧的 GLES 参考后端。
- 猫月徽标、默认壁纸、README logo 已替换。
- CLI 文案、`--version`、`--help`、`msg --help`、补全脚本已统一为 `ailunia`。
- 桌面入口、图标、systemd unit、D-Bus 名称已统一到 `icu.mismiaow.ailunia`。
- 运行时配置/状态目录仍保留 `~/.config/noctalia`、`~/.local/state/noctalia`，
  环境变量前缀仍是 `NOCTALIA_*`，避免破坏现有配置。
- 历史验证（在下面“WIP”之前）：golden 20/20、parity 20/20、plugin 26/26。

### 当前工作区是 WIP

当前 `master` 上的交接快照包含一些**尚未全量验证**的改动：

1. **outer shadow 支持**：`zui_render_backend.cpp` 把 `style.outerShadow` 转成
   `AILUNIA_ZUI_COMMAND_SHADOW`，`shim.zig` 实现 `addShadow`。
2. **atlas 定期清理**：新增 `ailunia_zui_picture_trim` 与
   `ailunia_zui_memory_info`，C++ 每 5 秒按 192 MiB 预算清理未使用图片。
3. 测试工具/基线更新：锁屏等待逻辑、bar opacity 参数、golden 锁屏基线等。

已验证：

- `ninja -C build-rel ailunia` 通过。
- `AILUNIA_SURFACE=control-center tools/zui-app-check.sh` 通过，控制中心卡片外观正常。

**未验证/已知失败：**

- 全量 `golden-check.sh` 未在当前 WIP 上复跑。
- `tests/golden/lockscreen.png` 当前基线是错的：截图只有桌面，没有锁屏 UI；
  本地 `AILUNIA_GOLDEN_ONLY=lockscreen tools/golden-check.sh` 会报
  `changed=54.71%`。需要用正确锁屏画面重新生成基线。
- parity/plugin 未在当前 WIP 上复跑；上一次全量通过是在 `f23a61d` 附近。

### 当前会话/安装状态

- 最新提交（交接前）：`d558b250a chore: sync upstream noctalia main`。
- 交接提交会包含当前工作区 WIP，见 `git log -1`。
- **系统当前默认 shell 不是 Ailunia**：`~/.config/umbriel/config.toml` 的
  `autostart` 已指向 `/home/kisuginana/.local/bin/calico-shell`。这是用户后续手动
  切换的状态，维护者不要擅自改回 Ailunia。
- 用户级安装位置：`~/.local/bin/ailunia`，`~/.local/bin/noctalia -> ailunia`。
- `build-rel` 当前前缀是 `/home/kisuginana/.local`。

## 3. 用户报告的三个问题

### 3.1 卡片背景失效

**现象**：控制中心/面板/卡片背景异常，像是少了背景或阴影。

**已定位的相关点**：

- zui 的 `drawRect` 之前完全忽略 `RoundedRectStyle::outerShadow`，把“阴影”当成
  一个实心圆角矩形画在卡片后面；卡片的半透明材质会被黑色阴影垫底，看起来就像
  背景失效。
- 本次 WIP 已把 `outerShadow` 映射到 zui 的 `.shadow` item（`AILUNIA_ZUI_COMMAND_SHADOW`），
  使用 `clip` 字段传 offset/blur：
  - `clip.x/y` = `shadowCutoutOffsetX/Y`
  - `clip.width` = `softness`（模糊半径）
  - `clip.height` = spread（当前为 0）
- 目前仍未实现：`CornerShapes` 的 concave 角、`invertFill`、`shadowExclusion`、
  普通 rect 的 `softness` 外扩、以及 shadow 内部的 cutout。也就是说，附在 bar
  上的面板、带凹角/挖空的阴影仍可能与 GLES 有差异。

**建议下一步**：

1. 用 `tools/parity-check.sh` 对 `bar`、`control-center`、`settings`、
   `notification`、`session`、`dock` 逐面比较，重点看卡片外沿和 bar/面板接缝。
2. 若阴影内部透出黑色，给 zui 的 shadow item 增加 cutout 标志，或在 shader 里
   用 `1 - cover(d)` 去掉内部覆盖。
3. 如需完整 concave 角，需要扩展 `ailunia_zui_command` 或新增 path/clip 命令；
   当前 ABI 的 box 只有四个圆角半径。

### 3.2 shell 内控件点击/滑动交互有问题

**已做过的复现**（headless，当前 zui 默认后端）：

- 控制中心 Wi-Fi 卡片：点击能正确切换状态。
- 设置窗口：鼠标滚轮能滚动。
- `AILUNIA_SCALE=1.25`：点击命中正确，渲染与输入坐标没有明显整体偏移。
- 锁屏/面板输入区域由 Noctalia 的 `LayerSurface::applyInputRegion` 设置，
  与渲染后端无关。

**因此问题更可能是局部的/时序的，优先怀疑：**

1. **帧回调停滞**：zui 在没有 damage 时不 present，也就不 commit。
   `Surface::render()` 在渲染前请求 `wl_surface_frame`；如果一直不 commit，
   callback 不来，后续 frame loop 会卡住。当前 WIP 在 `endFrame` 里加了
   “没有 present 时手动 `wl_surface_commit`” 的兜底（未提交/未验证部分也在
   `zui_render_backend.cpp`）。
2. **tag 不稳定**：`ZuiRenderBackend::beginFrame` 每帧把 `m_nextTag` 重置为 1。
   zui 的 scene diff / 动画用 tag 做身份；增删一个控件会让后续 tag 全部平移，
   导致整屏重绘或动画错位。ABI 注释要求 tag 稳定，但当前 C++ 没有稳定的
   node id。下一步可以考虑从 `Node*` 或 Noctalia 的节点 id 生成稳定 tag。
3. **滚动列表的 damage 裁剪**：列表滚动时只标记旧/新 item bounds，若 item
   序号变化或 clip 变化，可能出现局部不刷新。需要在真实长列表（剪贴板、
   设置、插件市场）里复现。
4. **插件/实时内容**：频谱、天气、壁纸过渡等自定义节点可能走
   `supportsCustomPrograms()` 回退路径；如果某控件依赖自定义 shader，会表现为
   “点了没反应”。当前 zui 后端 `supportsCustomPrograms()` 返回 false，
   `drawSpinner` 是空实现。

**复现工具**：

```bash
# 起一个 headless Ailunia（不依赖当前 calico-shell 会话）
cd /home/kisuginana/Ailunia
AILUNIA_SECONDS=3600 AILUNIA_SURFACE=control-center \
  AILUNIA_RUN_DIR=/tmp/opencode/ailunia-debug ./tools/zui-app-check.sh

# 另开终端注入指针（绝对坐标，逻辑像素）
export XDG_RUNTIME_DIR=/tmp/opencode/ailunia-debug
export WAYLAND_DISPLAY=wayland-0
~/.config/magpie/library/skills/computer-use/scripts/cu-vp abs 820 435 1280 720
~/.config/magpie/library/skills/computer-use/scripts/cu-vp click left
~/.config/magpie/library/skills/computer-use/scripts/cu-vp scroll vert 8
grim /tmp/opencode/after.png
```

### 3.3 疑似 GEM 内存泄漏

**已定位的明确原因**：

- zui 的共享 atlas 会把每个 picture key 对应的图片留在 `Textures.pictures` 里。
- 唯一会释放未使用图片的入口是 `Canvas.pictureTrim()` → `Atlas.pictureTrim()` →
  `Textures.trim()`。
- Noctalia 的 C++ 后端之前**从未调用** `pictureTrim`，所以壁纸、专辑封面、
  缩略图、tint 变体等会一直累积。
- zui 的 1024 尺寸 chunk 默认分配 8 层数组（约 179 MiB/chunk，含 mip），
  所以泄漏会看起来非常快。

**本次 WIP 的修复**：

- 新 C ABI：
  - `ailunia_zui_picture_trim(self, limit_bytes)`
  - `ailunia_zui_memory_info(self, out_memory)`
- C++ 每 5 秒调用一次 trim，预算 192 MiB，并 debug 日志输出
  `atlas: pictures=... glyphs=... paths=... layers=... chunks=...`。

**仍需验证**：

1. 在真实会话里连续切换壁纸/播放媒体/打开剪贴板缩略图，观察
   `~/.cache/noctalia/noctalia.log` 里 `[zui] atlas:` 的 `pictures` 是否收敛。
2. 用 `intel_gpu_top` 或 root 读取
   `/sys/kernel/debug/dri/*/i915_gem_objects` 观察 GEM 总量（需要 root）。
3. 如果 192 MiB 仍然偏高，考虑把 `third_party/zui/src/canvas.zig` 的
   `depths = [4]u16{64, 64, 16, 8}` 中 1024 层数从 8 降到 4 或 2。
4. `ailunia_zui_memory_info` 目前只读，不会主动触发清理，适合做观测。

## 4. 构建

依赖（Arch 环境已具备）：

- meson、ninja、zig（`/usr/bin/zig`）
- Wayland、Vulkan loader、Mesa/Intel Vulkan
- C++23 编译器、Pango/Cairo、libvulkan 等（与上游 Noctalia 相同）

构建：

```bash
cd /home/kisuginana/Ailunia/noctalia

# 调试/测试用
meson setup build
ninja -C build ailunia

# 发布/安装用（当前 prefix = ~/.local）
meson setup build-rel --buildtype=release
meson configure build-rel -Dprefix="$HOME/.local"
ninja -C build-rel -j12 ailunia noctalia-pam-helper
```

版本检查：

```bash
./build-rel/ailunia --version
# 期望：ailunia v5.7.0 (...) [zui 0.1.2 / ailunia-zui 0.3.0]
```

### 安装（会触发 install-gate）

```bash
cd /home/kisuginana/Ailunia/noctalia
meson install -C build-rel --no-rebuild
```

安装结果：

```text
~/.local/bin/ailunia
~/.local/bin/noctalia -> ailunia
~/.local/libexec/noctalia/noctalia-pam-helper
~/.local/share/applications/icu.mismiaow.ailunia.desktop
~/.local/share/applications/icu.mismiaow.ailunia.Annotator.desktop
~/.local/share/icons/hicolor/512x512/apps/icu.mismiaow.ailunia.png
~/.local/share/noctalia/assets/
```

> 本机 OpenCode 有 `install-gate`：执行 `meson install` 前需要先登记批准，
> 否则会被拦截。维护者在自己机器上可忽略这一条。

## 5. 运行与切换

```bash
# 默认（zui）
~/.local/bin/ailunia --daemon

# 强制 GLES 参考后端
NOCTALIA_RENDERER=gles ~/.local/bin/ailunia --daemon

# 兼容命令
~/.local/bin/noctalia --version
```

umbriel 的默认启动项在：

```toml
# ~/.config/umbriel/config.toml
autostart = ["/home/kisuginana/.local/bin/ailunia", "kitty"]
```

当前实际值是 `calico-shell`，见第 2 节。

## 6. 验证命令

```bash
cd /home/kisuginana/Ailunia

# 单个界面 smoke
AILUNIA_SURFACE=control-center AILUNIA_SECONDS=8 ./tools/zui-app-check.sh

# golden（20 面；当前 lockscreen 基线待修）
./tools/golden-check.sh

# 只跑一个面
AILUNIA_GOLDEN_ONLY=bar ./tools/golden-check.sh

# zui vs GLES 像素 gate
./tools/parity-check.sh --gate

# 插件 entry 全量
./tools/plugin-check.sh
```

最近一次全量结果（WIP 之前）：

```text
golden: ok（20/20）
parity: ok（20/20，最大 changed 2.46% 剪贴板）
plugin: 26/26 ok, 0 failed, 0 skipped
```

## 7. Headless harness 细节

`tools/zui-app-check.sh` 会：

- 在 `/tmp/opencode/<run>` 建私有 `XDG_*`、`UMBRIEL` 配置。
- 启动 `umbriel` headless（`WLR_BACKENDS=headless`）。
- 用 `dbus-run-session` 启动 Ailunia，默认 `NOCTALIA_RENDERER=zui`。
- 支持 `AILUNIA_SURFACE`、`AILUNIA_SCALE`、`AILUNIA_LOCK`、
  `AILUNIA_SECONDS`、`AILUNIA_BAR_OPACITY`、`AILUNIA_RUN_DIR` 等。
- 截图写到 `<run>/shot.png`。

调试时注意：

- harness 会在 `AILUNIA_SECONDS` 后杀掉进程；需要长会话就把秒数调大。
- 每次跑之前会 `rm -rf "$run"`，不要把重要文件放 run 目录。
- 真实会话的 autostart 与 headless 会话互不影响。

## 8. 已知限制（zui 后端）

这些是当前实现与 GLES 的已知差异，接手后可以按优先级补：

- `CornerShapes` concave 角未实现。
- `invertFill`、`noAa`、`softness` 外扩未完整实现。
- `shadowExclusion`（bar 与 attached panel 的挖空）未实现。
- `drawSpinner` 是空实现。
- `supportsCustomPrograms()` 返回 false；自定义 GL 节点会被跳过。
- `drawEraseImage` 对 offscreen layer 纹理直接跳过。
- 图片 tint 变体会在 `ZuiTextureManager` 里生成 CPU 副本；tint 颜色种类多时
  会占 CPU 内存。
- zui 的 `.shadow` 内部没有 cutout；半透明卡片下可能透出阴影颜色。
- tag 每帧从 1 开始，不满足 ABI 注释里“stable tag”的语义。

## 9. 交接清单 / 建议顺序

1. 先修 `tests/golden/lockscreen.png` 基线：用正确锁屏画面重新
   `./tools/golden-check.sh --update`，再跑全量 golden。
2. 在真实 umbriel 会话里复现 3.1/3.2：切换 Ailunia 为 autostart，确认
   zui 日志没有 `zui: submit failed` / `picture upload failed`。
3. 用 `ailunia_zui_memory_info` 日志 + `intel_gpu_top` 验证 GEM 是否收敛；
   如果不收敛，继续查 swapchain / surface 生命周期。
4. 给 shadow item 增加 cutout，或实现 concave/inset 的完整 shape。
5. 评估稳定 tag：从 Node 指针/ID 传入 render command，替换每帧递增的 tag。
6. 全量复跑 `golden` / `parity --gate` / `plugin-check`，再决定是否把
   zui 设为安装后的默认。

## 10. 仓库与协作

- GitHub：<https://github.com/lovesion/Ailunia>（public，欢迎 PR / Issue）
- 默认分支 `master`；PR 请从自己的 fork 或分支提交，并说明是否修改了
  `third_party/zui/`。
- 远端 `upstream` 仍指向 `https://github.com/noctalia-dev/noctalia.git`，
  仅用于同步上游；不要直接向上游 push。
- 添加维护者后，建议每人先跑一遍 `tools/zui-app-check.sh` 和
  `tools/parity-check.sh --gate`，确认本机 Vulkan/umbriel 环境。
- zui 目录有独立的 `third_party/zui/AGENTS.md`：修改 zui 时遵守其文件头、
  行宽、无注释等规则；不要改该 AGENTS 文件。

## 11. 许可证

- Noctalia 上游代码遵循其原许可证。
- `third_party/zui/` 为 MIT，文件头保留 `Bintis@Xiryn` 版权声明。
- 新增的 Ailunia 代码沿用仓库现有许可证与文件头风格。
