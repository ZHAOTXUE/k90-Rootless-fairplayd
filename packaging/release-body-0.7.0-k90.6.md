K90 Rootless 插件安装包（REDMI K90 / annibale v0.3.11 / iOS 26.6.2）。

## 包内容

- `dev.k90as.appleauth_0.7.0-k90.6_iphoneos-arm64.deb`
- `k90as-setup.sh`：一次性启用脚本（同步目标、安装阶段钩子、重启守护进程、APNs 身份）
- `README.md`、`SHA256SUMS`、`LICENSE`

## 已验证

- Apple 账户、App Store 下载/安装/启动、第三方 App（微信/抖音/豆包）；
- APNs 真实推送可达（Bark），每台设备独立生成 APNs 身份；
- iCloud 云盘入口/开关可显示，但同步测试被测试账号空间已满（5.07 GB / 5 GB，Storage Pause）阻塞，尚未完成最终验证；
- AppleSupport 等首发 App 仍会崩溃，属于已知缺口。

## 安装

1. 仅使用测试 Apple ID；
2. 将 `.deb` 和 `k90as-setup.sh` 放到持久目录 `/var/jb/usr/local/share/k90as/`（不要放 `/private/var/tmp`，重启会清空）；
3. root shell：`/var/jb/usr/bin/irisin-cli install --yes /var/jb/usr/local/share/k90as/dev.k90as.appleauth_0.7.0-k90.6_iphoneos-arm64.deb`；
4. K90 控制启用插件注入和三个可选服务（idroid-anisetted / idroid-fairplayd / idroid-nacd）；
5. 运行 `/var/jb/usr/bin/bash /var/jb/usr/local/share/k90as/k90as-setup.sh`；
6. 重启后重跑第 5 步（APNs 身份、包和 helper 会保留；运行时安装钩子会丢失；`/private/var/tmp` 会清空）。

## 限制

- 只适用于 K90 Rootless；不要用于其他机型或其他越狱布局；
- `installd` / `mobileactivationd` 的钩子仅在运行时生效，重启或 K90 控制重新同步后需重跑 helper；
- APNs 身份约 365 天有效，目前没有自动续期；
- iCloud 同步是 Stage 2 部分完成项，不保证所有账号可用；
- 不要分享 APNs p12，不要用于真实购买。

zip SHA-256：`72E94D18F522DAD8DF4959A5A6647B838AE14C8FA530D2E64302FF103C8462D4`

源码：https://github.com/ZHAOTXUE/k90-Rootless-fairplayd

