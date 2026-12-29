# 用户态包目录

> **2026-12-29 路线更新**：当前主路线是纯 Rootless/Sileo 插件（不需要内核改造），以 [tiann/iauth](https://github.com/tiann/iauth) 0.7.0 为基线，并计划补上端侧 FairPlay 凭证生成与离线解密。原 NX789J 派生方案保留为备选；整体评估见 [docs/route-pure-plugin.md](../../docs/route-pure-plugin.md)。

**状态：已有第一轮静态移植源码，但尚无 `.deb` 或构建产物。** 当前源码在 [`k90as-auth/`](k90as-auth/)，说明见 [K90-PORTING.md](k90as-auth/K90-PORTING.md)。

## 当前包

| 包 | 来源/组件 | 许可证 | 状态 |
|---|---|---|---|
| `dev.k90as.appleauth`（0.7.0-k90.0） | iAuth 0.7.0 fork：`AuthCompat.dylib`、`idroid-anisetted`、`idroid-nacd`、`idroid-fairplayd`、importer | GPL-3.0 | 源码已适配；**未构建、未安装** |
| 端侧 FairPlay 自充（待定） | 参考 NX789J `redwood_fp_enroll`/`appleseum` 或等价实现；接入 `idroid-fairplayd` 凭证库 | GPL-3.0 | 未开始 |
| APNs（可选，待定） | NX789J `redwood_nacd`/`rw_apns_crypto` 类用户态；不涉及内核 | GPL-3.0 | 未开始，iAuth 当前不含独立 APNs |

## 安装位置（计划）

- Rootless 前缀：`/private/var/annibale-jb/procursus`，通过 `/var/jb` 访问。
- Tweak：`/var/jb/usr/lib/TweakInject/AuthCompat.dylib` + `.plist`，由 K90 的 `libannibale-tweaks` + ElleKit 加载；需要 K90 控制开启 Rootless、安装 ElleKit、开启插件注入。
- 守护进程：`/var/jb/Library/LaunchDaemons/dev.idroid.ext.{anisetted,nacd,fairplayd}.plist`；K90 的 launchd 不读该目录，须由 `annibale_jb_daemons`（`/private/var/annibale-settings/jb-daemons.enabled`）允许并启动。安全模式/停用 `/var/jb` 时跳过。
- 状态：iAuth 当前使用 `<jbroot>/var/db/idroid-auth/`（封装的 `idroid_jbpath`）；K90 上是否改到独立状态目录待定。

## 注入与缺口

- K90 硬排除 `installd`、`mobileactivationd`；本 fork 已把这两个目标从 `AuthCompat.plist` 移除，但尚未验证 Apple ID 登录/App Store 安装是否依赖它们，也未找到替代注入方案。
- `idroid-fairplayd` 目前只支持导入的 `.fpauth` 或 16 字节凭证；**不能自生成**。端侧 FairPlay 自充是下一步最重要缺口。
- 不注入 `securityd`；不修改 K90 主线；不把 GPL 代码链接进内核。
- 不把 Apple 二进制、IPSW、凭证或带 token 的日志放进包/仓库。

## 发布前置

- 给出 `.deb` 的 SHA-256、依赖、支持的 K90 版本与对应源码包；
- 通过 [docs/phase0/05-test-and-acceptance.md](../../docs/phase0/05-test-and-acceptance.md) 的阶段门槛（纯插件项），并更新 `compat/k90-v0.3.11.json`；
- 在测试 Apple ID、专用测试机与可回退状态下验证。
