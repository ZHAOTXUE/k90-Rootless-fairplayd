# K90 真机验证计划（纯 Rootless 插件）

> 实验性计划，尚未执行。任何安装、开启插件注入/后台服务、登录 Apple ID 或下载 App 的动作，都必须先得到用户逐项确认。不要刷写 `boot_a`、内核或系统卷。只使用测试 Apple 账户，不输入主账户、不进行付费购买，不提交凭据、验证码或完整日志。

## 0. 当前授权与本地测试包（2026-12-29）

- 用户已确认：K90 的 Rootless、Sileo、ElleKit 与「插件注入」均已开启；允许通过 **Sileo 本地安装**只写入 Rootless 插件包，不刷 boot/内核/系统卷。
- 由于 CI 的 K90.2 构建仍在排队，先使用本地补丁包：
  - 路径：`D:\hackios-k90\work\k90-mode1\dev.k90as.appleauth_0.7.0-k90.0+mode1_iphoneos-arm64.deb`
  - SHA-256：`6FD73310AE716F2C14A79DBF9594A487553EC69AFCC8AB8E6398718B9DB83026`
  - 仅将 K90.0 包的 `AuthCompat.plist` 替换为带 `Filter.Mode=Any` 的版本；已核对二进制哈希未变，gzip 打包格式与原包一致。
  - 它**不是 CI 产物**，`Version` 为 `0.7.0-k90.0+mode1`；正式 CI K90.2 构建完成后应升级到 K90.2。

## 0.1 当前可用的包

- 不要安装 K90.0 artifact：它缺少 K90 必需的 `AuthCompat.plist` `Filter.Mode=Any`，`appstored`/`akd` 等进程在 K90 的 AND 语义下不会加载 AuthCompat。
- 使用 **K90.2** 包（源码版本 `0.7.0-k90.2`）：
  - `dev.k90as.appleauth_0.7.0-k90.2_iphoneos-arm64.deb`（Rootless，K90 使用这个）
  - `dev.k90as.appleauth_0.7.0-k90.2_iphoneos-arm64e.deb`（RootHide，K90 Rootless 不用）
- 获取方式：GitHub Actions artifact 或 `ci-artifacts` 分支；待 K90.2 构建完成后填入实际 SHA-256。

## 1. 前置条件（先检查，不修改）

设备应为 REDMI K90、HackiOS `v0.3.11`、iOS 26.6.2、Rootless 布局（`/var/jb` 指向 Procursus）。在 K90 控制里确认：

- [ ] Rootless 环境已安装并启用；
- [ ] Sileo 能打开，`ellekit` 1.2 已安装（`/var/jb/usr/lib/libellekit.dylib` 存在）；
- [ ] 尚未安装同名/冲突的 iAuth 包（如 `dev.idroid.ext.appleauth` 或社区 `K90 App Store 下载与解密`）；
- [ ] 有 K90 控制的安全模式/关闭插件注入入口，知道如何退回到当前正常状态；
- [ ] 使用测试 Apple 账户，且无同时在 K90 上运行的其他实验插件。

只读记录基线（不要改）：

```sh
# 在 K90 的 root shell 中执行；具体入口按你现有方式（annsh/SSH/USB）
ls -ld /var/jb
/var/jb/usr/bin/dpkg -l | grep -E 'k90as|idroid|ellekit'
cat /private/var/annibale-settings/tweaks.enabled 2>/dev/null; echo
cat /private/var/annibale-settings/jb-daemons.enabled 2>/dev/null; echo
sysctl kern.exec_inject 2>/dev/null
ls -l /var/jb/usr/lib/TweakInject /var/jb/Library/LaunchDaemons 2>/dev/null
```

## 2. 安装（需要用户确认）

1. 把 `dev.k90as.appleauth_0.7.0-k90.2_iphoneos-arm64.deb` 传到 K90（Sileo 本地安装、K90 控制/文件方式或 root shell）。
2. 使用 Sileo 安装，或在 root shell 执行：

   ```sh
   /var/jb/usr/bin/dpkg -i /private/var/tmp/dev.k90as.appleauth_0.7.0-k90.2_iphoneos-arm64.deb
   ```

3. 在 K90 控制中打开 `插件注入`；在 `可选后台服务` 中允许：
   - `dev.idroid.ext.anisetted`（6969）
   - `dev.idroid.ext.fairplayd`（6968）
   - `dev.idroid.ext.nacd`（19836）
4. 注销/重启一次，让 `annibale-settingsd` 的动态 `kern.exec_inject` 目标（`appstored`、`akd` 等）和 daemon 启动生效。
5. 如果主屏没有 `K90 Apple Auth` 图标，在 root shell 执行 `/var/jb/usr/bin/uicache -a`（若存在）后再看；不要为此修改系统卷。

安装后只读检查：

```sh
/var/jb/usr/bin/dpkg -l dev.k90as.appleauth
ps -A | grep -E 'idroid-(anisetted|fairplayd|nacd)' | grep -v grep
sysctl kern.exec_inject 2>/dev/null   # 应包含 libannibale-tweaks.dylib 与 appstored/akd 等目标
grep -n 'Mode' /var/jb/usr/lib/TweakInject/AuthCompat.plist
```

本机 HTTP 检查（K90 内执行）：

```sh
curl -sS http://127.0.0.1:6969/health
curl -sS http://127.0.0.1:6968/v1/fairplay/status
```

不要打印/保存 `X-Apple-I-MD`、`X-Token`、credential、keybag 或账户 Token。

## 3. 第一层验证：只让插件加载，不登录

- 确认 `AuthCompat` 在 `appstored`、`AppStore`、`akd`、`accountsd` 等目标进程的加载日志（K90 tweak loader 日志）中出现；若只出现在 `AppStore` 而没有 `appstored`，先停下，回到 Filter/`Mode`/动态目标检查。
- 打开「设置」和「App Store」，确认没有崩溃；不输入 Apple ID 密码/验证码。
- 若 SpringBoard 崩溃循环，K90 控制应进入安全模式；立即关闭 `插件注入`，不要反复重启。

## 4. 第二层验证：Apple 账户（需要单独确认）

仅在用户明确同意后：

1. 用测试 Apple 账户登录「设置 → Apple 账户」，完成 2FA。
2. 记录：是否进入账户页、是否提示“无法验证/激活”、`akd`/`accountsd`/`appleaccountd` 日志、是否触发 `mobileactivationd` 相关错误。
3. 预期风险：K90 硬排除 `mobileactivationd`，iAuth 的激活态钩子无法加载；可能需要替代方案，不能通过放开 denylist 解决。
4. 失败时只记录脱敏错误；不要在主账户上重试。

## 5. 第三层验证：App Store 下载 / 自充 / 解密（需要单独确认）

1. 在 App Store 登录同一测试账户，选择免费应用（不购买、不订阅、不使用付费内容）。
2. 观察 `fp auto_enroll` 日志、`idroid-fairplayd` 是否收到 16 字节 credential：
   - `/private/var/db/idroid-auth/fairplay/credentials/` 下是否出现 `.bin`（只检查存在/数量，不读取内容）；
   - `idroid-anisetted` 日志中 `auto_enroll` 状态（不含 token）。
3. 观察下载/安装：
   - App Store 可能卡在购买/下载认证（`X-Token`/storefront/activation）；
   - 即使下载成功，安装阶段可能因 `installd` 校验失败。这是已知未解决点，不是可以现场绕过的故障。
4. **不要**为了安装去注入 `installd`、开启 K90 硬排除进程或修改 `etc/inject.conf`/`boot_a`。失败即记录并转入“安装后离线解密/重签”设计（见 `K90-FP-ENROLL.md` §5）。
5. 如果自充触发 Apple 5 台授权上限，停止；不要重复清空状态重试。

## 6. 回滚

1. 先在 K90 控制关闭 `插件注入`（或关闭对应插件），再卸载：

   ```sh
   /var/jb/usr/bin/dpkg -r dev.k90as.appleauth
   ```

2. 在 `可选后台服务` 中关闭 `idroid-anisetted`/`idroid-fairplayd`/`idroid-nacd`；必要时重启。
3. 如需清除状态，确认目录后只删除包自有的 `/private/var/db/idroid-auth`（先备份；不要删整个 `/private/var`）。
4. 若出现无法恢复的 SpringBoard 崩溃循环，用 K90 控制的安全模式/关闭插件注入；**不要刷写 boot/内核**。仍无法恢复时再联系固件维护者，按 K90 官方恢复路径处理。

## 7. 需要收集的证据

- 包名/版本、两个 `.deb` 的 SHA-256、`dpkg -l` 输出；
- `sysctl kern.exec_inject`（脱敏后）；
- daemon 健康检查 JSON（不含 token）；
- tweak loader 的 `AuthCompat` 加载行；
- Apple ID 登录/App Store 操作步骤与脱敏错误码；
- 是否出现 `installd`、`mobileactivationd`、`fairplayd` 相关错误。
