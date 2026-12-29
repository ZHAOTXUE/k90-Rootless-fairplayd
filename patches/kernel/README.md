# 内核补丁目录

> **2026-12-29 路线更新**：当前主路线是纯插件（不修改内核/`boot_a`），本目录降为**可选备选**；只有需要 NX789J 式“原始签名/密文不变的内核按页透明解密”时才推进。纯插件路线见 [docs/route-pure-plugin.md](../../docs/route-pure-plugin.md)。

**Phase 0：此目录尚无补丁。** 这里只定义将来的补丁组织与边界。

## 计划内容

| 补丁组 | 来源 | 许可证 | 目标 |
|---|---|---|---|
| `hakios-fp` | NX789J `HakiosFairPlayCore.h`、`hakios_fairplay.c`、`vm-apple-protect-decrypt-err.patch` | MIT（核心）+ APSL-2.0（XNU 补丁） | `/dev/hakios_fp`、`apple_protect_pager` 按页解密 |
| `app-store-parity` | NX789J `app-stock-parity-w57c/w57d`、`vfs-hide-jb-apps` | APSL-2.0 | `CS_VALIDATION_CATEGORY_APP_STORE`、AMFI/MiniSandbox、VFS/挂载/端口/IOKit 隔离 |
| `k90-merge` | 本项目 | 跟随 K90 内核（APSL-2.0） | 与 K90 RootHide、现有 MiniAMFI/MiniSandbox、`kern.exec_inject`、APFS 路径合并 |

## 约束

- 以 K90 `v0.3.11`（内核 `daf2267c…`）为基线；每个 K90 版本单独基于该版本内核重放，不能跨版本套用。
- 不得把 GPL 用户态代码/符号带入内核；GPL 组件只能独立进程。
- 不覆盖 K90 的 RootHide/AMFI/MiniSandbox 整文件；先做差异合并，保留 K90 原有行为。
- 不移植 HFSX/FPFS；不引入 NX789J 的设备专用驱动。
- 保留 NX789J/Apple 版权、SPDX 与来源说明。
- 每个补丁组应带：目标文件、依赖的 K90 版本、应用顺序、构建/测试方法、回退方式。

## 预计文件名

```
series
0001-*.patch / 0002-*.patch ...
added/...（从 NX789J 移植的新文件）
```

Phase 1 落地后，这里应能通过 K90 源码树的应用脚本一键重放，并在 macOS + Xcode 中构建。当前没有可编译产物。
