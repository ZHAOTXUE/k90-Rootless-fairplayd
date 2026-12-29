# 用户态包目录

> **2026-12-29 路线更新**：当前主路线是纯 Rootless/Sileo 插件（不需要内核改造），参考 [tiann/iauth](https://github.com/tiann/iauth) 0.7.0 的包结构，并补充端侧 FairPlay 凭证生成与离线解密。下表原 NX789J 派生的包规划保留为备选；纯插件包规划见 [docs/route-pure-plugin.md](../../docs/route-pure-plugin.md)。

**Phase 0：此目录尚无 `.deb`、源码或构建产物。** 这里只定义将来的 GPL 用户态包结构。

## 计划包

| 包（暂定） | 组件 | 许可证 | 对应能力 |
|---|---|---|---|
| `k90as-anisetted` | `redwood_anisetted` 适配 + 配置/启动脚本 | GPL-3.0-or-later | 软 ADI/Anisette、`127.0.0.1:6969`、2FA 验证码端点（若启用） |
| `k90as-nacd` | `redwood_nacd` + `rw_apns_crypto.h` + Unicorn/AppleAccount/apsd 适配 | GPL-3.0-or-later | NAC 签名、APNs 身份签发/续签 |
| `k90as-fpenroll` | `redwood_fp_enroll` + `appleseum` 适配 | GPL-3.0-or-later | FairPlay 自动授权/凭据落盘 |
| `k90as-storehooks` | 从 `inject_store26.m` 拆分的 App Store/AuthKit/iCloud 钩子库 | GPL-3.0-or-later | App Store、Apple ID、iCloud、设置页退登 |
| `k90as-fphooks` | `inject_fp26.c` 拆分的 FairPlay 安装钩子 | GPL-3.0-or-later | `installd` 等安装链；需专用注入路径 |
| `k90as-source` | 上述源码与 Unicorn/iauth 等依赖的源码归档 | GPL-3.0-or-later | 随二进制发布，满足 GPL 源码义务 |

## 计划安装位置

- Rootless 前缀：`/private/var/annibale-jb/procursus`，通过 `/var/jb` 访问（由 K90 的 `annibale-settingsd` 维护）。
- Tweak：`/var/jb/usr/lib/TweakInject`，由 `libannibale-tweaks.dylib` + ElleKit 加载；需要用户开启插件注入并安装 ElleKit。
- 守护进程：`/var/jb/Library/LaunchDaemons`；K90 的 iOS launchd 不直接读取此目录，需 `annibale_jb_daemons` 的用户允许列表（`/private/var/annibale-settings/jb-daemons.enabled`）才能启动。安全模式/停用 `/var/jb` 时跳过。
- 持久状态：计划使用 `/private/var/annibale-apple/`（名称待定）存放 ADI、NAC、APNs/凭证；不放仓库、不放共享目录。APNs 证书按 NX789J 经验落在 `apsd` 可读的沙箱路径或回退路径（`0600 mobile:mobile`）。

## 注入约束

- 普通目标优先用 Tweak 机制（`kern.exec_inject` + `libannibale-tweaks`），但 `installd`、`mobileactivationd` 在 K90 硬排除列表中；它们必须通过 `etc/inject.conf` 的专用注入库，或先调整策略/决策。
- 不把 `inject_store26.m` 作为单文件包；按 `App Store / AuthKit / iCloud / APNs / 2FA / 设置页` 拆分，单文件保持可审查规模。
- 所有钩子必须有明确作用域（域名/类/进程）、失败回退和不影响原系统功能的开关。
- 不链接 GPL 组件到内核；不把 Apple 二进制打进包。

## 发布前置

- 给出每个 `.deb` 的 SHA-256、依赖、支持的 K90 版本；
- 同时发布对应 GPL 源码包；
- 通过 [docs/phase0/05-test-and-acceptance.md](../../docs/phase0/05-test-and-acceptance.md) 的阶段门槛；
- 更新 `compat/k90-vX.Y.Z.json`。
