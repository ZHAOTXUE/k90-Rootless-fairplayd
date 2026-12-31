# App Store 安装限制：osxapps / AEA 包（2026-12-31）

## 现象

在 annibale v0.3.15 + `com.annibale.appleauth 0.7.0-k90.3.k90as.1` 上：

- 高德地图（`com.autonavi.amap`，item 461703208）：App Store 购买、下载成功，但安装提示「无法安装，请稍后再试」。
- 汽水音乐（`com.soda.music`，item 1605585211）：同样失败。
- QQ 音乐（`com.tencent.QQMusic`）：`iosapps` 资产，可正常下载安装。

## 日志证据

`auth-compat.log` / `fairplayd.log`：

```text
PurchaseProtoResp ... item=461703208 ... sinfs=1 asset=osxapps.itunes.apple.com
AppInstallDownloadTask ... item=461703208 ... sinf=0 bytes=155292701 host=osxapps.itunes.apple.com
FairPlay asset failed item=461703208 error=open IPA ZIP archive: invalid ZIP archive: Could not find EOCD
PlaintextIPA rewrite OK src=Configurator-Daemon ... bytes=155292701 chunks=15 sinf=0 host=osxapps.itunes.apple.com
```

汽水音乐同样：

```text
DL ... item=1605585211 bundle=com.soda.music bytes=233512326 sinfs=0
FAIL ... decrypt: open IPA ZIP archive: invalid ZIP archive: Could not find EOCD
```

对比 QQ 音乐旧日志（v0.3.11，2026-12-30 08:44）：

```text
PurchaseProtoResp ... item=414603431 ... asset=iosapps.itunes.apple.com
AppInstallDownloadTask ... item=414603431 ... bytes=428229971 host=iosapps.itunes.apple.com
```

## 结论

- 不是 v0.3.15 引导镜像、安装钩子或适配包导致的：v0.3.11 旧包日志中高德地图已经出现完全相同的 `invalid ZIP archive: Could not find EOCD`。
- `installd`/`mobileactivationd` 的 AuthCompat 注入已确认加载；Apple 账户、购买、下载均成功。
- 高德 / 汽水返回的是 `osxapps.itunes.apple.com` 的**非 IPA ZIP 新封装**（AEA/通用包），当前 iAuth `0.7.0-k90.3` 的 `PlaintextIPA` / `idroid-fairplayd` 离线转换路径无法解析，安装被中止。
- iAuth 文档明确支持的是：
  - Mac 兼容的明文 universal `.ipa`（如 QQ 音乐）；
  - iOS-only 应用的 Apple Configurator fallback（如微信、小红书、QQ 邮箱）。
- 这类 AEA/新封装包需等待上游 iAuth 支持，或改用已解密的 IPA 通过 TrollStore 安装。

## 复测建议

- 用「QQ 邮箱 / 小红书 / 微信」等 iOS-only 应用或 QQ 音乐更新，验证常规安装链路；
- 高德等待上游 iAuth 更新，或使用 TrollStore + 已解密 IPA；
- 不要通过退回 v0.3.11/v0.3.13 尝试解决——旧日志已证明同一失败存在。
