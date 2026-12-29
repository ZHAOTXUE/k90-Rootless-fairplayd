# Phase 0 总览

> **2026-12-29 路线更新**：社区截图显示 K90 已有纯 `/var/jb` 插件（`K90 App Store 下载与解密` 0.7.0-k90.5，作者 xiaobai）实现 Apple ID 登录、App Store 下载和安装后离线解密，声明不改内核与 root 只读卷；帖文致谢 [tiann/iauth](https://github.com/tiann/iauth)。因此本页下面关于「必须内核」的判断只适用于 NX789J 的按页透明解密方案；当前主路线已改为**纯插件 + 离线解密**，内核 boot 镜像降为可选备选。详见 [纯插件路线](../route-pure-plugin.md)。

Phase 0 的目标不是做出可刷写的镜像，而是把「独立项目是否值得做、能做哪些、需要什么边界」变成可复核的事实。

## 1. 方法

- 固定 K90 `v0.3.11` 的顶层、内核、用户态 commit 与 NX789J `main` commit，保存 GitHub tarball 快照并计算 SHA-256。
- 静态阅读 K90 内核/用户态、K90 专项评审和 NX789J 源码、指南、许可证与测试脚本；不运行 NX789J 代码，不在手机上执行 Apple 服务相关写入。
- 对照 K90 现有注入、Tweak、Rootless、LaunchDaemon 与 GPL 源码隔离机制，给出分层移植建议。
- 把尚未验证的假设明确列为「待真机/待构建验证」，不把 NX789J 的宣称或 12-27 评审的结论当作 K90 已实现。

## 2. 结论摘要

1. **纯插件路线可行，且已有 K90 社区案例。** K90 v0.3.11 已有 Rootless/Sileo、`libannibale-tweaks.dylib` + ElleKit、`annibale_jb_daemons` 允许列表与安全模式；社区插件 `K90 App Store 下载与解密` 0.7.0-k90.5 展示了纯 `/var/jb` 环境下的 Apple ID 登录、App Store 下载和安装后离线解密，并声明不改内核/root 只读卷。内核 `/dev/hakios_fp` 只对 NX789J 的**按页透明解密**路线必需，不再是所有 Apple 服务方案的前提。
2. **NX789J 不能整体合入。** 其用户态核心为 GPL-3.0-or-later 且高度集中在 `inject_store26.m`（约 1.6 万行）；K90 内核是 APSL-2.0、用户态 MIT。需要拆成独立 GPL 进程/源码包，并保留 NX789J/K90 署名。
3. **K90 有现成但未连通的零件。** `inject_store.c`、`inject_store_storefront.inc` 与 `inject_fairplay.c` 目前是 App Store 卡在 LOADING 及 `fairplayd.H2` 的诊断代码；S12 天气 `sapd` 已经走通「按需从 Apple CDN 获取资产 + Unicorn + GPL-2.0 源码包」的流程，可直接作为 APNs/NAC 守护进程的工程模板。
4. **注入冲突不止 NX789J 有**：NX789J 需要注入 `installd`（FairPlay 安装路径）和 `mobileactivationd`（激活状态钩子）；`tiann/iauth` 的 `AuthCompat.plist` 也把这两个进程列为目标。K90 的插件硬排除列表把这两个进程排除。纯插件不能改 `etc/inject.conf`（那需要内核/启动镜像），必须裁剪目标或找到替代注入；社区插件的具体做法需要源码/deb 确认。
5. **构建环境仍是自建前置条件。** 当前 Windows/WSL2 主机没有 Xcode，不能编译内核或 arm64e 插件/`.deb`；纯插件不再需要构建内核，但自建/修改仍需 Mac 或 CI。若社区已发布可用 deb，安装本身不需要本地 Mac。
6. **合规、账号与安全风险是项目级前提。** 完整链路包含 FairPlay DRM、Apple ID 自动授权、APNs 真实证书签发和 2FA 自充；插件还接触 Apple ID 密码/2FA、Anisette/NAC 令牌和 FairPlay 凭证。建议只用测试 Apple ID、只安装可信来源的包、不把凭据/带 token 的日志放进仓库，不把未经许可的构建公开发布。

## 3. Phase 0 已交付

- 基线：源码 commit、tarball SHA-256、构建环境约束（[01](01-baseline.md)）。
- 组件图：NX789J 内核/用户态组件清单、许可证、K90 现有可复用机制与冲突（[02](02-component-map.md)）。
- 移植路线：内核镜像 + Rootless 包的分阶段工作、验收门槛和每版适配流程（[03](03-porting-plan.md)）。
- 许可证与合规边界（[04](04-license-and-compliance.md)）。
- 测试矩阵与回退要求（[05](05-test-and-acceptance.md)）。
- 待决策清单（[06](06-open-questions.md)）和机器可读兼容矩阵（[compat/k90-v0.3.11.json](../../compat/k90-v0.3.11.json)）。

## 4. Phase 0 未完成 / 未验证

- 没有编译任何内核或用户态产物；没有构建可刷写的 `boot-ios.img` 变体，也没有构建/测试纯插件包。
- 没有在 K90 上运行 NX789J 的 FairPlay/NAC/APNs 代码，也没有安装社区 K90 插件；社区插件的源码/deb 尚未取得。
- NX789J 最新的免 SEP 自充 2FA（`main` 在 12-26 之后的提交）超出 K90 12-27 评审覆盖范围，尚未做安全/可达性复核。
- K90 上 `installd`、`mobileactivationd` 的专用注入是否可行、是否会影响系统稳定性，需要真机验证；纯插件路线下如何避开这两个硬排除目标尚未确认。
- `tiann/iauth` 0.7.0 是 iDroid/iOS 27.2.1 的包，适配 K90/iOS 26.6.2 的私有 API 差异尚未验证；iauth 本身不能生成 FairPlay 凭证。
- 未确定测试 Apple ID、Mac/Xcode 构建资源和是否公开项目。

## 5. 阅读顺序

先看 [README](../../README.md) 和本页；决定方向后重点看 [02](02-component-map.md) 与 [03](03-porting-plan.md)；任何构建/分发前必须阅读 [04](04-license-and-compliance.md)。
