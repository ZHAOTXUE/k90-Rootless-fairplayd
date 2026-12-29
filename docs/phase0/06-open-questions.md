# 06 待决策问题

这些问题会决定项目是否/如何进入 Phase 1。未确认前，默认保持「只做源码审查、不刷机、不安装」。

## Q1. 构建环境（阻塞 Phase 1）

**问题**：K90 内核和 arm64e 用户态需要 macOS + Xcode；当前主机是 Windows + WSL2。

**选项**：

- A. 使用一台 Apple Silicon Mac（安装当前 Xcode、iOS 26 SDK）；
- B. 使用云端 macOS 构建机/CI（macOS arm64 runner）；
- C. 由有 Mac 的协作者构建，本项目只维护补丁、清单和测试脚本。

**建议**：先确认 A 或 B；没有构建资源，Phase 1 无法产出任何可测试镜像。

## Q2. 范围与阶段

**问题**：是否按 [03](03-porting-plan.md) 的 Phase 1→5 全做，还是先做最小闭环。

**选项**：

- A. 先做内核支持（Phase 1），验证稳定后再做 Apple ID/iCloud；
- B. 直接做 Apple ID/iCloud（Phase 2），APNs/App Store 后续；
- C. 优先 APNs 或 App Store（各依赖不同前置）；
- D. 完整链路一次性推进（风险最高，不建议）。

**建议**：A → 2 → 3 → 4；每阶段通过验收门槛再继续。

## Q3. 交付与启用方式

**问题**：用户是否接受「非官方 boot 镜像 + Rootless/Sileo 包」以及启用 Rootless、Tweak 注入和第三方 LaunchDaemons。

- 内核支持必须刷 `boot_a`（非官方镜像）；无法只靠 Sileo 包提供 `/dev/hakios_fp`。
- 用户态包需要 Rootless 前缀、ElleKit、`tweaks.enabled` 和 `annibale_jb_daemons` 允许列表；安全模式会跳过。
- 也可以把全部用户态塞进单一 boot 镜像，但维护和 GPL 源码义务更重。

**建议**：内核镜像与用户态包分离；保留官方镜像回退。

## Q4. 身份与账号策略

**问题**：是否接受 NX789J 的合成设备身份与账号影响。

- 软 ADI、NAC、APNs 会使用合成 Mac/iPhone 身份（如 `Mac14,2`/`MacBookPro13,3`）；
- FairPlay 自动授权会占用 Apple ID 的 5 台电脑授权；设备列表会出现虚拟 Mac；
- 2FA 自充、频繁退登/重登有账号风控风险；
- 仅支持 non-ADP；不支持 Apple Pay/Face ID/硬件 SEP 密钥。

**选项**：A. 使用专用测试 Apple ID 接受上述风险；B. 只使用用户自有 Mac 一次性签发身份（不满足“零 Mac”目标）；C. 不推进需要合成身份的模块。

**建议**：A，且只用测试账号、不公开分发凭据/日志、出现风控立即停止。

## Q5. K90 排除列表与激活态

**问题**：NX789J 需要注入 `installd`（FairPlay 安装）和 `mobileactivationd`（激活态），两者都在 K90 Tweak 硬排除列表中。

**选项**：

- A. 为两者在 `etc/inject.conf` 增加**专用最小注入库**，不改变普通 Tweak 加载器的排除策略；
- B. 调整 Tweak 排除列表（风险较高，影响系统恢复通道）；
- C. 不注入 `mobileactivationd`，接受/抑制激活弹窗的替代方案；只对 `installd` 做专用注入；
- D. 不注入 `installd`，放弃原版 App Store 安装链。

**建议**：A/C 组合；严格记录注入目标、回退开关和安全模式行为，不触碰 `securityd` 等核心守护进程。

## Q6. `fairplayd` / FairPlayIOKit 的解决方式

**问题**：K90 当前 `fairplayd.H2` 因缺 FairPlayIOKit user client 快速退出；`/dev/hakios_fp` 是否足以让 App Store 工作尚未在 K90 验证。

**选项**：审计 NX789J 的 `fairplayd`/XPC 旁路（`scripts/fairplay/prepare_arm64e_relay.py`、`rw_store_is_blocked_fairplay_xpc`），决定复刻旁路、补 IOKit 用户客户端，还是其他方案。

**建议**：Phase 4 前单独立项审计；先做只读诊断，不把“内核有 `/dev/hakios_fp`”当作 App Store 可用的充分条件。

## Q7. 合规与公开范围

**问题**：项目是仅本地/小范围实验，还是公开仓库/公开 Sileo 源？

- Apple DRM/服务条款、5 台授权、合成身份、2FA 自充都存在合规和账号风险；
- 公开项目不得包含 Apple 二进制、IPSA、凭据或带个人信息日志；
- GPL 组件必须提供源码；仓库命名和 README 不能暗示 Apple/小米/高通官方授权。

**建议**：先本地/小范围；公开前完成许可证与法律审查；不发布 Apple 资产。

## Q8. 上游沟通与命名

- 是否告知/致谢 GIT-LINCC 与 iola1999 并保持独立命名（如 `k90-apple-services`）；
- 是否向 K90 主线提交仅内核 App Store 兼容性部分（非 DRM）作为可选改进；
- 是否与 NX789J 上游同步修复（避免重复造轮子）。

**建议**：先致谢并保持独立；非 DRM 的内核 App Store 兼容性可单独与 K90 上游讨论，但不要在未验证前提交。

## Q9. 测试设备与备份

- 是否继续使用当前这台 K90 测试，还是使用备用机；
- 是否允许在测试账号上验证 App Store 下载/推送；
- 是否保留现有 100 GiB 小米备份和 57.86 GiB `sdcard.tar` 直到全链路稳定。

**建议**：继续使用当前机但保留完整备份；测试账号独立；官方镜像和备份至少保留到 Phase 4 验收结束。

## Q10. 2FA 自充与安全审查

- NX789J 最新 `main` 的 2FA 自充（`akd` 钩子 + `GET /login_code`）不在 K90 12-27 评审中；
- 它引入新的本地 HTTP 端点和账号信任设备逻辑，需要独立威胁建模（仅回环、无日志、可熔断、随机数/时间窗口、速率限制）；
- 是否纳入项目，以及是否默认关闭。

**建议**：Phase 5 再评估；默认关闭；不纳入首个公开版本。

## 解锁顺序

1. 先回答 **Q1 构建环境**；否则其他都只能停留在文档。
2. 再确认 **Q2 范围**、**Q3 交付方式**、**Q4 账号策略**。
3. Phase 1 做完后再针对 **Q5/Q6** 做真机决策；**Q7/Q8** 在首次公开发布前完成。
