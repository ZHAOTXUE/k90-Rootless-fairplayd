# K90 Apple Auth 0.7.0-k90.3.k90as.1（annibale v0.3.13 适配版）

适用：REDMI K90 / annibale **v0.3.13 或更高** / iOS 26.6.2 / Rootless / ElleKit / K90 控制。
**不要安装到 v0.3.11 / v0.3.12**：旧固件没有 `installd`/`mobileactivationd` 的条件注入例外，安装阶段仍会失败；旧固件请用 0.7.0-k90.6。

本包是 `iola1999/hackios-redmi-k90-iauth` **0.7.0-k90.3** 的下游适配，包名和守护进程标签改为上游的 `com.annibale.appleauth` / `com.annibale.appleauth.*`，只保留上游没有的功能。

## 包内容

- `com.annibale.appleauth_0.7.0-k90.3.k90as.1_iphoneos-arm64.deb`
- `k90as-setup.sh`：首次 APNs 身份生成/校验、守护进程重启和状态检查脚本
- `README.md`、`SHA256SUMS`、`BUILD-INFO.txt`、`LICENSE`

## 已合并的上游能力（去掉冲突的旧实现）

- 上游 `0.7.0-k90.3` 的续签修复：屏蔽 `fmflocatord`、6 小时续签缓存、缓存期内统一返回 Renewed；
- `ACDKeychainManager` 实例方法回退；
- 上游的本地服务等待逻辑（`com.annibale.appleauth.*` 标签）；
- 上游改进的 FairPlay 服务名匹配、`libannibale-mad` 保护；
- **annibale v0.3.13 的安装阶段例外**：`installd`、`mobileactivationd` 已回到正常 Filter；不再需要额外的运行时 `kern.exec_inject` 组；
- 移除旧 `dev.k90as.appleauth` 包身份和 `dev.idroid.ext.*` 守护进程标签；
- 只构建 Rootless `iphoneos-arm64`，不再生成 RootHide/arm64e 包。

## 保留的本项目独有能力（上游没有）

- **APNs**：每台设备独立生成 `apns_identity.p12`，注入 `apsd` 的 identity 钩子；仍需首次运行 `k90as-setup.sh` 生成（约 20 秒）；
- **iCloud Stage 2**：`com.apple.sbd`、CloudDocs/iCloudDrive FileProvider、`cloudphotod`、`dataaccessd`、`calaccessd`、`ProtectedCloudKeySyncing`、`icloudmailagent` 等注入目标与 `cloudd` 对齐；允许 `bird` 账户通知；
- **端侧 FairPlay 凭证自登记** (`fp_enroll`)。

## 安装步骤（需要先刷入 annibale v0.3.13）

1. **仅使用测试 Apple ID**，不要用主力账号购买任何东西。
2. 把 `.deb` 和 `k90as-setup.sh` 放到持久目录 `/var/jb/usr/local/share/k90as/`（不要放 `/private/var/tmp`，重启会清空）。
3. 在 root shell 安装（会替换旧 `dev.k90as.appleauth` 和上游 `com.annibale.appleauth`）：

   ```sh
   /var/jb/usr/bin/irisin-cli install --yes /var/jb/usr/local/share/k90as/com.annibale.appleauth_0.7.0-k90.3.k90as.1_iphoneos-arm64.deb
   ```

4. 打开 K90 控制 →「Apple 账户与 App Store」：
   - 打开「插件注入」；
   - 在「后台服务」启用 `com.annibale.appleauth.anisetted`、`com.annibale.appleauth.nacd`、`com.annibale.appleauth.fairplayd`；
   - 按 v0.3.13 使用指南重启手机，让系统守护进程加载兼容层。
5. 重启后运行一次（生成/校验 APNs 身份并检查服务）：

   ```sh
   /var/jb/usr/bin/bash /var/jb/usr/local/share/k90as/k90as-setup.sh
   ```

   之后正常重启不需要再跑：v0.3.13 会通过普通 Filter 注入 `installd`/`mobileactivationd`，APNs 的 p12 也会保留。

## K90 控制页面的兼容说明

安装后 K90 控制会显示「已安装版本 0.7.0-k90.3」（本包通过 postinst 写入兼容版本标记；Debian 包版本是 `0.7.0-k90.3.k90as.1`）。

**不要点「重新安装兼容包」/「更新兼容包」**：K90 控制的清单地址固定指向上游 `iola1999/hackios-redmi-k90-iauth` 的 `0.7.0-k90.3`，重新安装会用上游包覆盖本项目的 APNs、iCloud Stage 2 和 FairPlay 自动登记。若误点，重新安装本包即可恢复。

## 当前验证状态

- CI 构建：run `52654046780`，commit `2b0e8b9`，host tests 与插件构建均成功；
- 构建产物本机元数据与包内测试通过；
- **尚未在 annibale v0.3.13 真机上复测**（当前测试机仍为 v0.3.11）。升级固件后请按上面步骤验证：
  - 设置中 Apple 账户登录、App Store 下载/安装；
  - APNs（Bark）；
  - iCloud 云盘/备忘录（测试账号空间已满时先释放空间）。

## 已知限制

- `AppleSupport` 等首发 App 仍可能崩溃，首发 receipt/StoreKit 缺口未解决；
- iCloud 同步是 Stage 2 部分完成项；当前测试账号 iCloud 空间已满（5.07/5 GB，Storage Pause），不能作为最终结论；
- APNs 身份约 365 天有效，目前没有自动续期；
- K90 控制的兼容包安装/移除按钮只认上游清单，不建议用它们管理本包；卸载请用 `dpkg -r com.annibale.appleauth`；
- 本包不包含 APNs p12、Apple 账号 token 或设备标识。

## 卸载

```sh
/var/jb/usr/bin/dpkg -r com.annibale.appleauth
```

postrm 会清除 K90 控制的版本标记；需要彻底清理时再手动删除 `/var/jb/var/db/annibale-appleauth/`、`/private/var/mobile/Library/ApplePushService/apns_identity.p12` 和相关 LaunchDaemon 条目。不要删除系统卷或 `/private/var/jb-old-roothide`。

## 来源与许可

基于 `iola1999/hackios-redmi-k90-iauth` 0.7.0-k90.3（GPL-3.0-or-later）和 `tiann/iauth`；本项目源码：https://github.com/ZHAOTXUE/k90-Rootless-fairplayd
