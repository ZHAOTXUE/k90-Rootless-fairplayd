# K90 Apple Services（纯 Rootless 插件移植）

> **2026-12-31 — 上游 v0.3.15 复核**：v0.3.15 只改显示/图形、响应/耗电、无线/充电、相机/音频及默认机型（美版 iPhone 17）；iAuth 最新仍是 `0.7.0-k90.3`，K90 控制的 Apple 账户/兼容包代码和守护进程标签未变。**插件无需改动或重编**，沿用 `v0.7.0-k90.3.k90as.1`。2026-12-31 已实际刷入 v0.3.15（boot_a 回读校验通过）并启动；适配包已安装，`installd`/`mobileactivationd` 通过 v0.3.13+ 的正常 Filter 注入已验证，APNs p12 保留。详见 [v0.3.15 刷入记录](docs/k90-v0.3.15-flash-2026-12-31.md)。`n>`n> **2026-12-30 — 适配 annibale v0.3.13 / iAuth 0.7.0-k90.3**：本包已改基到 `iola1999/hackios-redmi-k90-iauth` 0.7.0-k90.3，并保留本项目独有功能。当前发布见 [v0.7.0-k90.3.k90as.1](https://github.com/ZHAOTXUE/k90-Rootless-fairplayd/releases/tag/v0.7.0-k90.3.k90as.1)；安装与限制以该 Release 的 README 为准。下文 v0.3.11 时期的历史记录保留，包名（`dev.k90as.appleauth`）与旧安装钩子说明已不再适用于当前版本。

> 非官方、独立于 [iola1999/hackios-redmi-k90-annibale](https://github.com/iola1999/hackios-redmi-k90-annibale) 的可选扩展项目。目标是在 REDMI K90 的 HackiOS 上增加 Apple ID、iCloud、App Store 与 APNs 能力。
>
> **状态：当前主路线为「纯 Rootless/Sileo 插件」。GitHub Actions 已两次构建成功：首轮 `52437284507`（macos-15/Xcode 26，提交 `c8da303`，artifact 已下载并本地拆包核对），第二轮 `52445197582`（macos-26/Xcode 26.6、iOS 26.5 SDK，提交 `973b765`，已把 K90.0 `.deb` 推送到 `ci-artifacts` 分支并核对 `SHA256SUMS`）。尚未在 K90 上安装或测试。当前源码已更新到 `0.7.0-k90.2`（修正 K90.0 的过期包描述、导入器名称/包 ID，并给 `AuthCompat.plist` 增加 `Filter.Mode=Any`，否则 K90 的 AND 语义会让 `appstored` 等进程不加载插件），待重新构建。不要把构建成功当成功能可用。**

> **2026-12-29 路线更新**：社区截图显示 K90 已有纯 `/var/jb` 插件（`K90 App Store 下载与解密` 0.7.0-k90.5，作者 xiaobai）实现 Apple ID 登录、App Store 下载和安装后离线解密，且声明不改内核与 root 只读卷；帖文致谢了 [tiann/iauth](https://github.com/tiann/iauth)。因此主路线改为**纯插件**（iAuth 类 Apple 服务包 + 端侧 FairPlay 凭证/离线解密），内核 `boot-ios.img` 路线降为可选备选。详见 [纯插件路线](docs/route-pure-plugin.md)。

## 1. 范围

- 基线：REDMI K90 `annibale`，HackiOS `v0.3.11`，iOS 26.6.2（`23G90`）。
- 参考实现：[GIT-LINCC/nx789j-hakios-ios26](https://github.com/GIT-LINCC/nx789j-hakios-ios26) 的零虚拟机 Apple 服务方案（FairPlay、Anisette/NAC、APNs、App Store 运行环境）。
- 参考插件：[tiann/iauth](https://github.com/tiann/iauth) 0.7.0（GPL-3.0，Rootless Sileo 包；Apple ID/iCloud/App Store/本地 Anisette/NAC/离线 FairPlay 解密；**不能自行生成 FairPlay 凭证**）。
- 交付设想：**主路线**是 Rootless/Sileo 纯插件（GPL 独立源码包，不修改内核或 `boot_a`，不写 root 只读卷）；**备选**是非官方 `boot-ios.img` 变体（内核透明解密）+ Rootless 包。
- 不改动 K90 主线仓库、不要求主线合入；每个 K90 版本单独适配、验证和发布。
- 本阶段不刷手机、不写分区、不安装插件。

## 2. 当前基线

| 项目 | 固定版本 |
|---|---|
| K90 顶层工作区 | `v0.3.11`，`ba00e9b196d83e02baa6c55f9086a4153fb92d53` |
| K90 内核 | `daf2267c416934b8ab435173d9bc92c19331e5e8` |
| K90 用户态 | `5b29b509a979ef0568d2f70d51c73580ba8e8a07` |
| NX789J 参考 | `64426ec1a394995c97f447dc77f98b1e6725e902`（2026-12-28） |
| iauth 参考 | 0.7.0，`main`（2026-12-28 快照）；GPL-3.0；目标 iDroid iOS 27.2.1 |
| 社区 K90 插件证据 | `K90 App Store 下载与解密` 0.7.0-k90.5（截图；作者 xiaobai；未见公开源码） |
| iOS / XNU | iOS 26.6.2（`23G90`）/ XNU `12377.121.6` |

完整的 tarball 哈希、获取日期和工具链约束见 [docs/phase0/01-baseline.md](docs/phase0/01-baseline.md)。iauth 审查见 [docs/route-pure-plugin.md](docs/route-pure-plugin.md)。

**构建环境提醒**：K90 内核与 arm64e 用户态都需要 macOS + Xcode；当前主机是 Windows + WSL2，不能编译内核或 arm64e 插件。纯插件路线**不再需要构建内核**；GitHub Actions 已两次成功构建插件：`macos-15` + Xcode 26（[run 52437284507](https://github.com/ZHAOTXUE/k90-Rootless-fairplayd/actions/runs/52437284507)）与 `macos-26` + Xcode 26.6（[run 52445197582](https://github.com/ZHAOTXUE/k90-Rootless-fairplayd/actions/runs/52445197582)），artifact 名为 `k90as-auth-debs`，`ci-artifacts` 分支也可直接取包。内核路线保留为备选。

## 3. Phase 0 产物

- [纯插件路线（2026-12-29 更新）](docs/route-pure-plugin.md)
- [K90 插件源码适配说明](packages/userland/k90as-auth/K90-PORTING.md)（GPL-3.0 fork of iAuth 0.7.0；已 CI 构建，未真机测试）
- [K90 真机验证计划](docs/k90-device-test-plan.md)（待用户逐项确认，当前未执行）
- [K90 真机验证记录（2026-12-29）](docs/k90-device-test-results-2026-12-29.md)（Apple 账户/App Store/FairPlay 已实测；安装钩子不持久、第一方 App 收据缺口）
- [K90 APNs 插件可行性评估](docs/k90-apns-feasibility.md)（参考 NX789J：apsd 钩子可做；APNs 身份签发与 iCloud Stage 2 是独立工作）
- [KSU 一键切 iOS 模块](tools/ksu-switch-ios/README.md)（安卓槽用 KernelSU 动作按钮切回 a 槽并重启）
- [GitHub Actions 构建说明](docs/github-actions.md)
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

1. **K90 具备纯插件所需的底座，纯插件路线可行。** K90 v0.3.11 已有 `libannibale-tweaks.dylib` + ElleKit、Rootless/Sileo、`annibale_jb_daemons` 允许列表、Tweak 门控与安全模式；这些正好对应 iAuth 的 Rootless 包、TweakInject 与 LaunchDaemon 结构。K90 官方支持表仍将 App Store/FairPlay 列为不支持，但社区已经出现纯 `/var/jb` 插件实现 Apple ID 登录、App Store 下载和安装后离线解密，声明不改内核/root 只读卷。
2. **NX789J 代码不能整体直接合入。** NX789J 用户态（`inject_store26.m` 约 1.6 万行、`redwood_*` 守护进程等）为 GPL-3.0-or-later，且深度耦合 23G90 私有框架；K90 内核为 APSL-2.0、用户态为 MIT。必须先做许可证隔离和模块拆分，不能链接进主线。
3. **路线已经分叉，不再是“必须内核”。** NX789J 的按页透明解密需要 `/dev/hakios_fp` 和 App Store 运行环境对齐，因此需要自定义 boot 镜像；纯插件走**安装后离线解密**（可能重签/重装），不需要内核，代价是磁盘应用不再是原始 Apple 签名，银行/更新/反作弊兼容性需要单独验证。当前主路线是纯插件，内核透明解密降为可选备选。
4. **注入冲突有两组**：NX789J 的 `inject_fp26`/激活钩子需要 `installd`、`mobileactivationd`；`tiann/iauth` 的 `AuthCompat.plist` 也把这两个进程列为注入目标。K90 的 Tweak 加载器把两者硬排除。纯插件不能改 `etc/inject.conf`（那需要内核/启动镜像）；社区插件如何处理这两个目标（裁剪、替代注入或确实不需要）需要源码/deb 才能确认。
5. **构建环境仍是前置条件。** 当前主机没有 Mac/Xcode，不能编译内核或 arm64e 插件/`.deb`；但纯插件路线不再需要构建内核。若社区已发布可用 deb，安装本身不需要本地 Mac；要自建/修改仍需 macOS 或 CI。
6. **合规、账号与安全风险不可忽略。** iAuth 是 GPL-3.0；端侧 FairPlay 凭证生成/离线解密涉及 Apple DRM、服务条款、5 台电脑授权和账号风控；Apple ID、Anisette/NAC 令牌与 FairPlay 凭证都是高价值目标，只安装可信来源的包、只用测试 Apple ID、不把凭据/带 token 的日志放进仓库。

## 5. 建议顺序

1. 拿到社区 K90 插件的源码/deb/Sileo 源并做静态审查；确认它是否基于 iAuth 0.7.0，以及如何处理 `installd`/`mobileactivationd`、FairPlay 凭证生成和离线解密。
2. 若拿不到，fork `tiann/iauth` 0.7.0（GPL-3.0）做 K90 适配：iOS 26.6.2 私有 API、`/var/jb` 路径、包名/filter 裁剪、`annibale_jb_daemons` 允许列表。
3. 接入端侧 FairPlay 凭证生成（参考 NX789J 的 `redwood_fp_enroll`/`appleseum` 或等价实现），供 `idroid-fairplayd` 离线解密使用；不放入内核。
4. 逐项验证 Apple ID 登录/2FA/退登、iCloud 非 ADP、App Store 浏览/下载、离线解密启动以及银行/商业应用；最后再评估 APNs 与 2FA 自充。
5. 内核透明解密路线仅作为“必须保留原始签名/密文”时的备选，暂不继续投入。没有 Mac 时只做源码/包结构/静态适配，不产出可安装包。

## 6. 致谢与许可

本仓库现在包含：原创文档、骨架、许可证文本；`packages/userland/k90as-auth/` 下 **GPL-3.0 的 tiann/iauth 0.7.0 派生源码**；以及从 NX789J（commit `64426ec1`）复制的 **FairPlay 自充核心** `src/fp_enroll/`（GPL-3.0，已通过宿主测试，尚未接入 daemon/构建）。其余 NX789J 源码尚未复制。署名与许可证映射见 [NOTICE.md](NOTICE.md)。本项目原创文档/脚本采用 MIT（见 [LICENSE](LICENSE)）；`packages/userland/k90as-auth/` 及其衍生产物按 GPL-3.0，内核备选补丁按 APSL-2.0/MIT。



