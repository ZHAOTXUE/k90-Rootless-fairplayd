# 04 许可证与合规边界

本页是工程边界，不构成法律意见。公开发布、收费分发或大规模使用前，应请熟悉 Apple 服务条款、DRM 与开源许可证的专业人士复核。

## 1. 许可证清单

| 组件 / 材料 | 来源 | 许可证 | 使用方式与义务 |
|---|---|---|---|
| 本项目原创文档、构建脚本、骨架 | 本仓库 | MIT | 保留版权与许可声明 |
| K90 顶层/用户态代码 | `iola1999/hackios-redmi-k90-annibale` | MIT | 复制/改写时保留版权与许可；K90 主线不因本项目改变 |
| K90 内核 | `hackios-xnu-kernel-redmi-k90-annibale` | APSL-2.0 | 修改 XNU 衍生部分按 APSL；保留 Apple 版权与许可证 |
| NX789J 用户态（`inject_store26.m`、`inject_fp26.c`、`redwood_*`、`rw_apns_crypto.h` 等） | GIT-LINCC/nx789j-hakios-ios26 | GPL-3.0-or-later | 以独立程序/库/源码包提供；保留 SPDX/版权/上游链接；分发二进制时提供对应源码 |
| NX789J 仓库脚本/文档 | 同上 | MPL-2.0（文件级） | 保留 MPL 声明与原作者；与 GPL 组合时不能删除 MPL 归属 |
| NX789J XNU 补丁（`patches/xnu-12377/`，除明确 MIT 文件外） | 同上 | APSL-2.0 | 只进入内核补丁集，不进入 GPL 用户态源码包 |
| `HakiosFairPlayCore.h`、`hakios_fairplay.c` | 同上 | MIT | 可进入内核；保留 MIT 头和署名 |
| `apple-auth` | apple-auth/apple-auth | MIT | 保留版权/许可 |
| `appleseum` 协议常量/设计 | hyperion-cs/appleseum | Apache-2.0 | 保留 NOTICE/归属；NX789J 的 `redwood_fp_enroll*` 标注 GPL，按 NX789J 的声明处理 |
| `iauth`（NAC/退登设计） | tiann/iauth | GPL-3.0-or-later | 只在 GPL 用户态中出现；保留署名 |
| `iOSStore` 子集 | WindySha/iOSStore | MIT | 保留版权/许可 |
| Unicorn 2.1.1（W^X 补丁） | unicorn-engine/unicorn | GPL-2.0-or-later | 只在独立 GPL 进程中链接；提供 Unicorn 与补丁源码 |
| MbedTLS | 见 NX789J 构建 | Apache-2.0（以版本为准） | 保留许可/归属；核对实际版本 |
| Procursus / Sileo / Irisin / OwnGoal / ElleKit | 各自上游 | 各自许可证 | 通过 Rootless 包管理安装；本项目不重新分发其全部内容 |
| Apple CDN 资产（`AppleAccount`、`apsd`、CoreFP 等） | Apple | Apple 专有，仓库不包含 | 运行时按需下载并校验；不写入仓库/Release；服务条款与合规风险由使用者承担 |
| Apple IPSW / iOS 系统文件 | Apple | Apple 专有 | 不随项目分发；使用者自备 |

## 2. 隔离规则（强制）

1. **内核（APSL-2.0）中不得链接或混入 GPL 代码。** NX789J 的 GPL 用户态只能以独立进程/包存在；不能把 `inject_store26`、`redwood_nacd`、Unicorn 等静态/动态链接进内核。
2. **GPL 用户态单独提供源码。** 每个 GPL `.deb` 发布时同时提供对应源码包（包含所用 Unicorn 补丁、iauth 衍生和构建脚本），并在包描述与仓库根目录写明来源。
3. **保留 NX789J 与 K90 的署名。** 不能删除每个文件的 `SPDX-License-Identifier`、版权行、`Upstream:` 链接；README/NOTICE 中列出上游。
4. **不把 NX789J 的 `inject_store26.m` 整文件改个名字。** 拆分移植时保留来源说明，避免隐性署名丢失。
5. **不将本项目的补丁提交到 K90 主线当作官方功能。** 本项目是独立扩展；K90 主线当前明确不纳入 Apple 二进制和 FairPlay 解密逻辑。
6. **GPL 与 APSL 的边界需要构建时检查。** 发布前扫描内核二进制/模块、用户态包的链接关系与源码清单；有疑问时停止发布。

## 3. Apple 服务、DRM 与账号风险

- **FairPlay / App Store**：FairPlay 自动授权、App Store 下载解密和内核按页解密属于非官方 DRM 相关实现。Apple 的服务条款和当地法律可能限制此类使用；公开分发可能带来法律/合规风险。本项目不提供法律结论。
- **Apple ID / iCloud**：自动授权会占用 Apple ID 的 **5 台电脑授权**之一；账号设备列表会出现合成的 Mac 记录。短时频繁退登/重登可能触发 Apple 安全风控。只使用专用测试 Apple ID；不要用主账号。
- **APNs**：端侧以合成 Mac 身份调用 Apple `apsd` 签名器申请真实证书；依赖 Apple 固定版本资产和 `albert.apple.com` 的行为，可能随时失效或被 Apple 限制。
- **2FA**：NX789J 最新 `main` 的免 SEP 自充 2FA 受信任设备（`akid`/`akd` 的验证码推导与本地端点）超出 K90 12-27 评审覆盖范围；仅作为待评估功能，不默认开启。它可能进一步放大账号安全与风控风险。
- **无 SEP 限制**：只能做标准数据保护（non-ADP）；不支持 Apple Pay、设备硬件绑定的端到端数据保护、Apple Intelligence 等需要 SEP/ANE 的能力。
- **不发布凭据**：`credential.bin`、`.cred`、APNs `.p12`、Apple ID token、ADI、NAC 签名材料、带个人信息的日志永远不进 Git/Release/测试报告。

## 4. 仓库与数据卫生

- 不提交本机绝对路径、序列号、IMEI/IMSI/ICCID、Android ID、MAC、Wi-Fi 名称、Apple ID、内网地址、hostname 或带 token 的请求日志。
- 测试证据只保留脱敏摘要、计数器和哈希；原始日志留在本地。
- 示例配置使用占位符；真实设备参数通过本地配置或环境变量注入。
- 公开 Sileo 源只放包的索引与二进制/源码包说明，不放 Apple 二进制或本地账号数据。

## 5. K90 主线边界

K90 12-27 评审的结论是：完整 Apple ID/iCloud/App Store 方案**当前不合入 K90 主干**，应作为可选外置无根扩展包参考，并明确 GPL/APSL 隔离。本项目的 `Phase 0` 设计遵循该结论：

- 不修改 K90 官方 Release；
- 不把 GPL 组件放进 K90 的 MIT 用户态仓库；
- 不把 Apple 二进制加入 K90 发布包；
- 不把“激活态伪造/关闭 BAA”变成 K90 主线或默认行为；若最终需要，在独立项目中作为显式、可回退的例外并记录理由。

## 6. 发布前检查清单

- [ ] 每个 GPL 二进制都有对应源码包与完整构建脚本；
- [ ] 内核补丁集不含 GPL；用户态包不含 APSL 内核代码；
- [ ] 所有移植文件保留 SPDX/版权/Upstream；
- [ ] README/NOTICE 致谢完整；
- [ ] 仓库中没有 Apple 二进制、IPSW、凭据、token、序列号、IMEI、MAC；
- [ ] 日志和测试报告已脱敏；
- [ ] 明确了支持的 K90 版本、镜像哈希、回退方式和已知限制；
- [ ] 已告知使用者 Apple 服务条款、5 台授权上限、账号风险和 non-ADP 限制；
- [ ] 已完成一次回退演练。
