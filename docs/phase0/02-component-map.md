# 02 组件对照与 K90 集成点

> **2026-12-29 路线更新**：下面列出的内核组件（`/dev/hakios_fp`、App Store 运行环境对齐）只对 NX789J 的**按页透明解密**路线必需。社区已出现 K90 纯 `/var/jb` 插件，通过**安装后离线解密**实现 Apple ID 登录与 App Store 下载/解密，不需要改内核或 `boot_a`。当前主路线改为纯插件，见 [纯插件路线](../route-pure-plugin.md)；本文内核部分保留为备选方案评估。

本页把「K90 已有什么」与「NX789J 需要移植什么」放在同一张图上。行数来自 Phase 0 源码快照，为近似值；许可证以源码 SPDX 与 NX789J `NOTICE` 为准。

## 1. K90 现有可复用底座

| 现有机制 | 位置 | 能力 | 对本项目的意义 |
|---|---|---|---|
| 多库注入 | `userland/src/boot/init.c` 生成/读取 `etc/inject.conf`；`xnu26/patches/09-bsd%kern%kern_exec.c.patch` 提供 `kern.exec_inject` | 按进程名注入多个 dylib；`kern.exec_inject` 约 4094 字节预算 | 可给 `installd`、`mobileactivationd` 等硬排除进程单独加载专用库，不必经过 Tweak 加载器 |
| Tweak 加载器 | `userland/src/inject/inject_tweaks.c`（314 行）、`annibale_tweak_filter.h`（172 行）、`userland/src/apps/annibale_exec_inject.h` | 解析 `Bundles`/`Executables`/`Classes`/`Mode`；加载 `/var/jb/usr/lib/TweakInject` 与 `/var/jb/Library/MobileSubstrate/DynamicLibraries`；ElleKit 负责实际挂钩；动态维护 `kern.exec_inject` 目标，上限 128 | 普通 Apple 服务钩子可做成 Rootless tweak；但受下面的门控和硬排除列表限制 |
| Tweak 门控 | `/private/var/annibale-settings/tweaks.enabled`、`/private/var/jb/usr/lib/libellekit.dylib`、安全模式 | 两个条件满足才加载；安全模式跳过全部用户插件 | 测试/发布必须把「启用插件注入、启用 Rootless、安装 ElleKit」写入前置条件 |
| Rootless/Sileo | `/private/var/annibale-jb/procursus`（持久化）；`/private/var/jb` 由 `annibale-settingsd` 维护；`tools/jb-preinstall.py`、`mk-jb.sh` | Procursus/Sileo、apt/dpkg；RootHide/Irisin 可选 | 用户态可以按 `.deb` 交付并由 Sileo 更新；旧 `mk-jb.sh` 里「/private/var 是易失内存盘」的注释已过时，以 12-27 Rootless 设计文档为准 |
| LaunchDaemon 管理 | `userland/src/apps/annibale_jb_daemons.{c,h}` | iOS launchd 不读 `/var/jb/Library/LaunchDaemons`；`annibale-settingsd` 只启动用户明确允许、且可执行文件严格位于 `/var/jb` 前缀内的守护进程；最多 32 个；安全模式跳过 | Anisette、NAC、APNs 等独立守护进程必须走这一允许列表，或另外放入受控启动路径 |
| 已有注入/诊断 | `inject_store.c`（986 行）、`inject_store_storefront.inc`（691 行）、`inject_fairplay.c`（542 行）、`rc.jobs.store`、`rc.jobs.fairplay` | 观察 App Store 的 storefront/AMS 请求和 `fairplayd.H2` 的 IOKit 行为；`STOREFRONT=1` 时注入 `appstored`/`AppStore`/`fairplayd.H2` | 是 App Store/FairPlay 的排障起点；不是可用的 Apple ID/App Store 实现 |
| GPL 隔离先例 | `userland/src/sapd/`（S12 天气签名；Unicorn + ipatool；`build.sh --source-archive`） | 按需从 Apple CDN 获取 `CoreFP` 缓存，独立 `sapd` 进程，GPL-2.0 源码随发布提供 | APNs/NAC 守护进程可直接复用该工程模式：独立进程、非 GPL 内核、独立 GPL 源码包 |
| 原生 APFS | `/private/var` 为可写 APFS（`darwin_var`） | 不依赖 HFSX/FPFS 兼容层 | NX789J 的 HFSX 兼容代码不需要移植；iCloud 云盘等 APFS 语义可直接受益 |
| RootHide 支持 | `kern_minimac.c` 中的 `miniamfi_is_roothide_path`/`miniamfi_classify_vnode` 等 | v0.3.11 已支持 `.jbroot-*` 平台二进制 | 移植 NX789J 的 MiniAMFI/MiniSandbox 时必须保留 K90 的 RootHide 语义，不能直接用 NX789J 版本覆盖 |

### 1.1 K90 当前缺口

- 官方支持表：[`README.md` v0.3.11](https://github.com/iola1999/hackios-redmi-k90-annibale/blob/v0.3.11/README.md) 明确「App Store 与 FairPlay：不支持」；未列出 Apple ID、iCloud、APNs 支持。
- 内核没有 `/dev/hakios_fp`、`apple_protect_pager` 的 `text_crypter_create` 注册、`vm-apple-protect-decrypt-err` 补丁；没有 App Store 进程的 `CS_VALIDATION_CATEGORY_APP_STORE`、VFS/挂载/端口/IOKit 隔离。
- `fairplayd.H2` 因缺少 `com_apple_driver_FairPlayIOKitUserClient` 会很快退出；App Store 因此卡在 LOADING。K90 现有 `inject_fairplay.c` 只是诊断观察。
- 没有 Anisette/ADI、NAC、APNs 身份签发、FairPlay 自动授权、App Store 下载/安装钩子等生产用户态。

## 2. NX789J 内核组件

| 组件 | 文件（NX789J） | 规模 | 许可证 | K90 现状与处理 |
|---|---|---|---|---|
| FairPlay 按页解密核心 | `patches/xnu-12377/added/bsd/dev/HakiosFairPlayCore.h`、`hakios_fairplay.c`；`vm-apple-protect-decrypt-err.patch` | 2,380 / 389 行 + 补丁 | MIT（核心）；XNU 补丁 APSL-2.0 | K90 无；优先移植；需与 K90 现有 `vm_map`/`apple_protect` 路径对齐 |
| `/dev/hakios_fp` 设备与注册 | `hakios_fairplay.c` + `files` 补丁 | 与上项同 | MIT/APSL | 需新增设备节点；用户态由 `redwood_fpdec` 登记 `work16`/SUPF 页表 |
| App Store 运行环境对齐 | `app-stock-parity-w57c.patch`（113 行）、`w57d`（295 行）、`vfs-hide-jb-apps.patch`（92 行） | 约 500 行补丁 | XNU 衍生，APSL-2.0 | K90 无；第二阶段内核工作；不移植 HFSX 部分 |
| MiniAMFI/MiniSandbox | `kern_minimac.c`（1,371 行）、`MiniSandboxPolicyCore.h`（1,264 行）、`miniamfi.c`（227 行）、`miniamfi_entitlements.cpp`（426 行） | 约 3,300 行 | XNU 衍生，APSL-2.0 | K90 对应文件：`kern_minimac.c` 627 行、`miniamfi.c` 230 行、`miniamfi_entitlements.cpp` 483 行；K90 有 RootHide 变更，必须手工合并 |
| `fairplayd` 旁路 | `scripts/fairplay/prepare_arm64e_relay.py`、`inject_store26.m` 中的 `rw_store_is_blocked_fairplay_xpc` 等 | 脚本 + 用户态钩子 | 脚本 MPL/GPL 见文件头 | K90 的 `fairplayd.H2` 退出问题需要单独审计；不能假定 `/dev/hakios_fp` 会自动解决 |

> 不要把 NX789J 的 `kern_minimac.c` 整文件覆盖到 K90：K90 已经包含 RootHide 与自己的 AMFI/MiniSandbox 规则，覆盖会丢功能。

## 3. NX789J 用户态组件

| 组件 | 文件（NX789J） | 规模 | 许可证 | 作用 / K90 交付设想 |
|---|---|---|---|---|
| 统一兼容注入库 | `userland/inject_store26.m` | 15,911 行 | GPL-3.0-or-later | App Store/AuthKit/iCloud/APNs/2FA/设置页退登；必须拆成多个库或模块，不能整文件搬入 |
| FairPlay 安装库 | `userland/inject_fp26.c` | 1,628 行 | GPL-3.0-or-later | 注入 `installd`、`installcoordinationd`、`fileproviderd`；K90 的 Tweak 排除 `installd`，需专用注入路径 |
| Anisette/ADI 守护进程 | `redwood_anisetted.mm`（4,110 行）、`redwood_anisette_util.h`（352 行）、`com.redwood.anisetted.plist` | 约 4,500 行 | GPL-3.0-or-later | 纯软件 ADI、`127.0.0.1:6969`、2FA 验证码终点；作为独立 daemon 包 |
| FairPlay 自动授权 | `redwood_fp_enroll.cpp`（2,109 行）、`redwood_fp_enroll_assets.h`（244 行） | 约 2,350 行 | GPL-3.0-or-later | `appleseum` 协议；由 `redwood_anisetted` 触发；凭证落在 `/private/var/hakios/fairplay/` |
| FairPlay 用户态辅助 | `redwood_fpdec.c`（4,532 行）、`redwood_fpdec.h`（215 行）、`redwood_fp_f2.c`（1,814 行） | 约 6,500 行 | GPL-3.0-or-later | 向 `/dev/hakios_fp` 登记加密段/页表；需适配 K90 内核与路径 |
| NAC + APNs 守护进程 | `redwood_nacd.mm`（2,276 行）、`rw_apns_crypto.h`（600 行）、`com.redwood.nacd.plist` | 约 2,900 行 | GPL-3.0-or-later | 通过 Unicorn 调用按需下载的 `AppleAccount`/`apsd`；签发/续签 `apns_identity.p12`；`nac_signer.conf` 需 `0644 root:wheel` |
| 守护进程依赖 | `scripts/userland/build_nacd_deps.sh`；`scripts/apns/`、`scripts/fairplay/` | 脚本 | MPL-2.0 / GPL-3.0-or-later | 需提供可复现的 GPL 源码包；K90 的 `sapd` 已有相同模式 |

### 3.1 关键依赖与外部资产

| 依赖 | 版本/来源 | 许可证 | 备注 |
|---|---|---|---|
| `apple-auth` | v0.1.6 | MIT | 纯软件 ADI；可基于上游重编 |
| `appleseum` | commit `9122070` | Apache-2.0 | FairPlay type-2 授权协议常量；NX789J 的 `redwood_fp_enroll` 由此适配并标 GPL |
| `tiann/iauth` | idroid_nacd | GPL-3.0-or-later | NAC 守护进程与设置页退登设计 |
| `WindySha/iOSStore` | 静态子集 | MIT | HTTP Range/AEA/APFS/dyld 抽取 |
| Unicorn | 2.1.1，严格 W^X 补丁 | GPL-2.0-or-later | 端侧模拟 `AppleAccount`/`apsd` |
| MbedTLS | NX789J 构建 | Apache-2.0 | 加密原语；按实际版本核对 |
| Apple CDN 资产 | macOS 27.0.1（26A434）的 `AppleAccount`、`apsd`；运行时 HTTP Range 获取并校验 SHA-256 | Apple 专有，不随仓库分发 | 依赖固定版本/偏移；苹果更新后会失效 |
| APNs 证书 | `albert.apple.com` 签发，`Apple iPhone Device CA` | Apple 服务 | 自动签发受 FairPlay 签名器约束；测试证书 1 年期 |

### 3.2 已知的 K90 注入冲突

NX789J 指南列出的目标进程包含 `akd`、`appstored`/`AppStore`、`accountsd`、`appleaccountd`、`Preferences`、`apsd`、`cdpd`、`cloudd`、`ind`、`familycircled`、`bird`、`cloudphotod`、`com.apple.sbd`、`ProtectedCloudKeySyncing`、`syncdefaultsd`、`gamed`、`icloudmailagent`，以及 `inject_fp26` 的 `installd`、`installcoordinationd`、`fileproviderd`。

与 K90 硬排除列表的核对结果：

| NX789J 目标 | K90 Tweak 加载器 | 结论 |
|---|---|---|
| `installd` | 硬排除 | **冲突**；`inject_fp26` 的 FairPlay 安装钩子不能走普通 TweakInject 包，需在 `etc/inject.conf` 为它单独挂载专用库，或调整排除策略 |
| `mobileactivationd` | 硬排除 | **冲突**；NX789J 的 `MobileActivationDaemon` 激活态钩子无法经普通 Tweak 注入；可改为专用注入，或不伪造激活态（需用户决策） |
| `securityd` | 硬排除 | NX789J `inject_store26.m` 未直接引用 `securityd`；大量 Keychain 操作可以在客户端进程挂钩；但仍需核对安全与稳定性，不默认解除排除 |
| `sapd` | 硬排除 | `inject_store26.m` 的文字命中主要是 `/private/var/hakios_sapd` 路径，不等于注入天气 `sapd` 进程；仍需核对，不能把 K90 天气签名服务当作注入目标 |
| `akd`、`accountsd`、`apsd`、`appstored`/`AppStore`、`Preferences`、`cloudd`、`cdpd` 等 | 不在硬排除列表 | 可经 TweakInject（ElleKit）或专用注入；需验证 K90 的 `kern.exec_inject` 预算/目标解析与各 daemon 的启动顺序 |
| `installd` 以外的安装链 | `installcoordinationd`、`fileproviderd` 未在排除列表 | 需确认 K90 实际进程名与注入时机 |

其他集成点：

- **路径**：NX789J 使用 `/private/var/hakios_sapd/{nac,apns}`、`/private/var/hakios/fairplay`、`/redwood`；K90 使用 `/annibale`、`/private/var/annibale-settings`、`/private/var/annibale-jb/procursus`、`/var/jb`。移植时统一到 K90 的根路径并保留对 NX789J 目录的兼容读取（或明确一次性迁移）。
- **启动**：K90 的 iOS launchd 不读 `/var/jb/Library/LaunchDaemons`；新增守护进程需 `annibale_jb_daemons` 的用户允许列表（`/private/var/annibale-settings/jb-daemons.enabled`）或受控启动路径。系统原有 `apsd` 不是用户守护进程，仍由 launchd 管理。
- **注入容量**：`kern.exec_inject` 约 4094 字节、目标上限 128；NX789J 的目标集合约 15–20 个，理论上可容纳，但必须与 K90 现有注入项一起核算并验证。
- **Tweak 门控**：用户必须开启 Rootless、安装 ElleKit，并开启/允许插件注入与所需守护进程；安全模式会跳过全部第三方插件与 `/var/jb` LaunchDaemons。测试矩阵必须覆盖这些状态。
- **2FA 新提交**：NX789J `main` 在 K90 12-27 评审之后新增了免 SEP 自充 2FA 受信任设备；本项目 Phase 0 只登记它，不把它当作已评审能力。它需要独立安全/合规评估。

## 4. 明确不移植的部分

- NX789J 的 HFSX/FPFS 兼容层与伪报 APFS 挂载名：K90 已有原生可写 APFS。
- NX789J 的 NX789J 专用 GPU、触控、相机、充电、风扇、USB、基带等驱动与固件；与 Apple 服务无关。
- `inject_store26.m` 的单文件巨石形态：按 K90 工程约定拆分，保留上游署名。
- 未经决策的全局 `MobileActivationDaemon` 激活态伪造、BSS/BAA 开关或安全守护进程注入；这些需要单列风险决策与回退开关。
- 任何 Apple 二进制、IPSW、FairPlay 密钥材料或 APNs 私钥进入仓库或 Release。
