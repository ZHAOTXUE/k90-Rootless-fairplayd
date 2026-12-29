# NOTICE

K90 Apple Services 是非官方独立研究项目，与 Apple Inc.、Xiaomi / REDMI、Qualcomm 及 NX789J / K90 上游作者没有隶属或背书关系。

**当前状态说明**：本仓库包含原创文档、骨架、许可证文本；`packages/userland/k90as-auth/` 下 **GPL-3.0 的 tiann/iauth 0.7.0 派生源码**（保留上游 LICENSE、版权和署名）；以及 `packages/userland/k90as-auth/src/fp_enroll/` 下从 NX789J（commit `64426ec1`）复制的 **FairPlay 机器授权核心**（GPL-3.0，协议常量来自 appleseum Apache-2.0）。尚未复制 NX789J 的其余源码、Apple 二进制或设备固件。

## 参考项目与许可证

| 来源 | 用途 | 许可证 |
|---|---|---|
| [GIT-LINCC/nx789j-hakios-ios26](https://github.com/GIT-LINCC/nx789j-hakios-ios26) | FairPlay/Kernel 解密、Anisette/ADI、NAC、APNs 自签、App Store 注入与跨机型适配方案；`userland/` 用户态与 `scripts/fairplay`、`scripts/apns` | 用户态与 FairPlay/APNs 工具：GPL-3.0-or-later；XNU 衍生补丁：APSL-2.0；`HakiosFairPlayCore.h`、`hakios_fairplay.c`：MIT；仓库级脚本/文档：MPL-2.0；另含第三方组件（见下） |
| [iola1999/hackios-redmi-k90-annibale](https://github.com/iola1999/hackios-redmi-k90-annibale) | K90 基线、注入框架、Rootless/Tweak/LaunchDaemon 机制、S12 `sapd` 先例、K90 专项评审 | 顶层/用户态：MIT；内核：APSL-2.0 |
| [apple-auth/apple-auth](https://github.com/apple-auth/apple-auth) | 纯软件 Anisette/ADI | MIT |
| [hyperion-cs/appleseum](https://github.com/hyperion-cs/appleseum) | FairPlay type-2 机器授权、keybag/SC Info 解包协议与常量 | Apache-2.0 |
| [tiann/iauth](https://github.com/tiann/iauth) | Apple ID/iCloud/App Store Rootless 插件框架、本地 Anisette（KBSYNC/SAP-200）、NAC、离线 FairPlay 解密与设置页退登；本项目纯插件路线的主要参考（v0.7.0，GPL-3.0） | GPL-3.0-or-later |
| [WindySha/iOSStore](https://github.com/WindySha/iOSStore) | HTTP Range/AEA/APFS/dyld 缓存抽取与 Mach-O shim | MIT |
| [unicorn-engine/unicorn](https://github.com/unicorn-engine/unicorn) | 端侧 arm64 模拟执行 NAC/APNs 签名器 | GPL-2.0-or-later |
| MbedTLS | FairPlay 自动授权中的密码学原语（NX789J 使用） | Apache-2.0（以实际引入版本的许可证为准） |
| [Procursus](https://github.com/ProcursusTeam/Procursus) / Sileo / Irisin / OwnGoal / ElleKit | K90 Rootless 软件源、包管理、RootHide 与 tweak 注入引擎 | 各自上游许可证 |
| [apple-oss-distributions/xnu](https://github.com/apple-oss-distributions/xnu) | XNU 12377 内核基线 | APSL-2.0 |

## 许可证隔离

- 本仓库原创文档、脚本和骨架：**MIT**，见 [LICENSE](LICENSE)。
- 后续内核补丁：遵循 K90 内核的 **APSL-2.0**；NX789J 的 `HakiosFairPlayCore.h` / `hakios_fairplay.c` 为 **MIT**，保留原始 SPDX 与署名。
- 后续 GPL 用户态组件：**GPL-3.0-or-later**，以独立进程/独立源码包发布，不链接进内核，也不混入 MIT 用户态仓库。
- GPL/APSL/MPL 的完整文本副本位于 [LICENSES/](LICENSES/)：
  - [APSL-2.0.txt](LICENSES/APSL-2.0.txt)
  - [GPL-3.0-or-later.txt](LICENSES/GPL-3.0-or-later.txt)
  - [MPL-2.0.txt](LICENSES/MPL-2.0.txt)
  - [MIT-K90-project.txt](LICENSES/MIT-K90-project.txt)

## 移植署名

后续复制或改写 NX789J、iauth 的代码/设计时，保留每个文件的 `SPDX-License-Identifier`、版权行与 `Upstream:` 链接，并在 README 中致谢 [GIT-LINCC/nx789j-hakios-ios26](https://github.com/GIT-LINCC/nx789j-hakios-ios26)、[iola1999/hackios-redmi-k90-annibale](https://github.com/iola1999/hackios-redmi-k90-annibale) 与 [tiann/iauth](https://github.com/tiann/iauth)（weishu）。社区 K90 插件 `K90 App Store 下载与解密` 0.7.0-k90.5（作者 xiaobai）及社区帖文仅作为路线证据，未复制其代码。NX789J 的 [NOTICE](https://github.com/GIT-LINCC/nx789j-hakios-ios26/blob/main/NOTICE) 给出了详细的分层许可与致谢要求。

## Apple 服务与二进制

- 仓库不存放、也不分发 Apple 的 `AppleAccount`、`apsd`、CoreFP、IPSW 或 FairPlay 密钥材料；后续实现如需这些资产，只能由使用者在自己的设备上按版本从 Apple 官方来源获取并校验 SHA-256。
- FairPlay、App Store、iCloud、Apple ID 2FA、APNs 证书签发与相关自动化属于非官方实验功能，涉及 Apple DRM 与服务条款；使用者应自行评估合规、账号封禁和 5 台电脑授权上限等风险。建议只使用专用测试 Apple ID。
- Apple、App Store、iCloud、APNs 是 Apple Inc. 的商标或服务；本项目不声称获得其授权。
