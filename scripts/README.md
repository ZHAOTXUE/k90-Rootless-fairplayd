# 脚本目录

**Phase 0：尚无构建或发布脚本。** 这里只列出计划中的入口和约束。

## 计划脚本

| 脚本 | 作用 | 运行环境 |
|---|---|---|
| `verify-baseline` | 校验 K90/NX789J/Apple CDN 资产版本与哈希 | 任意 Python 环境（Apple 资产需网络） |
| `apply-kernel-patches` | 把 `patches/kernel/` 重放到固定 K90 内核源码 | Linux/macOS |
| `build-kernel` | `xnu26/apply.sh`、`build-macos.sh` 等 | **macOS + Xcode** |
| `build-boot-image` | 生成非官方 `boot-ios.img` 变体并写哈希 | Linux/macOS（封装可 Python；内核需先构建） |
| `build-userland` | 编译 arm64e 库与守护进程 | **macOS + Xcode** |
| `make-debs` / `make-source-archive` | 生成 Rootless 包与 GPL 源码包 | Linux/macOS |
| `release-manifest` | 更新 `compat/k90-vX.Y.Z.json` 与发布记录 | 任意 |

## 现状

- 当前项目目录只包含文档/骨架；没有脚本实现。
- Phase 0 的源码快照在仓库外的 `phase0/src/`，不纳入 Git。
- 当前主机没有 Xcode；Phase 1 之前必须落实 macOS 构建资源（见 [06-open-questions](../docs/phase0/06-open-questions.md)）。
- 任何会写手机/刷机的脚本都必须要求显式确认，并默认只操作 `boot_a`；不得自动改 GPT 或数据卷。
