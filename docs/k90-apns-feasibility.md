# K90 APNs 插件可行性评估（参考 NX789J）

参考：[GIT-LINCC/nx789j-hakios-ios26](https://github.com/GIT-LINCC/nx789j-hakios-ios26) 的
[`docs/icloud_apns_guide.md`](https://github.com/GIT-LINCC/nx789j-hakios-ios26/blob/main/docs/icloud_apns_guide.md)
（本地快照：`phase0/src/nx789j/docs/icloud_apns_guide.md`）。

> **实施状态（2026-12-30）**：阶段 B 已实现并真机通过（包 `0.7.0-k90.3`）：`idroid-nacd` 机内签发 `Apple iPhone Device CA` 身份，`apsd` 加载 P12 与 6 个身份钩子，Bark 实测收到推送。iCloud 云盘/备忘录同步仍是独立缺口，见验证记录。

## 结论

**APNs 的设备端运行可以走纯插件路线，不需要改 boot/内核；但“插上就能用”不成立。**

分成三件事：

1. **`apsd` 运行时钩子（插件可做）**  
   在 `apsd` 中内存加载 `apns_identity.p12`，关闭 BAA/MultiProvider，改走 `APSKeychainClientIdentityProvider`，并允许 `akpu -> cku` 的 Keychain 降级；之后 `apsd` 用软件 RSA 签名连接 `courier.push.apple.com:5223`。  
   K90 已确认：`apsd` 在 K90 的 tweak 注入目标里，`AuthCompat` 也已加载到 `apsd`；`AuthCompat.plist` 的 Executables 包含 `apsd`。

2. **APNs 客户端身份 `apns_identity.p12`（不是普通插件能生成的）**  
   必须是 `Apple iPhone Device CA` 签发的设备证书 + RSA-1024 私钥。Apple 的 `albert.apple.com` 现在要求有效的 `FairPlayCertChain` 和 `FairPlaySignature`。  
   NX789J 的办法：
   - 在 macOS 15 VM（SIP 关闭）里用隔离的 `apsd` 生成并签发；或
   - 在设备上由 `redwood_nacd` 下载 macOS 27.0.1 (26A434) 的 `apsd`，在 Unicorn 里调用其静态 FairPlay 签名函数，向 `albert.apple.com` 签发，再打成 PKCS#12。  
   K90 已有 `idroid-nacd`（Unicorn + AppleAccount_26A434）和 `idroid-fairplayd`，所以**端侧签发有可移植基础，但属于新增开发，不是现有包里的功能**。

3. **iCloud 云盘/备忘录同步（APNs 只是其中一环）**  
   NX789J 的 iCloud 同步还需要 Stage 2：`SecureBackupDaemon`/`sbd` 的 PCS 身份、`bird`/`cloudphotod`/`syncdefaultsd` 等守护进程、`cloudd` 的 Persona/C2 对齐、Keychain `akpu -> cku` 等。  
   K90 当前 `AuthCompat` 只覆盖账户/商店/部分云守护；Filter 中还没有 `sbd`、`bird`、`cloudphotod`、`syncdefaultsd` 等。**所以 APNs 做完不等于 iCloud 同步就能用**；这解释了当前“iCloud 页面能开、云盘和备忘录不同步”。

## K90 已确认的证据

- K90 `apsd` 二进制中存在这些选择器字符串：  
  `APSKeychainClientIdentityProvider`、`_copyClientIdentityFromKeychain`、`hasUnderlyingIdentityChanged`、`APSBAAClientIdentityProvider`、`APSMultiClientIdentityProvider`、`baaPushIdentityEnabled`、`useMultiIdentityProvider`、`deviceIdentitySupported`、`albertIdentitySupported`。
- `APSIdentityUtilities` 类名没有直接出现在 `apsd` 字符串里，可能在 dyld shared cache 或其他框架中；移植前需用 `objc_getClass("APSIdentityUtilities")` 在 K90 运行时确认（NX789J 也是运行时按类名挂钩）。
- `apsd` 进程已加载 `AuthCompat`；当前 `AuthCompat` 没有 APNs/`apsd` 角色钩子（仅账户/商店等）。
- `idroid-nacd` 已经运行 Unicorn ARM64 和 AppleAccount_26A434 的 NAC；`idroid-fairplayd` 已经能生成/使用 FairPlay 凭证并解密 App。两者为端侧 APNs 签发提供了基础，但没有现成的 APNs 签发代码。

## 建议分阶段

### 阶段 A：先验证运行时路径（最省事）

1. 在一台可联网、SIP 关闭的 macOS 15 VM 上运行 NX789J 的 `scripts/apns/mint_macos_apns_identity.sh`，得到 `apns_identity.p12`；
2. 把 p12 放到 K90 的 `/private/var/mobile/Library/ApplePushService/apns_identity.p12`（或 `/private/var/hakios_sapd` 对应路径，0600 mobile:mobile）；
3. 在 K90 的插件里移植 NX789J `inject_store26.m` 的 PART 4F：`APSIdentityUtilities` 四个开关、`APSKeychainClientIdentityProvider` 两个方法、p12 的 `SecPKCS12Import`、Keychain `akpu -> cku`；
4. 重启 `apsd`，检查 `apsd` 日志/`publicToken`，再用 Bark 做真机推送测试。

这一步**不用改内核/引导**，但需要一台 macOS VM 或已有 p12。

### 阶段 B：端侧自动签发（无需 macOS）

把 NX789J `redwood_nacd` 的 APNs 签发模块（`rw_apns_crypto.h`、`apsd_26A434` 下载/校验、Unicorn FairPlay 调用、PKCS#12 打包、30 天续签）移植到 K90 的 `idroid-nacd`；通过扩展的 NAC HTTP 接口触发。属于中等偏大的 C++/模拟器移植，但纯用户态。

### 阶段 C：iCloud 同步

按 NX789J Stage 2 继续补：

- `sbd`/`SecureBackupDaemon`、`bird`、`cloudphotod`、`syncdefaultsd` 等注入和 PCS 身份；
- `cloudd` Persona/C2 对齐；
- 相关 Keychain/权限和 Jetsam 观察。

这必须单独做；**不要把 APNs 完成等同于 iCloud 同步完成**。

## 风险与约束

- `albert.apple.com` 的 FairPlay 门禁未来可能变化；证书只有约 1 年有效期，需要续签；
- 需要保留 `apsd` 的 Jetsam/沙箱/权限处理（NX789J 把 apsd Jetsam 上限抬高；K90 可能需要额外检查）；
- K90 目前插件目标是在打开 K90 控制后才同步，重启后 `apsd` 需要重新加载钩子；APNs 的运行时依赖与安装钩子类似，需验证启动顺序；
- APNs token 和设备证书都属于敏感凭据，不应入库或写入日志；
- NX789J 代码为 GPL-3.0/MIT 等混合许可，移植时需保留许可与来源说明。
