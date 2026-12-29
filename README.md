# K90 Apple Services（Phase 0）

> 非官方、独立于 [iola1999/hackios-redmi-k90-annibale](https://github.com/iola1999/hackios-redmi-k90-annibale) 的可选扩展项目。目标是在 REDMI K90 的 HackiOS 上增加 Apple ID、iCloud、App Store 与 APNs 能力。
>
> **状态：Phase 0（源码审查与项目骨架）。当前没有可安装产物，也没有经过验证的构建；不要把本仓库内容当作可刷写镜像使用。**

## 1. 范围

- 基线：REDMI K90 `annibale`，HackiOS `v0.3.11`，iOS 26.6.2（`23G90`）。
- 参考实现：[GIT-LINCC/nx789j-hakios-ios26](https://github.com/GIT-LINCC/nx789j-hakios-ios26) 的零虚拟机 Apple 服务方案（FairPlay、Anisette/NAC、APNs、App Store 运行环境）。
- 交付设想：一个**非官方 `boot-ios.img` 变体**（内核支持）+ 一组**Rootless/Sileo 包**（用户态，GPL 独立源码包）。
- 不改动 K90 主线仓库、不要求主线合入；每个 K90 版本单独适配、验证和发布。
- 本阶段不刷手机、不写分区、不安装插件。

## 2. 当前基线

| 项目 | 固定版本 |
|---|---|
| K90 顶层工作区 | `v0.3.11`，`ba00e9b196d83e02baa6c55f9086a4153fb92d53` |
| K90 内核 | `daf2267c416934b8ab435173d9bc92c19331e5e8` |
| K90 用户态 | `5b29b509a979ef0568d2f70d51c73580ba8e8a07` |
| NX789J 参考 | `64426ec1a394995c97f447dc77f98b1e6725e902`（2026-12-28） |
| iOS / XNU | iOS 26.6.2（`23G90`）/ XNU `12377.121.6` |

完整的 tarball 哈希、获取日期和工具链约束见 [docs/phase0/01-baseline.md](docs/phase0/01-baseline.md)。

**构建环境提醒**：K90 的内核与 arm64e 用户态需要 macOS + Xcode 构建；当前 Phase 0 主机是 Windows + WSL2，只能完成源码审查、文档和 Python 级组装。生成实际镜像前需要决定使用本机 Mac 还是云端 macOS CI。

## 3. Phase 0 产物

- [Phase 0 总览](docs/phase0/README.md)
- [源码基线与环境](docs/phase0/01-baseline.md)
- [组件对照与 K90 集成点](docs/phase0/02-component-map.md)
- [移植路线与分阶段计划](docs/phase0/03-porting-plan.md)
- [许可证与合规边界](docs/phase0/04-license-and-compliance.md)
- [测试与验收矩阵](docs/phase0/05-test-and-acceptance.md)
- [待决策问题](docs/phase0/06-open-questions.md)
- [兼容矩阵模板](compat/README.md) / [k90-v0.3.11.json](compat/k90-v0.3.11.json)
- [内核补丁目录说明](patches/kernel/README.md)、[用户态包目录说明](packages/userland/README.md)、[脚本目录说明](scripts/README.md)、[测试目录说明](tests/README.md)

## 4. 关键结论

1. **K90 已有可复用的底座，但缺少 Apple 服务内核与用户态核心。** K90 v0.3.11 已具备：`kern.exec_inject` 注入框架、`libannibale-tweaks.dylib` + ElleKit TweakInject 加载、持久化 Rootless/Sileo 前缀、`annibale_jb_daemons` 可选 LaunchDaemon 管理、S12 天气 `sapd` 的「Apple CDN 资产 + Unicorn」先例和 GPL 源码隔离流程。但 K90 没有 `/dev/hakios_fp`、App Store 沙盒/AMFI 对齐，也没有 NX789J 的 Anisette/NAC/APNs 用户态组件；官方支持表仍将 App Store/FairPlay 列为不支持。
2. **NX789J 代码不能整体直接合入。** NX789J 用户态（`inject_store26.m` 约 1.6 万行、`redwood_*` 守护进程等）为 GPL-3.0-or-later，且深度耦合 23G90 私有框架；K90 内核为 APSL-2.0、用户态为 MIT。必须先做许可证隔离和模块拆分，不能链接进主线。
3. **完整链路的最小内核依赖是 `/dev/hakios_fp` 与 App Store 运行环境对齐。** 纯越狱插件最多覆盖 Anisette/NAC/APNs 和部分注入；要让 App Store 原版加密应用运行，必须有非官方 boot 镜像中的内核支持。
4. **K90 的两个具体注入冲突已经确定**：NX789J 需要向 `installd` 和 `mobileactivationd` 注入，而 K90 的插件加载器把这两个进程列入硬排除列表。需要决定：为它们走独立的 `etc/inject.conf` 注入路径、调整排除列表，或规避相关功能。
5. **最大的工程前置条件是构建环境。** 当前主机没有 Mac/Xcode，不能编译内核或 arm64e 注入库；Phase 1 之前必须落实 macOS 构建方案。
6. **合规与账号风险不可忽略。** FairPlay/App Store DRM、自动 Apple ID 授权、APNs 真实证书签发和 2FA 自充涉及 Apple 服务条款、账号风控与 5 台电脑授权上限。只用测试 Apple ID；不要把 Apple 二进制、凭据或带 token 的日志放进仓库。

## 5. 建议顺序

1. 先做内核支持变体（`/dev/hakios_fp` + App Store 运行环境对齐），保留官方 v0.3.11 镜像作回退；
2. 再做 GPL 隔离的 Anisette/NAC 用户态守护进程，验证 Apple ID/iCloud 基础；
3. 然后做 APNs 证书自签与 `apsd` 消费钩子；
4. 最后做 FairPlay 自动授权、App Store 下载/解密钩子和完整链路；
5. 2FA 自充和激活态相关部分单独评估。

## 6. 致谢与许可

本仓库目前只包含原创文档、骨架和许可证文本；**尚未复制任何第三方源代码**。设计与后续移植将参考 NX789J、K90、apple-auth、appleseum、iauth、iOSStore、Unicorn 等项目，署名与许可证映射见 [NOTICE.md](NOTICE.md)。本项目原创内容采用 MIT（见 [LICENSE](LICENSE)）；未来 GPL 用户态、APSL 内核补丁分别保留各自协议。
