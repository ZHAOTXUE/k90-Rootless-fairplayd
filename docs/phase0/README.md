# Phase 0 总览

Phase 0 的目标不是做出可刷写的镜像，而是把「独立项目是否值得做、能做哪些、需要什么边界」变成可复核的事实。

## 1. 方法

- 固定 K90 `v0.3.11` 的顶层、内核、用户态 commit 与 NX789J `main` commit，保存 GitHub tarball 快照并计算 SHA-256。
- 静态阅读 K90 内核/用户态、K90 专项评审和 NX789J 源码、指南、许可证与测试脚本；不运行 NX789J 代码，不在手机上执行 Apple 服务相关写入。
- 对照 K90 现有注入、Tweak、Rootless、LaunchDaemon 与 GPL 源码隔离机制，给出分层移植建议。
- 把尚未验证的假设明确列为「待真机/待构建验证」，不把 NX789J 的宣称或 12-27 评审的结论当作 K90 已实现。

## 2. 结论摘要

1. **完整 Apple ID / iCloud / App Store 链路不能只做成越狱插件。** K90 v0.3.11 已有 Rootless/Sileo、`libannibale-tweaks.dylib` + ElleKit、可选 `/var/jb/Library/LaunchDaemons` 管理器和 `kern.exec_inject`，用户态钩子、Anisette/NAC/APNs 守护进程有落地基础；但 App Store 原版加密应用的运行需要内核 `/dev/hakios_fp`（FairPlay 按页解密）和 App Store 运行环境对齐，这两项只能通过非官方 boot 镜像提供。
2. **NX789J 不能整体合入。** 其用户态核心为 GPL-3.0-or-later 且高度集中在 `inject_store26.m`（约 1.6 万行）；K90 内核是 APSL-2.0、用户态 MIT。需要拆成独立 GPL 进程/源码包，并保留 NX789J/K90 署名。
3. **K90 有现成但未连通的零件。** `inject_store.c`、`inject_store_storefront.inc` 与 `inject_fairplay.c` 目前是 App Store 卡在 LOADING 及 `fairplayd.H2` 的诊断代码；S12 天气 `sapd` 已经走通「按需从 Apple CDN 获取资产 + Unicorn + GPL-2.0 源码包」的流程，可直接作为 APNs/NAC 守护进程的工程模板。
4. **两个确定的注入冲突**：NX789J 需要注入 `installd`（FairPlay 安装路径）和 `mobileactivationd`（激活状态钩子）；K90 的插件硬排除列表把这两个进程排除。需要选择「独立 `etc/inject.conf` 注入专用库」或调整策略，不能仅靠普通 TweakInject 包解决。
5. **最大的前置约束是 macOS/Xcode。** K90 的内核与 arm64e 用户态不能用当前 Windows/WSL2 主机编译；需要 Mac 或云端 macOS CI。Phase 1 之前必须落实构建环境，否则只能停留在源码评审。
6. **合规/账号风险是项目级前提。** 完整链路包含 FairPlay DRM、Apple ID 自动授权、APNs 真实证书签发和 2FA 自充；建议只用测试 Apple ID，不把 Apple 二进制/凭据/带 token 的日志放进仓库，不把未经许可的构建公开发布。

## 3. Phase 0 已交付

- 基线：源码 commit、tarball SHA-256、构建环境约束（[01](01-baseline.md)）。
- 组件图：NX789J 内核/用户态组件清单、许可证、K90 现有可复用机制与冲突（[02](02-component-map.md)）。
- 移植路线：内核镜像 + Rootless 包的分阶段工作、验收门槛和每版适配流程（[03](03-porting-plan.md)）。
- 许可证与合规边界（[04](04-license-and-compliance.md)）。
- 测试矩阵与回退要求（[05](05-test-and-acceptance.md)）。
- 待决策清单（[06](06-open-questions.md)）和机器可读兼容矩阵（[compat/k90-v0.3.11.json](../../compat/k90-v0.3.11.json)）。

## 4. Phase 0 未完成 / 未验证

- 没有编译任何内核或用户态产物；没有构建可刷写的 `boot-ios.img` 变体。
- 没有在 K90 上运行 NX789J 的 FairPlay/NAC/APNs 代码。
- NX789J 最新的免 SEP 自充 2FA（`main` 在 12-26 之后的提交）超出 K90 12-27 评审覆盖范围，尚未做安全/可达性复核。
- K90 上 `installd`、`mobileactivationd` 的专用注入是否可行、是否会影响系统稳定性，需要真机验证。
- 未确定测试 Apple ID、Mac/Xcode 构建资源和是否公开项目。

## 5. 阅读顺序

先看 [README](../../README.md) 和本页；决定方向后重点看 [02](02-component-map.md) 与 [03](03-porting-plan.md)；任何构建/分发前必须阅读 [04](04-license-and-compliance.md)。
