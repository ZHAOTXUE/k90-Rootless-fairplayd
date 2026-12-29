# 脚本目录

**当前主路线是纯插件（GPL，`packages/userland/k90as-auth/`）。** 本目录目前只有一个不依赖 Xcode 的静态检查脚本；纯插件构建脚本在该包的 `build.sh`，需要 macOS + Xcode。内核路线的脚本仍为备选规划。

## 现有脚本

| 脚本 | 作用 | 运行环境 |
|---|---|---|
| [`check-k90-plugin.py`](check-k90-plugin.py) | 校验 K90 包的包名/版本/plist/filter/脚本语法/兼容矩阵声明；不编译、不测试 | Linux/macOS/WSL + Python 3 |

## 计划脚本（主路线：纯插件）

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

- 纯插件源码在 `packages/userland/k90as-auth/`（GPL-3.0，iAuth 0.7.0 fork）；其 `build.sh` 需要 macOS + Xcode，本机（Windows + WSL2）尚无 Xcode，**未构建**。
- `.github/workflows/build-k90-plugin.yml` 是未验证的 macOS CI 构建模板。
- Phase 0 的源码快照在仓库外的 `phase0/src/`，不纳入 Git。
- 内核路线（含本目录规划的内核/镜像脚本）降为备选，不继续投入。
