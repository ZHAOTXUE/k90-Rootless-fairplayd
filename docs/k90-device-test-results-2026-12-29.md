# K90 纯 Rootless 插件真机验证记录（2026-12-29）

测试机：REDMI K90 `annibale`，HackiOS v0.3.11，iOS 26.6.2（`23G90`），Rootless（`/var/jb`）。  
测试账户：**专用测试 Apple ID**。本记录不包含账号、密码、验证码、DSID、UDID、序列号、MAC、IMEI 或 tokens。  
测试包：初始为本地 `dev.k90as.appleauth_0.7.0-k90.0+mode1`；APNs 阶段为 `0.7.0-k90.3`。

## 1. 结论

**已经跑通：**

- Apple 账户登录、设置页显示账号；
- App Store 浏览、免费 App 购买授权；
- FairPlay 自注册（生成 16 字节凭证）、FairPlay 解密、安装；
- 第三方 App 启动：**微信、抖音、豆包** 均可正常打开；
- **独立 APNs 推送**：机内签发 `Apple iPhone Device CA` 身份，`apsd` 加载 P12 与 6 个身份钩子，Bark 实测收到通知。

**仍未通过：**

- iCloud 账户页可显示，但 iCloud 云盘/备忘录在 APNs 之前不同步；APNs 后的复测待做，预计还需要 Stage 2（PCS/`sbd`/`bird`/`cloudd`）；
- `installd` / `mobileactivationd` 被 K90 硬排除，当前靠用户授权的**运行时** `kern.exec_inject` 直接注入 `AuthCompat` 才能完成安装；该注入不持久，重启或刷新 K90 控制会被删除；
- Apple 自家 `AppleSupport` 安装后启动崩溃（Swift `_assertionFailure`，同时系统报 executable text 异常；收据生成日志有 `MZFairplay.frtoolFailure_message`）；
- 2FA 自助流程尚未验证；
- Irisin App 仍提示“仅可浏览”，包管理和安装改用了 Irisin root CLI/守护进程。

## 2. 环境修复

### 2.1 RootHide 残留导致 Rootless 被拒绝

现象：K90 控制「无根环境」显示“目录已占用”；Irisin 不能安装、`sshd` 可连但无 banner，最终 `irisind` 不响应 App 的 hello。

检查结果：

- `/private/var/jb` 已经是指向 `/private/var/annibale-jb/procursus` 的符号链接；
- Rootless 存储和 `Library/dpkg/status` 完整，`irisind` 工具哈希与 v5.2.2 匹配；
- `/private/var/containers/Bundle/Application` 中残留一个旧 RootHide `.jbroot-*` 目录；
- K90 的 `open_managed_prefix` 在同时发现 Rootless 与 RootHide 存储时返回冲突，导致 `jb_present=0`、`jb_conflict=1`；而 K90 UI 因已启用/已安装状态不提供“备份旧目录”。

处理：把旧 `.jbroot-*` 目录移到同一数据卷的 `/private/var/jb-old-roothide`，保留原内容；之后 `jb_present=1`、`jb_linked=1`、`jb_conflict=0`、`jb_layout=2`。没有删除用户文件，没有清除数据。

### 2.2 Irisin App 与 root CLI

Irisin App 自身一直提示“请安装 Irisin 软件包”，但同一环境下：

- `irisin-cli list` 正常；
- `irisin-cli install --yes ellekit` 成功安装 ElleKit 1.2；
- `irisin-cli install --yes <local deb>` 成功安装 K90 Apple Auth。

因此判定问题在 App 与 `irisind` 的 XPC 握手/客户端资格，而不是 daemon 本身不可用；本次测试通过 root CLI 绕过 App。

## 3. 可选后台服务

包内三个守护进程由 K90 控制的可选后台服务管理：

- `dev.idroid.ext.anisetted`（127.0.0.1:6969）
- `dev.idroid.ext.fairplayd`（127.0.0.1:6968）
- `dev.idroid.ext.nacd`（127.0.0.1:19836）

重启后由 `annibale-settingsd` 自动拉起（父进程为 settingsd）。端口检查：`/v1/anisette` 返回 anisette 数据，fairplayd status 为 `available=true`。

## 4. Apple 账户与 App Store

### 4.1 Apple 账户

登录测试成功，设置页显示该测试账号。重启后通过以下步骤恢复：

1. 打开 K90 控制，让动态目标同步进 `kern.exec_inject`；
2. 重启 `appstored`、`akd`、`accountsd`、`appleaccountd`、`amsaccountsd`、`identityservicesd`、`cloudd`、`apsd`、`cdpd`、`itunescloudd`，让它们加载 `AuthCompat`；
3. 设置页刷新后账号可见。

### 4.2 App Store 购买/下载/解密/安装

免费 App 购买请求 `ASDPurchaseManager result ... resp=1`，随后 `FairPlay asset OK`、`AppInstallInstallTask injected rewritten SINF`、`installd FairPlay verified fallback`，fairplayd 日志显示 `plaintext_verified=1`。本地 fairplayd 状态显示 `credentials=2`、`authorization=false`、`available=true`。

- **微信、抖音、豆包**：可下载、安装并正常启动。
- **AppleSupport**：可下载、解密、安装，但启动即崩溃。

### 4.3 AppleSupport 崩溃（第一方 App 缺口）

崩溃报告摘要（脱敏）：

- 进程：AppleSupport（第三方 App Store 安装）；
- 异常：`EXC_BREAKPOINT` / `SIGTRAP`，栈顶为 Swift `_assertionFailure`；
- K90 triage 记录 `A memory corruption was found in executable text`；
- `appstored` 的收据请求出现 `MZFairplay.frtoolFailure_message`。

对比：第三方 App（微信/抖音/豆包）可正常打开，说明 FairPlay 解密和普通 App 启动链可用；第一方 App 的收据/StoreKit 兼容性仍未解决。

## 5. 安装阶段运行时注入（用户已授权）

K90 的插件加载器硬排除 `installd` 与 `mobileactivationd`，而安装阶段需要它们的钩子。用户明确授权后，仅在**运行时**通过外部 sysctl 在 `kern.exec_inject` 末尾追加：

```text
/private/var/jb/usr/lib/TweakInject/AuthCompat.dylib installd mobileactivationd
```

验证：

- `mobileactivationd` 与 `installd` 的 `maps` 中出现 `AuthCompat.dylib`；
- `auth-compat.log` 出现 `installd` 加载和 FairPlay fallback 记录；
- 安装链随后可用。

**重要：这不是持久方案。**

- 重启后该组消失；
- 打开/刷新 K90 控制会重新同步 `kern.exec_inject`，也会覆盖它；
- 没有修改 K90 的 boot 镜像、内核或白名单文件；
- 每次需要安装 App 时，必须重新追加该组并重启 `installd`/`mobileactivationd`（以及 K90 控制同步后重启 Apple 守护进程）。

## 6. 重启后的恢复步骤（2026-12-30 实测）

重启会清空运行时 `kern.exec_inject`；APNs 的 `apns_identity.p12` 与 K90 可选后台服务本身持久化。已实测的恢复流程：

1. 打开一次 K90 控制（可由 USB `trollstorehelper open com.annibale.control` 触发），等待 `kern.exec_inject` 重新包含 `libannibale-tweaks.dylib`；
2. 追加安装阶段组：`AuthCompat.dylib installd mobileactivationd`；
3. 重启 `appstored`、`akd`、`accountsd`、`appleaccountd`、`amsaccountsd`、`identityservicesd`、`cloudd`、`apsd`、`cdpd`、`itunescloudd`，以及 `installd`/`mobileactivationd`（按需）；
4. 核对日志：`apsd` 输出 `APNs loaded apns_identity.p12 ...` 与 `installed 6 apsd identity hook(s)`；`maps` 中 Apple 守护进程均含 `AuthCompat.dylib`；
5. 此时 APNs 身份/推送、Apple 账户和 App Store 安装链恢复；iCloud 同步仍需 Stage 2。

其他纪律：

- K90 控制重新同步会覆盖第 2 步的临时组，安装前需要重新追加。
- 不要为了 AppleSupport 去放开 `installd`/`mobileactivationd` 的硬白名单或刷写 boot/kernel。
- 只用测试 Apple ID；不要在主账号上重复尝试，避免 5 台设备授权上限和账号风控。
- 不提交账号、验证码、token、DSID、UDID、序列号或完整网络日志。

## 7. iCloud / APNs 测试

### 7.1 iCloud（2026-12-29）

- iCloud 账户页面可正常加载，账号信息正常显示；
- 已打开「iCloud 云盘」和「使用 iCloud 的 App → 备忘录」，等待后：
  - 「文件」中仍没有 iCloud 云盘；
  - 备忘录没有同步；
  - 本地只有 `FileProvider` 的 iCloudDrive 注册目录，没有创建 CloudDocs 同步容器。
- 判断：iCloud **账户/设置页通过，云盘和备忘录同步不通过**；APNs 只是一个环节。后续补入 `com.apple.sbd`、CloudDocs FileProvider 等 Stage 2 目标后，iCloud 云盘可显示、开关正常，但仍无法同步。
- **2026-12-30 补充**：iCloud 储存空间页面显示 **5.07 GB / 5 GB，已满，Storage Pause**，照片/云盘/备忘录显示关闭；因此本轮不同步的直接原因是测试账号容量已满，不是插件故障。释放空间后再复测；在此之前不能把云盘/备忘录同步判定为 Stage 2 失败。

### 7.2 APNs（2026-12-30，0.7.0-k90.3）

实现：

- `idroid-nacd` 增加 `apns_mint.inc` + `rw_apns_crypto.h`：从 macOS 27.0.1 (26A434) 恢复包的 APFS 卷读取独立 `apsd` 文件（不是 dyld cache 镜像），在 Unicorn 中运行其 FairPlay 签名函数，向 `albert.apple.com` 申请设备证书，打包为 `apns_identity.p12`；CSR/PKCS#12 格式沿用 NX789J 的实现。
- `AuthCompat` 增加 `apsd_identity.inc`：在 `apsd` 内加载 P12，关闭 BAA/MultiProvider，改走 `APSKeychainClientIdentityProvider` 的软件身份；`apsd` 的 `akpu -> cku` Keychain 兼容已由现有 `function_hooks.mm` 覆盖。
- 接口：`GET /v1/apns/status`、`POST /v1/apns/mint[?force=1]`；CLI `--apns-status` / `--mint-apns`。

实测结果：

- `POST /v1/apns/mint` 返回 HTTP 200：`p12_bytes=1804`、`issuer="Apple iPhone Device CA"`、`days_remaining=365`、`apsd_restarted=1`、耗时约 15 s；
- `apsd` 重启日志：`APNs loaded apns_identity.p12 from primary (1804 bytes); serving software identity`、`installed 6 apsd identity hook(s)`；
- P12 位于 rootless 状态目录与 `/private/var/mobile/Library/ApplePushService/`，权限 0600，属主 mobile；
- **Bark 实测收到真实通知**（`https://api.day.app/<key>/...`），确认 APNs token、Courier 连接与系统推送链路均生效；
- 首次尝试时 `apsd` 提取报 `apsd is absent from the dyld cache`，修复为从恢复包 APFS 卷直接读取独立文件后成功。

限制：

- 签发目前是手动 CLI/HTTP，尚未做 30 天自动续签；
- `apsd` 的身份钩子仍是运行时注入：重启后需要先打开 K90 控制同步目标，再重启 `apsd`；P12 本身持久化。

## 8. 后续

1. 研究把安装钩子的运行时注入做成**可重复、尽量自动**的启动流程，或向 K90 主线提交“安装阶段目标允许”改动；
2. 排查第一方 App 的收据/StoreKit（`MZFairplay.frtoolFailure_message`）缺口；
3. 在 APNs 已通的基础上，按 NX789J Stage 2 补 iCloud 同步（`sbd`/PCS、`bird`、`cloudphotod`、`cloudd` Persona/C2 等）；
4. 给 APNs 身份增加自动续签（到期前 30 天）与开机后的 `apsd` 钩子加载；
5. 验证 2FA 自助与 ADP（当前不需要开 ADP）。

