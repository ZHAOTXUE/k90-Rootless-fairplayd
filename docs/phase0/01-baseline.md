# 01 源码基线与构建环境

## 1. 版本固定

Phase 0 以 2026-12-29 的源码为准，所有结论都对应下表中的 commit。

| 对象 | 版本 / commit | 说明 |
|---|---|---|
| K90 顶层仓库 | `v0.3.11`，`ba00e9b196d83e02baa6c55f9086a4153fb92d53` | 独立项目的最小基线；不要跨版本直接套用补丁 |
| K90 内核 | `daf2267c416934b8ab435173d9bc92c19331e5e8` | `hackios-xnu-kernel` 的 `k90-port` |
| K90 用户态 | `5b29b509a979ef0568d2f70d51c73580ba8e8a07` | `hackios-xnu-userland` 的 `k90-port` |
| TrollStore | `a9c3daf68c9b353ed3d8ff08c7750c3d5d431679` | 本轮不涉及 |
| iOS / XNU | iOS 26.6.2（`23G90`）/ XNU `12377.121.6` | 与 NX789J 参考相同 |
| NX789J 参考 | `64426ec1a394995c97f447dc77f98b1e6725e902`（`main`，2026-12-28） | 比 K90 12-27 评审的 `ddd2fa2` 更新；包含 2FA 等后续提交 |
| iauth 参考 | 提交 `9e2a1e3f65109132607d7872d89264aed7c1cbf9`，release `v0.7.0`（2026-12-28），GPL-3.0 | 纯插件路线的参考包；目标 iDroid/iOS 27.2.1，不是 K90 现成包 |

K90 `v0.3.11` 的 `manifest.json` 记录了上述 K90 commit；NX789J 的 `README.md`/`NOTICE` 说明了分层许可证与 AI 辅助文档的局限。

## 2. 源码快照

2026-12-29 从 GitHub 拉取的源码 tarball 及其 SHA-256 如下。tarball 由 GitHub 动态生成，**commit 是权威标识**；哈希用于确认本地快照没有被调包。

| 快照 | 来源 | 字节 | SHA-256 |
|---|---|---|---|
| `k90-kernel.tgz` | K90 内核 commit `daf2267c…` | 4,379,233 | `3ff222419aabfbf4ee5b9e4ed8d07c19f92033bd9808af1292d73b637ea5d975` |
| `k90-userland.tgz` | K90 用户态 commit `5b29b509…` | 3,304,953 | `96faaa14ebd0726f05ac953b0cfeebc4f11a66e6a49dcfd1764d9535bd30df79` |
| `k90-top.tgz` | K90 顶层 `v0.3.11` | 4,042,458 | `da0deaf78e3230b588649d107e8d5d72b3ac46bcbef5389aacc50307d811e82a` |
| `nx789j.tgz` | NX789J `main` `64426ec1…` | 12,263,783 | `5963ce8458bb22a801d4748b0d10380cc5408194d62112c0e7b65205d0c10c65` |

Phase 0 的本地分析快照位于 `phase0/src/`（在项目仓库之外，不纳入 Git）；对应的解包目录为 `k90-kernel/`、`k90-userland/`、`k90-top/`、`nx789j/`。

## 3. K90 参考文档

- K90 专项评审：[`docs/analysis/2026-12-27-nx789j-zero-vm-apple-services-review.md`](https://github.com/iola1999/hackios-redmi-k90-annibale/blob/v0.3.11/docs/analysis/2026-12-27-nx789j-zero-vm-apple-services-review.md)。该评审基于 NX789J 2026-12-26 的 `ddd2fa2`（`v77`/`v78`），未覆盖之后 2FA 与 CoreDAV 等提交。
- K90 当前支持状态：[`README.md`](https://github.com/iola1999/hackios-redmi-k90-annibale/blob/v0.3.11/README.md) 明确把「App Store 与 FairPlay」列为❌不支持；应用安装只支持 TrollStore 导入已解密 `.ipa`/`.tipa`。
- K90 的 Rootless、Tweak 与安全模式设计：[`docs/plan/2026-12-27-control-app-rootless-and-settings-expansion.md`](https://github.com/iola1999/hackios-redmi-k90-annibale/blob/v0.3.11/docs/plan/2026-12-27-control-app-rootless-and-settings-expansion.md)。
- K90 的 APNs 本机化设计：[`docs/plan/2026-12-25-apns-design.md`](https://github.com/iola1999/hackios-redmi-k90-annibale/blob/v0.3.11/docs/plan/2026-12-25-apns-design.md)。该稿形成于 12-25，12-27 评审已重新打开其中「无 SEP 不能本机签发」的前提。
- K90 的 FairPlay 调研：[`docs/analysis/2026-11-27-fairplay-appstore-feasibility.md`](https://github.com/iola1999/hackios-redmi-k90-annibale/blob/v0.3.11/docs/analysis/2026-11-27-fairplay-appstore-feasibility.md)。

## 4. 当前设备的基线布局

K90 测试机已安装 `v0.3.11`，保持以下基线不变：

- 活动槽布局：iOS 在 `a`、Android 在 `b`；
- LUN 0：`userdata` 333.238 GiB、`darwin` 16 GiB、`darwin_var` 127.969 GiB、`darwin_nvram` 32 MiB；
- 本机保留官方 `v0.3.11` 的 `boot-ios.img` 作回退；任何实验镜像只允许写 `boot_a`，不得动 GPT 或其他分区，除非另行确认。

这些是测试机条件，不是项目的通用安装器假设。兼容矩阵只记录经过构建和验证的版本。

## 5. 构建环境

K90 的 [`docs/development.md`](https://github.com/iola1999/hackios-redmi-k90-annibale/blob/v0.3.11/docs/development.md) 要求：

| 产物 | 依赖 |
|---|---|
| XNU 12377 与内核驱动 | macOS + Xcode（`xnu26/build-macos.sh`） |
| arm64e 用户态、注入库、Metal 驱动 | macOS + Xcode（Apple clang；`userland/build.sh`） |
| 启动卷 `flashboot.apfs` 与签名 | Xcode 的 `ld`、`codesign` |
| UEFI / Mesa / 部分宿主机工具 | Docker；GPL 的 `apfsprogs` 只在宿主机侧构建 |
| 根盘合并、boot 镜像封装、分区表工具 | Python，可在 Linux/macOS 运行 |

**当前项目主机是 Windows + WSL2，没有 Xcode**。因此 Phase 0 只做静态分析；Phase 1 之前必须落实以下至少一种构建资源：

1. 一台 Apple Silicon Mac（安装当前 Xcode 与 iOS 26 SDK）；
2. 云端 macOS 构建机或 CI（需确认 arm64 runner、Xcode 版本和 iOS SDK 访问权）；
3. 由有 Mac 的协作者构建，本项目只维护补丁、清单和测试脚本。

该选择会影响可复现性和发布节奏，已列入 [06-open-questions.md](06-open-questions.md)。

## 6. 每个 K90 版本的适配规则

- 每次只对一个固定的 K90 tag 建立兼容项，记录顶层/内核/用户态 commit、NX789J 参考 commit、内核补丁版本、用户态包版本和产物 SHA-256。
- 不把未验证的补丁直接滚动到新版 K90；每个版本都重新构建、运行测试矩阵并更新 `compat/k90-vX.Y.Z.json`。
- 旧版本镜像和包保留，直到新版本通过回退与稳定性测试。
- Apple CDN 资产（如 macOS 27.0.1 `26A434` 的 `AppleAccount`/`apsd`）单独按版本和 SHA-256 固定；苹果改动后按新资产重新验证，不把旧偏移硬编码为永久有效。
