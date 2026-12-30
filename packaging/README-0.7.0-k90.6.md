# K90 Apple Auth 0.7.0-k90.6（K90 Rootless 安装包）

适用：REDMI K90（annibale v0.3.11）、iOS 26.6.2、Rootless、ElleKit、K90 控制。
**只面向 K90 测试设备**；不要用于主力 Apple ID，不要用于真实购买/支付。

## 包内容

- `dev.k90as.appleauth_0.7.0-k90.6_iphoneos-arm64.deb`：插件本体（AuthCompat、idroid-nacd、APNs 身份、CloudDocs/iCloud 扩展目标、安装阶段钩子等）
- `k90as-setup.sh`：一次性启用/修复脚本（同步目标、加安装钩子、重启守护进程、生成或校验 APNs 身份）
- `SHA256SUMS`、`BUILD-INFO.txt`、`LICENSE`

## 当前已验证的能力

- Apple 账户登录、设置页显示；
- App Store 打开、下载、安装、启动（依赖安装阶段的运行时钩子）；
- 第三方 App（微信、抖音、豆包等）正常；
- APNs：真实推送可达（Bark 已收到）；每台设备独立生成 `apns_identity.p12`；
- iCloud：云盘条目已出现、开关正常；同步仍受测试账号容量已满（5.07/5 GB，Storage Pause）阻塞，尚未完成最终验证。

**已知限制**

- AppleSupport（苹果官方支持）App 仍会崩溃，首发 App 的 receipt/StoreKit 链路未完全解决；
- iCloud 同步属于 Stage 2 部分完成，不能保证 Notes/CloudDrive 在所有账号上工作；
- `installd` / `mobileactivationd` 的钩子只在运行时生效：重启或重新打开 K90 控制同步目标后需要重新运行 `k90as-setup.sh`；
- APNs 身份有效期约 365 天，目前没有自动续期；
- 只支持 K90 Rootless，其他机型/其他越狱布局不要安装。

## 安装步骤

1. **先准备测试 Apple ID**。不要使用主力账号；不要在测试账号上购买任何东西。
2. 把本目录的 `.deb` 和 `k90as-setup.sh` 传到 K90 的**持久目录** `/var/jb/usr/local/share/k90as/`。
   **不要放在 `/private/var/tmp`：K90 重启会清空该目录，脚本和 deb 会一起消失。**
   如果文件已经在 `/private/var/tmp/k90as-release/`，重启前先执行：

   ```sh
   mkdir -p /var/jb/usr/local/share/k90as
   cp /private/var/tmp/k90as-release/* /var/jb/usr/local/share/k90as/
   ```

3. 在 K90 的 root shell（USB 根 shell）里安装插件：

   ```sh
   /var/jb/usr/bin/irisin-cli install --yes /var/jb/usr/local/share/k90as/dev.k90as.appleauth_0.7.0-k90.6_iphoneos-arm64.deb
   ```

   Irisin 的图形界面只负责浏览；安装用它的命令行工具（或已存在的 `dpkg -i`）。

4. 打开一次 K90 控制：
   - 启用插件注入；
   - 在可选服务里启用 `idroid-anisetted`、`idroid-fairplayd`、`idroid-nacd`。
5. 运行启用脚本（只需一次）：

   ```sh
   /var/jb/usr/bin/bash /var/jb/usr/local/share/k90as/k90as-setup.sh
   ```

   脚本会：
   - 让 `annibale-settingsd apply-boot` 重新收集新过滤器目标（`com.apple.sbd`、CloudDocs FileProvider、iCloud 等）；
   - 追加 `AuthCompat.dylib installd mobileactivationd` 运行时组；
   - 重启 Apple 守护进程；
   - 启动/重启三个可选服务；
   - 调用 `idroid-nacd` 生成/校验 APNs 身份并让 `apsd` 加载。

6. 打开「设置 → Apple 账户」登录测试账号，再打开 App Store 试下载；APNs 可用 Bark 验证。

## 重启之后

APNs 的 `apns_identity.p12` 和已安装文件会保留；`/private/var/tmp` 会被清空；运行时注入目标与安装钩子会丢失。重启后请：

1. 打开一次 K90 控制（确认插件注入和三个可选服务仍启用）；
2. 重新运行 `/var/jb/usr/bin/bash /var/jb/usr/local/share/k90as/k90as-setup.sh`（脚本和 deb 在持久目录里，重启后仍在）；
3. 不要先打开 App Store/设置去登录，等脚本结束后再使用；
4. **之后再打开 K90 控制不会破坏主插件注入，但会清掉 `installd`/`mobileactivationd` 的运行时组**；如果还要安装 App，请再跑一次 helper。

## APNs 说明

- 首次生成约需 20 秒，`idroid-nacd` 会调用 FairPlay 签名并访问 `albert.apple.com`；
- 身份保存在 `/private/var/mobile/Library/ApplePushService/apns_identity.p12`，**按设备独立，不能复制给别人**；
- 检查：`curl -sS http://127.0.0.1:19836/v1/apns/status`；
- 强制更新（仅在到期/异常时）：`curl -sS -X POST "http://127.0.0.1:19836/v1/apns/mint?force=1"`；
- 不要修改或删除这个 p12，不要把它放进 Git、聊天记录或网盘。

## iCloud 说明

- 当前 iCloud 设置页和云盘入口可以出现，CloudDocs/FileProvider 会加载插件；
- 但测试账号的 iCloud 空间是 5.07 GB / 5 GB（已满），系统处于 Storage Pause，Notes/云盘同步被系统暂停；
- 释放空间后重新开关 iCloud 云盘/备忘录再复测；若仍失败，属于 Stage 2 的 `cloudd` C2/Persona 待继续项，不是本安装包保证的能力。

## 卸载

1. K90 控制关闭插件注入；
2. `/var/jb/usr/bin/dpkg -r dev.k90as.appleauth`；
3. 可选服务里关闭三个 `idroid-*`（如不再需要）；
4. 如要移除 APNs 身份，删除 `/private/var/mobile/Library/ApplePushService/apns_identity.p12`；
5. 不要删除 `/private/var/jb-old-roothide`（若存在）或系统卷内容。

## 来源与许可

本包是 `tiann/iauth` 0.7.0 的 K90 Rootless 分支，GPL-3.0；源码与变更记录见仓库 `ZHAOTXUE/k90-Rootless-fairplayd`。安装/使用请遵守当地法律与 Apple 服务条款。
