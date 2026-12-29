# 03 移植路线与分阶段计划

> **2026-12-29 路线更新**：社区截图显示 K90 已有纯 `/var/jb` 插件实现 Apple ID 登录、App Store 下载和安装后离线解密，声明不改内核/root 只读卷；当前主路线改为**纯插件 + 离线解密**，详见 [纯插件路线](../route-pure-plugin.md)。本文的 Phase 1–5 内核/透明解密计划降为**可选备选**；不再作为首选交付路径。

## 1. 交付架构

```
K90 v0.3.11 (官方)
  ├─ 内核/loader 源码 + patches/kernel/  ──(Xcode/macOS 构建)──> 非官方 boot-ios.img
  │                                                              └─ 只写 boot_a；保留官方镜像回退
  ├─ 用户态源码 + packages/userland/（GPL）──(Xcode/macOS 构建)──> Rootless .deb / Sileo 源
  │                                                              └─ TweakInject / jb-daemons 允许列表
  └─ 运行时 Apple CDN 资产（AppleAccount/apsd）──> /private/var/...（按版本+SHA-256 校验）
```

- **内核支持镜像**负责：`/dev/hakios_fp`、App Store 运行环境对齐、与 K90 RootHide 兼容的 MiniAMFI/MiniSandbox 变更。它是唯一需要刷 `boot_a` 的部分。
- **用户态 GPL 包**负责：Anisette/ADI、FairPlay 自动授权、NAC、APNs 证书签发、App Store/AuthKit/iCloud 钩子、设置页退登等。尽量通过 Sileo 更新，减少重刷内核。
- 两种升级通道分开版本化；兼容矩阵同时记录两者和 K90 基线。

## 2. 分阶段工作

### Phase 0：源码审查与骨架（已完成）

产物见本目录与 `compat/k90-v0.3.11.json`。未刷机、未构建产物。

### Phase 1：构建环境 + 内核基础

目标：在 K90 上启动一个**只增加内核能力**的非官方 `boot-ios.img`，暂不接入 Apple 服务用户态。

工作项：

1. 落实 Mac/Xcode 构建环境；用 K90 v0.3.11 源码复现内核与用户态基线，记录 Xcode/SDK 版本、命令和产物哈希。
2. 移植 `HakiosFairPlayCore.h`（2,380 行）、`hakios_fairplay.c`（389 行）与 `vm-apple-protect-decrypt-err.patch`，接入 K90 的 `apple_protect_pager` 路径；保留 MIT 头与 NX789J 署名。
3. 合并 App Store 运行环境补丁（`app-stock-parity-w57c/w57d`、`vfs-hide-jb-apps`），与 K90 的 RootHide、MiniAMFI/MiniSandbox 规则手工合并，不覆盖 K90 现有文件。
4. 不移植 HFSX/FPFS；不引入 NX789J 的设备驱动。
5. 用 K90 的 `tools/release/assemble.py` 生成设备专用 `boot-ios.img`（v1 镜像头），只写 `boot_a`，保留官方 v0.3.11 镜像。
6. 真机验收：正常开机、Android 可切回、K90 控制/安全模式/Rootless 不回归、`/dev/hakios_fp` 节点与注册逻辑可用、日志无 panic。

验收门槛：镜像只比官方多内核能力；数据/分区不变；回退官方镜像可恢复；不会因为缺少用户态而破坏原功能。未过门槛不进入 Phase 2。

### Phase 2：Apple ID / iCloud 基础（Anisette + NAC）

目标：先用独立 GPL 守护进程和最小注入完成 Apple ID 登录、退登与非 ADP iCloud 基础能力。

工作项：

1. 将 NX789J 用户态拆成模块，优先实现 `k90as-anisetted`（基于 `apple-auth`）与 `k90as-nacd`（Unicorn + `AppleAccount_26A434`，NAC 部分）。
2. 在 K90 Rootless 前缀下建立持久化状态目录（建议 `/private/var/annibale-apple/`，最终名称由实现决定），映射 NX789J 的 `/private/var/hakios_sapd` 语义；`/var/jb` 保持 K90 惯例。
3. 通过 `annibale_jb_daemons` 的用户允许列表启动两个守护进程；通过 `etc/inject.conf` 或 TweakInject 注入 `akd`、`accountsd`、`appleaccountd`、`Preferences`、`cloudd`、`cdpd`、`ind`、`familycircled`、`bird`、`cloudphotod`、`com.apple.sbd`、`ProtectedCloudKeySyncing`、`syncdefaultsd`、`gamed`、`icloudmailagent` 中实际需要的子集。
4. 设置页退登钩子、身份对齐和 Keychain 类降级先按 NX789J 的设计实现，但拆分为独立库；不把 `inject_store26.m` 整文件带入。
5. `mobileactivationd` 的激活态处理先不默认开启；如果 Apple ID/iCloud 流程确实需要，再按 [06](06-open-questions.md) 决策后加专用注入和回退开关。
6. 测试：Apple ID 登录、2FA 提示、退登、重新登录；iCloud 存储空间/备忘录等非 ADP 能力；重启后状态；安全模式与 K90 控制；Android 回归。

验收门槛：仅用测试 Apple ID；无全局激活态伪造；不注入 `securityd`；无 `installd` 依赖；窄作用域（只对 Apple 服务域名/账号类生效）。

### Phase 3：独立 APNs

目标：不依赖外部 Mac，在 K90 端侧自动签发并续签 APNs 客户端身份，让 `apsd` 建立生产连接。

工作项：

1. 将 APNs 签发逻辑加入 `k90as-nacd`（或独立 `k90as-apnsd`），按需从 Apple CDN 获取并校验 macOS `26A434` 的 `apsd`，使用严格 W^X 的 Unicorn 调用签名器。
2. 生成 PKCS#12（RFC 7292 `PBE-SHA1-3DES + SHA-1 MAC`），写入 `/private/var/mobile/Library/ApplePushService/apns_identity.p12`（`0600 mobile:mobile`）或按 `apsd` 沙箱回退。
3. 实现 `apsd` 的 6 个消费钩子与 `akpu → cku` 映射；将该注入限制在 `apsd` 和必要进程。
4. Jetsam 阈值、`apsd` 活跃状态、`cloudd`/`SecureBackupDaemon` 等按 NX789J 适配清单核对。
5. 测试：`apsd` 连接生产 `:5223`；第三方应用推送到达；重启和 30 天续签路径；失败时不阻塞系统。

验收门槛：有真实第三方推送到达证据（不能只看 TLS 已连接）；使用测试账号和可丢弃测试应用；`apsd` 不崩溃循环。

### Phase 4：FairPlay 自动授权 + App Store 原版应用

目标：完成 `appleseum` 自动授权、凭据落盘、`/dev/hakios_fp` 注册和 App Store 下载/运行闭环。

工作项：

1. 集成 `redwood_fp_enroll`（2,109 行 + 资产 244 行）到 Anisette 守护进程，`POST /v1/fairplay/auto_enroll`；凭证写入 K90 新的状态目录（`0600`）；保留 5 台授权上限保护。
2. 将 `inject_store26.m` 中的 App Store 下载、Variant B/SINF、`AppInstallInstallTask`、storefront/bag、安装动画、Keychain 钩子拆分进 `k90as-store`；保留 `appstored`/`AppStore`/`accountsd`/`akd` 等目标。
3. 将 `inject_fp26.c` 的 FairPlay 安装钩子拆出；为 `installd` 通过 `etc/inject.conf` 单独挂载专用库（这是 K90 Tweak 硬排除冲突的明确规避方案）。
4. 审计 NX789J 对 `fairplayd`/`com.apple.fairplayd` XPC 的旁路，解决 K90 当前 `fairplayd.H2` 因缺少 FairPlayIOKit user client 快速退出的问题；不要假定 `/dev/hakios_fp` 单独足够。
5. App Store 测试：登录测试 Apple ID、下载免费应用、安装、首次启动、重启后再启动、更新、删除；验证原版签名与 `cryptid=1` 保留；银行/商业应用兼容性。
6. 记录 5 台电脑授权占用、设备列表中的合成 Mac 记录与账号风控注意事项。

验收门槛：应用安装后能在无重新签名的情况下运行；`/dev/hakios_fp` 解密计数正常、`decrypt_errors=0`；不破坏已有 TrollStore 应用与 K90 Rootless/tweaks；有回退官方镜像的完整演练。

### Phase 5：2FA、完整链路与发布收口

- NX789J 最新 `main` 的免 SEP 自充 2FA 受信任设备（`GET /login_code`、`akd` 钩子）默认不纳入 Phase 4；单独审查其安全边界、账号风险和 APNs `cmd=100` 处理后再决定是否加入。
- 完整回归：Apple ID/iCloud/App Store/APNs 同时工作；设置页退登；激活弹窗；重启、安全模式、插件更新、K90 升级。
- 公开/半公开分发前完成许可证、来源、隐私与服务条款复核；先小范围测试。

## 3. 构建与发布流水线

1. `scripts/` 中维护：`verify-baseline`（校验 K90/NX789J/Apple CDN 资产）、`apply-kernel-patches`、`build-kernel`、`build-boot-image`、`build-userland`、`make-debs`、`release-manifest`。
2. 内核与用户态构建固定在 macOS + Xcode 环境；记录 Xcode、iOS SDK、Go、CMake、Unicorn 版本。
3. 产物：`boot-ios.img` 变体、`.deb` 包、GPL 源码包（`k90as-*-source.tar.gz`）、`compat/k90-vX.Y.Z.json`、测试证据摘要（脱敏）。
4. 每个产物写 SHA-256；发布前跑完 [05](05-test-and-acceptance.md) 的必测项；旧版本保留。
5. 目前 `scripts/` 只有说明，尚未实现；Phase 1 再落地。

## 4. 每次 K90 更新的适配流程

1. 固定新 K90 tag；核对顶层/内核/用户态 commit 是否变化；如变化按新基线建立 `compat/k90-vX.Y.Z.json`。
2. 重放内核补丁：优先 `git format-patch`/quilt 化，逐项解决冲突；重点检查 `kern_minimac.c`/MiniSandbox、`kern_exec.c`（`kern.exec_inject`）、`vm_map`/`apple_protect`、APFS 相关。
3. 重编用户态：检查 23G90 私有类/selector、K90 Rootless/tweak 加载器、注入目标列表、`annibale_jb_daemons` 允许列表。
4. 重跑测试矩阵；Apple CDN 资产版本/SHA-256 若变化，更新并重新取证；更新兼容矩阵和 release notes。
5. 只有通过后才发布新版本；旧版本保留回退。不要跨 K90 版本直接套用未验证的镜像。

## 5. 主要风险与缓解

| 风险 | 影响 | 缓解 |
|---|---|---|
| 没有 Mac/Xcode | 无法构建内核和 arm64e 库 | 先落实 Mac 或云端 macOS CI；Phase 1 前解决 |
| 内核补丁与 K90 现有 RootHide/AMFI/APFS 冲突 | 无法开机或丢功能 | 小步合并、保留 K90 语义、每步真机启动/回退；不覆盖整文件 |
| `installd`/`mobileactivationd` 硬排除 | 安装链/激活相关功能不可用 | 专用 `etc/inject.conf` 注入；避免解除安全守护排除；为激活态伪造单列决策 |
| `fairplayd.H2` / FairPlayIOKit 缺失 | App Store 卡 LOADING 或安装失败 | 在 Phase 4 前单独审计；保留 `inject_fairplay` 诊断 |
| Apple CDN/资产/服务变动 | APNs/NAC/FairPlay 失效 | 版本+哈希固定、失败关闭、按需更新适配；不把偏移当永久 |
| Apple 账号风控/5 台授权/ToS/DRM | 账号受限、法律/合规风险 | 只用测试账号；提示用户；不公开分发 Apple 资产；法律审查 |
| GPL/APSL 混用 | 许可证违规 | 独立 GPL 源码包；内核不链接 GPL；保留 SPDX/NOTICE |
| 系统稳定性/安全面过大 | 崩溃、卡死、恢复困难 | 拆分单文件、最小注入范围、安全模式、回退开关、逐阶段验收 |
| 维护成本 | 每次 K90 更新需重编/回归 | 版本化补丁、兼容矩阵、构建流水线、旧版本回退 |

## 6. 当前不做的事

- 不实现 NX789J 的 HFSX/FPFS 兼容、NFC/Apple Pay、Face ID/Touch ID 硬件 SEP 功能、ADP。
- 不将 `inject_store26.m` 直接放入 K90 主线或本仓库；只按模块移植。
- 不在 Phase 1 前购买/申请 Apple 开发者账户或公开分发任何 Apple 服务实现。
