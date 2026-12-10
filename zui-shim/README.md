# zui-shim

`zui`（Zig + Vulkan）→ C ABI 薄封装，供 `noctalia` 的 C++ 渲染层调用。
接口定义在 [`include/ailunia_zui.h`](include/ailunia_zui.h)，实现只有
[`src/shim.zig`](src/shim.zig) 一个文件，目标是把边界压在 1500 行以内。

## 构建

```sh
zig build                 # Debug
zig build --release=fast  # 产物在 zig-out/
zig build test            # ABI 尺寸/转换单测
zig build smoke           # 构建 C 版矩形冒烟程序
```

产物：

| 路径 | 内容 |
|---|---|
| `zig-out/lib/libailunia_zui.a` | 静态库，meson 链接进 `noctalia` |
| `zig-out/include/ailunia_zui.h` | 公开头文件 |
| `zig-out/bin/ailunia-zui-smoke` | M0 验收程序（C，真实 Wayland xdg-toplevel） |

## ABI 约定（v1）

- 只跨 `extern "C"`；结构体全部是 POD，不含 C++/Zig 容器。
- 一帧一次提交：C++ 侧把整帧写进 `ailunia_zui_command[]`，调用一次
  `ailunia_zui_submit()`；Zig 侧不回调 C++。
- zui 拥有像素与 GPU 资源；C++ 只持有不透明 `ailunia_zui*`。
- 颜色是直通（非预乘）RGBA，逻辑像素，原点左上。
- 目前实现 `BOX`（实心/线性渐变/圆角/边框）、`PICTURE`、`GLYPHS`、
  `PUSH`、`POP`；`SHADOW/PATH` 已预留，收到时返回
  `AILUNIA_ZUI_ERROR_UNSUPPORTED`（仍会绘制已支持的部分）。
- 图片走 `ailunia_zui_picture()` 上传预乘 RGBA8，`PICTURE` 命令只带 key；
  `ailunia_zui_picture_present()` 用于图集淘汰后重传。
- 文本走 `ailunia_zui_glyph_page()` + `ailunia_zui_glyph_update()` 写入共享
  glyph page，`GLYPHS` 命令携带 `ailunia_zui_quad[]`（dest 逻辑坐标，source
  页内像素）；一帧的 quad 平铺数组通过 `ailunia_zui_submit()` 一次传入。

`PUSH` 的 `transform` 是 `[a b c d e f]` 2×3 列主序；`tag` 传给 zui 的
scene diff，同一父组下的 tag 必须稳定且唯一。`tag = 0` 合法但不参与动效。
`PUSH.reserved` 为 `blur_radius * 1000`，用于 zui 组模糊（离屏层/缓存层重放）。

## 冒烟测试

```sh
# 当前图形会话（会打开一个测试窗口）
WAYLAND_DISPLAY=wayland-1 ./zig-out/bin/ailunia-zui-smoke --seconds 3

# 无头：umbriel 直接跑 wlroots headless 后端，不需要 greeter 父合成器
./examples/headless-smoke.sh
```

通过标准：日志出现 `frame drawn=1 instances=3 draws=1` 且
`--seconds` 到点自动退出；截图里能看到圆角矩形。

## 接进 noctalia

`noctalia/meson.build` 用 `custom_target` 调
[`build-for-meson.sh`](build-for-meson.sh)，把静态库复制到构建目录，再由
`declare_dependency(link_with: ...)` 链进 `noctalia`。关闭：
`meson configure build -Dzui=false`。

`noctalia --version` 会附加 `[zui 0.1.2 / ailunia-zui 0.3.0]`，用于确认
链接的是同一份 shim。

真实表面：`NOCTALIA_RENDERER=zui ./build/noctalia`，或
`../tools/zui-app-check.sh`（无头 + 截图）。
