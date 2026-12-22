# 第三方组件

## Token Monitor

- 参考版本：v0.110.0，提交 `3a328036ffe32c01ca8d09579b058ad5d0acc9b6`
- 源码：https://github.com/Javis603/token-monitor/tree/v0.110.0
- 本程序参考其采集参数、Token 分项合并、Git worktree 识别逻辑，并移植其展开详情、美元格式、标题速度、模型厂商映射和颜色；不依赖 Electron。
- Copyright (c) 2026 Javis，MIT，许可全文见 `licenses/Token-Monitor-MIT.txt`。

### 参考 UI 图标

- `assets/icons` 中的厂商 SVG 和视图 SVG 原样复制自上述固定参考版本；运行时仅按原版的单色蒙版方式着色。
- 视图图标等对应来源和许可全文保留于 `licenses/Reference-UI-Icons-NOTICES.md`。
- 厂商名称和商标标志归各自权利人所有，仅用于识别模型或工具，不表示任何背书。

## Tokscale

- 采用 Token Monitor 固定的 Windows x64 Rust 扫描核心，未经修改。
- 上游：https://github.com/junhoyeo/tokscale
- 固定分支源码：https://github.com/Javis603/tokscale/tree/22a7cc08825fc5c005184c3d3a0f58683ee6c8b3
- Copyright (c) 2025 Junho Yeo，MIT，许可全文见 `licenses/Tokscale-MIT.txt`。
- 下载地址、提交和二进制 SHA-256 见 `engine/manifest.json`（源码树中为 `third_party/tokscale/manifest.json`）。
- 上述项目依赖的 Rust crate 及其许可由对应固定版本源码的 Cargo 清单/锁文件标识。

## Qt 5.12.9

- Qt Core、Gui、Widgets、Svg 及随附平台、图像和样式插件，动态链接，未经本项目修改。
- 版权所有：The Qt Company Ltd. 及其他贡献者。
- Qt LGPLv3、GPLv3 及相关例外全文随附在 `licenses`；本程序使用可适用的 LGPLv3 授权。
- Qt 5.12.9 对应源码：https://download.qt.io/archive/qt/5.12/5.12.9/single/
- 官方完整源码包：`qt-everywhere-src-5.12.9.tar.xz`，包含 Qt 及其内置第三方组件的对应源码与许可；许可证和第三方信息见其 `qtbase/LICENSE*`、`qtbase/src/3rdparty` 及相关模块。
- 本机对应源码安装于 `C:\Qt\Qt5.12.9\5.12.9\Src`；重新分发时请继续提供许可、对应源码的获取途径和本通知。
- 用户可以使用接口兼容的 Qt DLL 替换随附 DLL，并可为调试该替换而进行逆向工程；本项目不施加禁止。

## Microsoft Visual C++ 运行库

随 Qt 部署工具复制的 Microsoft Visual C++ 运行时安装器，以及从 Visual Studio 的可再分发 CRT 目录复制的应用本地 DLL，按 Microsoft 对应可再分发条款分发，版权归 Microsoft。也可从 Microsoft 官方安装最新 Visual C++ x64 Redistributable。
