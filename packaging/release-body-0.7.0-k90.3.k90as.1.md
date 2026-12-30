K90 Apple Auth 0.7.0-k90.3.k90as.1 — 适配 annibale v0.3.13 / iAuth 0.7.0-k90.3 的下游版本。

**要求：REDMI K90 / annibale v0.3.13 或更高 / iOS 26.6.2 / Rootless。不要安装到 v0.3.11 或 v0.3.12。**  
v0.3.13 才提供 `installd` / `mobileactivationd` 的条件注入例外；旧固件请用 v0.7.0-k90.6。

## 本版变化

### 合并上游（去掉冲突的旧实现）
- 合并 iAuth `0.7.0-k90.3` 的续签修复：`fmflocatord` 屏蔽、6 小时续签缓存、缓存期内返回 Renewed；合并 `ACDKeychainManager` 实例方法回退。
- 采用上游包身份 `com.annibale.appleauth` 和守护进程标签 `com.annibale.appleauth.*`，取代旧的 `dev.k90as.appleauth` / `dev.idroid.ext.*`。
- 采用上游本地服务等待逻辑、改进的 FairPlay 服务名匹配、`libannibale-mad` 保护。
- `installd` / `mobileactivationd` 恢复为正常 Filter 目标，依赖 annibale v0.3.13 的条件注入例外；**删除运行时 `kern.exec_inject` 追加组和 RootHide/arm64e 构建**。

### 保留上游没有的功能
- 设备端 APNs 身份生成 + `apsd` identity 钩子（每台设备独立 p12，约 365 天）；
- iCloud Stage 2 目标（`sbd`/CloudDocs FileProvider/`cloudphotod`/`dataaccessd`/`cloudd` 对齐、bird 通知）；
- 端侧 FairPlay 凭证自登记（`fp_enroll`）。

## 包内容
- `com.annibale.appleauth_0.7.0-k90.3.k90as.1_iphoneos-arm64.deb`
- `k90as-setup.sh`：首次生成/校验 APNs 身份、重启守护进程
- `README.md`、`SHA256SUMS`、`BUILD-INFO.txt`、`LICENSE`

## 安装
1. 仅使用测试 Apple ID；
2. 把 `.deb` 和 `k90as-setup.sh` 放到 `/var/jb/usr/local/share/k90as/`（不要用 `/private/var/tmp`，重启会被清空）；
3. root shell：`/var/jb/usr/bin/irisin-cli install --yes /var/jb/usr/local/share/k90as/com.annibale.appleauth_0.7.0-k90.3.k90as.1_iphoneos-arm64.deb`；
4. K90 控制：打开插件注入，启用 `com.annibale.appleauth.anisetted`、`com.annibale.appleauth.nacd`、`com.annibale.appleauth.fairplayd`，按 v0.3.13 指南重启；
5. 重启后运行一次：`/var/jb/usr/bin/bash /var/jb/usr/local/share/k90as/k90as-setup.sh`（APNs 身份生成；之后正常重启不需要再跑）。

## 重要：K90 控制页面
安装后页面会显示已安装版本 `0.7.0-k90.3`（postinst 写入控制页读取的版本文件；包本身是 `0.7.0-k90.3.k90as.1`）。  
**不要点「重新安装兼容包」/「更新兼容包」**：页面清单固定指向上游 iAuth 0.7.0-k90.3，会覆盖本项目的 APNs/iCloud/FairPlay 功能。误点后重装本包即可。

## 验证状态
- CI 构建：run `52654046780`，commit `2b0e8b9`，host tests + 插件构建成功；
- 构建产物在本地通过了包元数据和包内测试；
- **尚未在 annibale v0.3.13 真机上复测**（当前测试机仍是 v0.3.11）。升级固件后请按 README 验证 Apple 账户、App Store、APNs、iCloud。

## 已知限制
- AppleSupport 等首发 App 仍可能崩溃；
- iCloud 同步是 Stage 2 部分完成项；当前测试账号空间已满（5.07/5 GB，Storage Pause），尚未得出最终结论；
- APNs 约 365 天有效，暂无自动续期；
- 不要分享 APNs p12，不要用于真实购买。

zip SHA-256：`EB30B5FE3AF669B400C1F4E932667BB51F24271332927EEE3896B32790E0C799`

源码：https://github.com/ZHAOTXUE/k90-Rootless-fairplayd
