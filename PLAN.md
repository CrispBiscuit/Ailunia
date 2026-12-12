# Goal

修复 [#4](https://github.com/lovesion/Ailunia/issues/4)，以 PR #3 的 `2f14cbd` 为对照，向 Calico 的按需架构靠拢。阶段目标为常驻 PSS < 50 MiB、RSS < 100 MiB，进阶目标为无插件 RSS 20 MiB、每插件增量 ≤ 1 MiB。早期目标与验收见[交接](HANDOFF.md)。

# Done When

- [x] [PR #1](https://github.com/lovesion/Ailunia/pull/1) 的锁屏与纹理键，以及 [PR #2](https://github.com/lovesion/Ailunia/pull/2) 的日历、农历和 1.25× 裁剪已分开验证。保留[历史工作项](https://github.com/CrispBiscuit/Ailunia/blob/2f14cbd8f18786358d7b60cb852c374d20e621b3/PLAN.md)。
- [x] 在离线 CachyOS 的真实 umbriel 中复现 #4 贴栏插件面板与内置系统曲线故障。[维护者补图](https://github.com/lovesion/Ailunia/issues/4#issuecomment-7647006213)证实是系统页曲线变色块。
- [x] 分列无插件空闲、日历、换图和真实插件实测，报告内存、线程与交互时延。只按实测报告达标范围。
- [x] 发布验证通过的改动和复现资料到 [PR #3](https://github.com/lovesion/Ailunia/pull/3)，核对远端提交、检查与评审。

# Plan

- [x] PR #3 首轮修复进度环、加载动画、图片着色、阴影和图集重放。此前 215 项测试及画面差异见[桌面核查](docs/15-ux-audit.md)和[内存记录](docs/16-memory.md)。
- [x] 同一软件 Vulkan 和壁纸复测 Calico v0.1.1。按需启停脚本、解码、日历、主题及设备任务，比较分配器，核对音效、断线重连与锁定键热插拔。
- [x] 核对 ELF 只读页回收、静态壁纸停用交换链、兼容图片备份和纹理边缘。全设备释放恢复过慢，未启用。
- [x] 修复农历插件面板底色和系统监视器曲线，检查图标遮罩复用、分数缩放与刷新。
- [x] 测真实插件的加载后回收收益和独立客户端响应。核对默认命令兼容性。
- [x] 验证整库、历史截图与插件，换序测量并更新 [交接](HANDOFF.md)。录屏插件补丁只保留在本地。
- [x] 对比五插件的 Luau 分配块占用、实际驻留和停用后的回收，确认插件功能和隔离保持原样。
- [x] 复查暂存安装包的插件入口与 #4，更新 PR 的插件测量和未决项。
- [ ] 核实高图、静态曲线末值、半透明接缝和脚本启动失败时的退出路径。
- [ ] 原机确认实际主题、私有插件与 Intel GEM。继续跟进 #4 和 PR 回复。
