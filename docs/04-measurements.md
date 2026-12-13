# 04 实测数据（本机）

本页保留早期选型数据。Ailunia 的当前目标和测量步骤见[12 插件空闲验收](16-memory.md#12-插件空闲验收)。

机器：Intel UHD 核显（iris）、umbriel、4K@1.5x。
方法：`/proc/PID/smaps_rollup` 的 PSS/RSS/Pss_File/Pss_Anon；headless 环境为
headless wlroots + 嵌套 umbriel，使用真实 `~/.config/noctalia`、11 个启用插件。

## noctalia 5.7（headless，单进程）

| 状态 | PSS | RSS | Pss_File | Pss_Anon |
|---|---|---|---|---|
| 原版空闲 | 145–156 MB | 211–226 MB | 55–60 MB | 90–97 MB |
| 加内存回收后（首次） | 112 MB | 146 MB | 22 MB | 90 MB |
| 加内存回收后（稳态） | 101–124 MB | 140–160 MB | 22–35 MB | 75–90 MB |

## noctalia 5.7（真实会话，本轮工作已落地）

| 指标 | 值 |
|---|---|
| RSS | 96.1 MB |
| PSS | 66.3 MB |
| Pss_File | 14.1 MB |
| Pss_Anon | 52.1 MB |
| 插件 VM | 24 个 / 22.3 MB |
| 3 分钟波动 | ±1 MB |

真实会话 PSS 低于 headless，是因为 libcairo/pango/ICU 被 umbriel、greeter 等进程共享，
PSS 按共享者摊薄。**不要跨口径横比。**

## 匿名 52 MB 的构成

87 个无标签 `rw-p` 映射，前 12 个占 43 MB（最大 74 MB 虚拟 / 12.4 MB 实驻）。
形状上属于 **Mesa/GEM 图形缓冲 + jemalloc arena** 两类。
本机 `drm fdinfo` 不报 vram/gtt，无法再拆——要拆得先加探针。

## 插件 VM 规模

| 场景 | VM 数 | Luau 堆 |
|---|---|---|
| 仅服务（无 bar widget） | 11 | 9.4 MB |
| bar widget 实例化后 | 19 | 14.8 MB |
| 面板/设置都开过 | 24 | 22.3 MB |

单个空 VM 底噪 0.45–0.7 MB，这是共享 VM 方案的天花板依据。

## calico 官方口径（同机，headless harness，12-08）

| 指标 | 值 |
|---|---|
| 空闲 PSS | 7.05 MB |
| 空闲 RSS | 7.93 MB |
| 有输入时峰值 PSS/RSS | 8.43 / 10.8 MB |
| 65 分钟 soak 峰值 PSS/RSS | 13.4 / 15.1 MB |
| 空闲 VRAM | 89.7 MB |
| 空闲 60 s 上下文切换 | 189 |

## 口径对照

| 方案 | RSS | 说明 |
|---|---|---|
| calico | 8 MB | 整栈，含壁纸/模糊 |
| noctalia 5.7（本项目基线） | 96 MB | 整栈 |
| waybar 拼装堆栈 | 120–200 MB | bar+壁纸+通知+启动器+锁屏 |
| GNOME Shell / plasmashell | 200–400 MB | 整桌面 |

**结论**：noctalia 在"功能全"这一档里最省；calico 是另一个类别，差 12–17 倍。
