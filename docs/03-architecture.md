# 03 架构：后端替换

## 分层

```
┌──────────────────────────────────────────────┐
│ 表面层：bar / 启动器 / 设置 / 锁屏 / 通知 …    │  C++（noctalia 原样）
├──────────────────────────────────────────────┤
│ lib/ui 控件 + scene graph + 伤害逻辑           │  C++（noctalia 原样）
├──────────────────────────────────────────────┤
│ RenderBackend 接口（矩形/环/图像/模糊/裁剪）   │  C++（本方案重写）
├──────────────────────────────────────────────┤
│ ailunia_zui（C ABI 薄封装）                   │  Zig
├──────────────────────────────────────────────┤
│ zui：canvas / atlas / 文本 / Vulkan 提交       │  Zig
└──────────────────────────────────────────────┘
```

服务层（D-Bus、网络、蓝牙、日历、PipeWire、PAM、配置、插件宿主）全部留在 C++，
不经过新的边界。

## 边界规则（不可违反）

1. **C ABI only**：`ailunia_zui` 只导出 `extern "C"` 函数，只收 POD 与不透明指针。
   不得跨边界传 `std::string`、`std::vector`、Rust/Zig 专有类型。
2. **Zig 拥有像素**：纹理、atlas、帧缓冲、命令缓冲由 zui 分配；C++ 只提交绘制命令。
3. **一帧一次提交**：C++ 侧把整帧的绘制命令写入一个平铺的命令数组，然后一次
   `zui_submit()`。禁止逐节点回调进 Zig。
4. **文本是 atlas，不是纹理**：字形进共享 atlas；C++ 侧只保留 `(font, size, glyph)`
   到 atlas 槽位的映射，不再缓存整串位图。
5. **主线程单一**：zui 的 Vulkan 提交在主线程；服务线程只通过队列投递事件。
6. **不共享 GPU 设备**：本方案**删除** GLES 后端，不保留双上下文。

## 需要重写的部分

| 模块 | 现状 | 目标 |
|---|---|---|
| `lib/render/backend/gles_*` | GLES2/3 纹理与 FBO | zui canvas 提交 |
| `lib/render/text/cairo_*` | Pango 布局 + Cairo 光栅化整串 | zui 字形 atlas + 自带排版 |
| `lib/render/render_target*` | GL FBO | zui surface / offscreen layer |
| 模糊（`blur_cache`、`cached_layer`） | 多趟 GLES shader | zui 的 offscreen + blur 层 |
| `lib/render/programs/*` | GLSL 程序 | zui 内建 shader |

**保留不动**：`lib/ui/*` 控件、`src/shell/*` 全部表面逻辑、`src/config/*`、
`src/scripting/*`、`src/dbus/*`、`src/compositors/umbriel/*`。

## 关键风险点

- zui 是 alpha，API 不稳定；封装层要足够薄，方便跟 zui 升级。
- 文本一致性（emoji、CJK fallback、RTL、分数缩放）是最大的回归面。
- 双工具链构建：`meson` 里加一个 `custom_target` 调 `zig build`，
  产出的静态库链接进 `noctalia`。
