# 纯 Rootless 插件路线（2026-12-29 更新）

> 状态：路线评估与源码审查；**第一轮 K90 静态移植已开始**（见 [K90-PORTING.md](../packages/userland/k90as-auth/K90-PORTING.md)），但尚未在 K90 上构建、安装或测试任何纯插件方案。

> **2026-12-29 进展**：已将 `tiann/iauth` v0.7.0 导入 [`packages/userland/k90as-auth/`](../packages/userland/k90as-auth/)，完成第一轮 K90 适配：包名/版本改为 `dev.k90as.appleauth` / `0.7.0-k90.0`、最低系统改为 iOS 26.0、从 Tweak filter 移除 K90 硬排除的 `installd`/`mobileactivationd`、补充 K90 移植说明和未验证的 macOS CI 工作流。**尚未构建、未安装、未验证**；FairPlay 自充仍未实现。

## 1. 触发事实

用户提供的社区截图显示，已有 K90 插件 `K90 App Store 下载与解密`（版本 `0.7.0-k90.5`，作者 xiaobai）面向 `hackios-redmi-k90-annibale`（iOS 26.6.2）的 `/var/jb` Rootless 环境，描述包括：

- 本地 Anisette、KBSYNC、SAP-200 与 NAC 签名服务；
- 原生 iOS ADI 账户兼容；
- App Store 购买/下载钩子；
- **机内自生成 16 字节 FairPlay 凭证**，安装后自动离线解密；
- 无需外部 `.fpauth`、无需 Mac 或虚拟机，**不改内核与 root 只读卷**。

帖文还写明「感谢 iAuth 的开源代码」，并提示「目前还有一些小问题，等稳定再发」。截图本身是社区帖文，不是可复核的发布包；版本号 `0.7.0-k90.5` 与 `tiann/iauth` 的 `0.7.0` 相同，结合帖文致谢，**推测它是 iAuth 0.7.0 的 K90 适配版，并额外补上 FairPlay 凭证生成和离线解密**。这个推断需要源码或 deb 才能确认。

## 2. 这修正了 Phase 0 的哪条结论

Phase 0 03 节曾判断「App Store 原版加密应用必须依赖内核 `/dev/hakios_fp` 与 App Store 运行环境对齐」。该结论只适用于 NX789J 的**内核按页透明解密**方案：它要求磁盘保持原始 `cryptid=1` 密文、安装后不再改写 App，由内核缺页时解密。

纯插件路线用的是另一条路径：**下载/安装后离线解密**（可能同时重新签名或重装解密后的 IPA），不改内核、不改 root 只读卷。两种路径的目标不同：

| | NX789J 内核按页透明解密 | K90 纯插件离线解密 |
|---|---|---|
| 内核/启动镜像 | 需要自定义 `boot_a`，`/dev/hakios_fp`、App Store parity | **不需要**；不改 boot_a |
| 磁盘上的 App | 保留原始密文、Apple CMS、`cryptid=1` | 安装后二进制被解密（可能重签/重装） |
| App Store 下载/安装 | 依赖内核 + App Store 安装链 | App Store 下载钩子 + 安装后 daemon/处理 |
| 维护重点 | XNU 补丁、RootHide/AMFI/APFS 合并 | GPL 插件、iOS 26.6.2 私有 API 适配、凭证生成、离线解密 |
| 对 Mac 构建的依赖 | 内核 + arm64e 用户态都需要 Xcode | 仍需要 Xcode 构建 arm64e 插件；但**如果社区已发布可用 deb，则安装不需要 Mac** |

因此：**纯插件是当前主路线；内核镜像降为可选备选**（保留给“必须保留原始签名/密文”的场景）。之前的 XNU 源码级验证仍作为备选存档，不继续推进到内核镜像。

## 3. `tiann/iauth` 0.7.0 审查

来源：`https://github.com/tiann/iauth`，`main` 提交 `9e2a1e3f65109132607d7872d89264aed7c1cbf9`（2026-12-28），最新 release `v0.7.0`（2026-12-28）；许可证 **GPL-3.0**。

| 项目 | 事实 |
|---|---|
| 定位 | iDroid（iOS 27.2.1 on arm64 Android）的独立 Rootless Sileo 包 `dev.idroid.ext.appleauth`，不是 K90/iOS 26.6.2 的现成包 |
| 依赖 | `ellekit (>= 1.2)`；`iphoneos-arm64`（Rootless）；构建需 macOS + Xcode、cmake、git、curl、python3、adb |
| 包内容 | `AuthCompat.dylib`（TweakInject，arm64e）；`idroid-anisetted`、`idroid-nacd`、`idroid-fairplayd` 三个 LaunchDaemon；`AppleAuthImporter.app`（导入 `.fpauth`/16 字节凭证） |
| 代码规模 | `auth_compat.mm` 5,676 行；`idroid_anisetted.mm` 2,413 行；`idroid_fairplayd.mm` 1,703 行；`idroid_nacd.mm` 1,470 行；`idroid_importer.m` 1,062 行 |
| 能力 | Apple Account/iCloud 登录与 2FA、设置页退登、App Store 浏览/购买/下载、离线 FairPlay 解密（需用户导入凭证）、本地 Anisette（KBSYNC/SAP-200）与 NAC |
| **关键缺口** | README 明确：**iDroid 不能自行生成 FairPlay 凭证**；必须导入 Apple Silicon Mac 导出的 `.fpauth` 或越狱 iPhone 的 16 字节凭证，否则 `cryptid=1` 应用安装后无法启动 |
| 注入目标 | `AuthCompat.plist` 的 `Executables` 包含 `appstored`、`AppStore`、`accountsd`、`akd`、`Preference`、`apsd`、`cloudd`、`cdpd`、`ind`、`identityservicesd`、`familycircled`、**`installd`**、**`mobileactivationd`**、`amsaccountsd`、`itunesstored`、`storekitd` 等 |
| daemon 启动 | plist 放在 `/var/jb/Library/LaunchDaemons`，希望 launchd 加载；K90 的 launchd 不读该目录 |

### 3.1 对 K90 的直接含义

- **能复用的**：Rootless `/var/jb` 布局、ElleKit/TweakInject、`AuthCompat` 的 AuthKit/iCloud/Keychain/CDP/AMS/Store 钩子、本地 Anisette（含 KBSYNC/SAP-200）、NAC、离线 FairPlay 解密框架、importer app。GPL-3.0 与本项目的 GPL 用户态路线一致，保留署名即可。
- **不能直接装的**：它是 iOS 27.2.1/iDroid 的构建；K90 是 iOS 26.6.2，私有类/selector/服务名可能有差异。需要按 K90 基线移植并测试。
- **必须补的**：iAuth 不自生成 16 字节 FairPlay 凭证；K90 插件补上了这一点。候选来源是 NX789J 的 `appleseum` 自动授权（`redwood_fp_enroll`）或等价的端侧 FairPlay 授权实现。将其接入 `idroid-fairplayd` 的凭证库，才能做到“无需外部 `.fpauth`”。
- **必须解决的冲突**：iAuth 的 `AuthCompat.plist` 要注入 `installd` 和 `mobileactivationd`，而 K90 v0.3.11 的 `libannibale-tweaks` 硬排除这两个进程。纯插件不能改 `etc/inject.conf`（那会需要自定义 boot 镜像）；K90 社区插件要么没有使用这些钩子，要么用了别的注入办法。**需要源码/deb 才能确认。**
- **启动方式**：K90 的 iOS launchd 不读 `/var/jb/Library/LaunchDaemons`；三个 daemon 需要被 `annibale_jb_daemons` 的用户允许列表（`/private/var/annibale-settings/jb-daemons.enabled`）纳入，或走其他受控启动路径。需要适配 plist/包脚本。
- **iCloud/APNs 范围**：iAuth 声称支持 Apple Account/iCloud 登录和 2FA，但 README/特性没有独立 APNs 推送签发；社区截图也只证明 Apple ID 登录、App Store 下载、解密，没有证明 APNs 或完整 iCloud 同步。iCloud 非 ADP、APNs 需后续单独验证/集成。

## 4. 目标纯插件架构（待实现）

```
/var/jb/usr/lib/TweakInject/AuthCompat.dylib + plist   ← ElleKit / K90 libannibale-tweaks
/var/jb/usr/libexec/k90as-{anisetted,nacd,fairplayd}   ← 本地服务
/var/jb/Library/LaunchDaemons/...                      ← 经 K90 annibale_jb_daemons 允许列表启动
/private/var/annibale-apple/...                        ← ADI/NAC/FairPlay 凭证与状态（建议路径）
```

- 不开内核补丁，不改 `boot_a`，不写 root 只读卷。
- App Store 下载/购买由 `appstored`/`AppStore` 等允许进程的钩子完成；加密应用在安装后由 daemon 离线解密（具体是安装后原地解密、重签还是重装解密 IPA，需看实现并通过测试确认）。
- 16 字节 FairPlay 凭证由端侧生成并安全存储；接入 `idroid-fairplayd` 的 `credentials/<sha256>.bin` 或等价存储。
- 不注入 K90 硬排除的 `securityd`；`installd`/`mobileactivationd` 尽量不注入；如果无法避开，必须先单列决策与回退，而不是悄悄改排除策略。
- K90 的 `tweaks.enabled`、ElleKit、Rootless 与 `jb-daemons` 允许列表都是启用前提；安全模式会跳过。

## 5. 推进步骤（无 Mac 时也能做）

1. **拿到社区 K90 插件源码或 deb**（最佳）：确认它是否基于 iAuth 0.7.0、如何处理 `installd`/`mobileactivationd`、FairPlay 凭证如何生成、离线解密在哪个阶段做。若只有 deb，先做静态解包和签名/plist 检查，不直接安装。
2. **若拿不到**：以 `tiann/iauth` 0.7.0 为 GPL 基线，建 K90 适配分支：26.6.2 私有 API 对照、K90 路径/包名、AuthCompat filter 裁剪、daemon 允许列表、凭证生成组件、离线解密测试。
3. **凭证生成**：从 NX789J 的 `redwood_fp_enroll`/`appleseum` 抽取一个独立 GPL 服务（或进程），把生成结果交给 `idroid-fairplayd`/`redwood_fpdec`；不把 GPL 代码放进内核。这涉及 FairPlay/DRM 与 5 台授权限制，只使用测试 Apple ID。
4. **构建**：arm64e tweak 与 ObjC 服务仍需 macOS + Xcode/CI；没有 Mac 时只能做源码适配、包结构与脚本，不能产出可安装 `.deb`。如果社区已发布 deb，安装不需要本地 Mac（但仍要信任/安全评估）。
5. **验证**：先 Apple ID 登录/退登、App Store 浏览/免费应用下载、离线解密启动；再验证 iCloud 非 ADP；APNs/2FA 自充单独评估。

## 6. 风险与注意事项

- **安全**：插件会接触 Apple ID 密码/2FA、Anisette/NAC 令牌和 FairPlay 凭证，是高价值攻击目标。只安装来源可信、有源码或至少可审计的包；不要安装“稳定再发”前的未知 deb；不要用主 Apple ID。
- **DRM/条款**：iAuth 自称不做 DRM 绕过，只解密用户自己有授权的 IPA；K90 插件增加了端侧 FairPlay 凭证生成，性质更接近 NX789J 的自动授权。仍涉及 Apple 服务条款、账号风控和 5 台授权上限。
- **签名/运行环境**：离线解密后重签/改写的应用不再是原始 Apple 签名；银行、支付、反作弊类应用可能检测或拒绝运行；App 更新可能覆盖解密结果，需要重新处理。
- **版本漂移**：iAuth 目标 iOS 27.2.1；K90 26.6.2 的私有 API 随时变化；Apple CDN 资产（`AppleAccount`/`apsd`）也需按版本固定。
- **许可证**：iAuth 为 GPL-3.0；若 fork/复用，整个衍生用户态插件按 GPL 发布并提供源码；保留 weishu/tiann 署名；不混入内核。
- **证据边界**：截图是社区帖文，插件未公开发布；本页的“成功”仅表示有人展示了该方案，不能替代我们的可重复验证。

## 7. 当前待确认

1. 是否能拿到社区 K90 插件的 **Sileo 源 / deb / 源码仓库**，或帖文链接？
2. 纯插件是否同时需要 **APNs** 和 **iCloud 全量同步**，还是先以 Apple ID + App Store + iCloud 基础为目标？
3. 是否接受 **离线解密/重签** 带来的签名、更新和银行/商业 App 风险（与内核透明解密相比）？
4. 若没有 Mac：等社区 deb，还是走 GitHub Actions/云端 macOS 构建我们自己的分支？
