# 07 被否掉的路线（留档）

记录已评估并放弃的方案，避免以后重复讨论。

## 1. 共享 Luau VM（完全兼容的省内存方案）

**想法**：一个插件用一个 `lua_State`，每个 entry 一个 coroutine + 独立 `_ENV`。

**实测天花板**：仅服务时 11 VM / 9.4 MB；bar widget 实例化后 19 VM / 14.8 MB；
面板全开时 24 VM / 22.3 MB。共享后每插件最多留一个 VM，净省约 **5 MB**。

**结论**：收益 < 重构成本（需给 `ScriptWorkerPool` 加每插件串行执行器，改
`LuauHost` 生命周期），不做。计量工具（`msg plugins stats`）保留，便于以后重估。

## 2. 文本纹理缓存降额（32 MiB → 8 MiB）

**实测**：同一负载下峰值 PSS −3~−5 MB，有一轮反向 +3 MB，与噪声重叠。
32 MiB 上限在正常界面上根本摸不到（实测峰值 10–14 MB）。

**结论**：无收益，已改回 32 MiB。

## 3. 全部用 zui 重写（纯 Zig）

**结论**：18–26 人月、5–6 个月，目标 15–22 MB。
只有在"必须达到 20 MB 级"时才值得，且那时更该直接做 calico。

## 4. zui + Rust 分层

**结论**：16–22 人月，20–28 MB。生态最好（`mlua` 原生 Luau、`zbus`），
但要重写服务层。若将来插件兼容成为瓶颈，可以把"Luau 宿主 + 服务层"独立成 Rust 库
通过 C ABI 接进来，而不是换整栈。

## 5. Go / Swift / Kotlin

- **Go**：运行时 + GC，40–70 MB；无成熟 Vulkan 绑定。
- **Swift**：Linux Wayland/GPU/D-Bus 生态空白；工具链 1 GB，分发要带 runtime。
- **Kotlin/JVM**：100 MB 起，无 layer-shell；**Kotlin/Native**：生态空白，编译慢。

## 6. 上游选择的其他"更轻"竞品

| 项目 | 结论 |
|---|---|
| swaybar | 只服务 sway；是独立进程（15–30 MB）+ status 子进程，不是零成本 |
| dwl / Aqueous / Tessa | bar 编译进合成器，额外进程为 0；但锁死单一合成器，与 noctalia 的多合成器定位互斥 |
| ashell / Ironbar | 组件级 bar，不是整壳 |

## 7. 保留 Cairo 只换 GPU 提交层（退路，未否决）

若 zui 的字形栅格化质量不达标，退一步：保留 Pango 排版 **与 Cairo 光栅化**，
只把"整串纹理上传 + GLES 提交"换成 zui 的 atlas 与 Vulkan 提交。
收益降到 8–12 MB，但外观零风险。这是 M1 的检查点决策。
