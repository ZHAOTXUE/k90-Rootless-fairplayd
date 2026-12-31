# K90 纯插件移植说明（iauth 0.7.0 fork）

> **2026-12-31 上游复核**：annibale v0.3.15 / iAuth 最新仍为 0.7.0-k90.3；K90 控制 AppleAuth/守护进程接口未变，插件无需改动。2026-12-31 已实际刷入 v0.3.15（boot_a 回读一致、启动成功）；适配包已安装，正常 Filter 下 `installd`/`mobileactivationd` 均加载 AuthCompat，APNs p12 保留。插件读取动态 hw.model/ProductType，没有硬编码机型。`n>`n> **2026-12-30 适配状态（当前）**：已改基到 `iola1999/hackios-redmi-k90-iauth` **0.7.0-k90.3**（annibale **v0.3.13**）。
> - 包身份/守护进程标签改为 `com.annibale.appleauth` / `com.annibale.appleauth.*`；旧 `dev.k90as.appleauth`、`dev.idroid.ext.*` 与 RootHide/arm64e 构建已移除。
> - 合并上游续签修复（`fmflocatord`、6h 缓存、ACDKeychainManager 回退）、本地服务等待、FairPlay 服务名匹配与 `libannibale-mad` 保护。
> - v0.3.13 的条件例外允许 `installd`/`mobileactivationd` 进入正常 Filter；因此**删除运行时 `kern.exec_inject` 追加组**。
> - 保留本项目独有能力：APNs 身份生成与 apsd 钩子、iCloud Stage 2（sbd/CloudDocs/cloudd 等）、端侧 FairPlay 自动登记。
> - 当前构建 run `52654046780`（commit `2b0e8b9`）成功；**尚未在 v0.3.13 真机上复测**，v0.3.11 设备请继续使用 0.7.0-k90.6。
> - 详细安装/限制见 [v0.7.0-k90.3.k90as.1 Release](https://github.com/ZHAOTXUE/k90-Rootless-fairplayd/releases/tag/v0.7.0-k90.3.k90as.1)。
>
> 下文为 2026-12-29 第一轮移植记录，部分内容（包名、安装钩子）已被上述版本取代，仅作历史参考。

本目录是 [tiann/iauth](https://github.com/tiann/iauth) `v0.7.0` 的 **GPL-3.0 衍生源码**，目标是适配 **REDMI K90 / HackiOS v0.3.11（iOS 26.6.2，23G90）的 `/var/jb` Rootless 环境**。它不是 iDroid 的官方包，也不是 K90 官方支持的功能。

> **当前状态：仅完成第一轮静态源码适配；未构建、未安装、未真机验证。**
> 当前主机没有 macOS/Xcode，无法编译 arm64e/arm64 产物。请勿把这棵源码树当作可安装包。

## 1. 上游基线

| 项目 | 值 |
|---|---|
| 上游 | `https://github.com/tiann/iauth` |
| 版本 | `v0.7.0`（`DEBIAN/control` 原为 0.7.0） |
| 上游 release 日期 | 2026-12-28 |
| 上游 main 提交 | `9e2a1e3f65109132607d7872d89264aed7c1cbf9` |
| 上游 v0.7.0 tarball SHA-256 | `c145acb8380978f994582b4d1ab8fc9390a6a37430367635abef227990293214` |
| 许可证 | GPL-3.0（见本目录 [LICENSE](LICENSE)） |
| 上游作者 | weishu / tiann 及 iAuth 贡献者 |

本目录保留了上游的 `src/`、`pkg/`、`DEBIAN/`、`build.sh`、`build_deps.sh`、文档、工具和许可证。`site/`、`repo/`、`tools/`、`deploy.sh` 仍是 iDroid 上游内容，K90 暂不使用。

## 2. 已做的 K90 修改（第一轮）

| 文件 | 修改 | 原因 |
|---|---|---|
| `DEBIAN/control` | 包名改为 `dev.k90as.appleauth`；当前版本 `0.7.0-k90.2`；名称/描述改为 K90 实验 fork；加入 `Conflicts/Replaces: dev.idroid.ext.appleauth`；保留 weishu 原作者署名 | 与 iAuth 区分；K90 上避免与潜在 iAuth 包冲突；GPL 署名 |
| `build.sh` | `IOS_MIN_VER` 默认固定为 `26.0`；deb 输出名改为 `dev.k90as.appleauth_...` | K90 是 iOS 26.6.2；上游自动用 Xcode 27 SDK 生成 min 27.0 的二进制，K90 无法加载 |
| `build_deps.sh` | `IOS_MIN_VER` 默认固定为 `26.0` | 让静态依赖也以 iOS 26 为最低版本编译 |
| `pkg/.../AppleAuthImporter.app/Info.plist` | `LSMinimumSystemVersion` 27.0 → 26.0 | K90 系统版本 |
| `pkg/.../TweakInject/AuthCompat.plist` | 从 `Executables` 移除 `mobileactivationd`、`installd` | K90 的 `libannibale-tweaks` 把这两个进程列为硬排除，普通 Tweak 注入不会生效；保留在 filter 里只会造成误解 |
| `pkg/.../TweakInject/AuthCompat.plist` | 增加 `Filter.Mode = Any` | K90 的 `annibale_tweak_filter.h` 默认把 Bundles/Executables/Classes 做 AND；iAuth 的 plist 同时列了两类，若不设 Any，`appstored`/`akd` 等（bundle id 不在列表里）不会被加载 |
| `README.md` | 加 K90 fork 说明 | 避免把上游 iDroid 安装说明直接套到 K90 |

**核心逻辑改动**：`src/auth_compat.mm` 增加了 K90 风格的自充触发（`fp_maybe_trigger_auto_enroll`），`src/idroid_anisetted.mm` 增加了 `/v1/fairplay/auto_enroll` 与 credential 导入；其他模块仍以 iAuth 上游逻辑为主。`AuthCompat.mm` 里仍保留 `installd`/`mobileactivationd` 的条件钩子代码，但因 filter 不再注入它们而不会运行；如果 K90 实际流程需要这些钩子，需要另找注入方式，不能简单放开 K90 硬排除列表。

**K90 注入链核对**：`annibale_exec_inject.h` 会扫描已启用 tweak 的 `Filter.Executables` 和解析后的 `Bundles`，把非 denylist 目标加入 `kern.exec_inject` 的 `/annibale/lib/libannibale-tweaks.dylib <targets>` 子句（4094 B 预算）。因此 `appstored`、`akd` 等系统进程能否加载 AuthCompat 取决于本 plist 的 Executables/Bundles 是否列全；`installd`/`mobileactivationd` 仍会被 K90 硬排除。用户必须先在 K90 控制里打开 Rootless、ElleKit 与「插件注入」，再由 `annibale-settingsd` 同步目标；安装/开关后通常需要注销或重启使目标进程重新拉起。

## 3. 构建（需要 macOS + Xcode）

构建环境要求与上游相同（macOS + Xcode、cmake、git、curl、python3；`build_deps.sh` 会拉取并编译 MbedTLS、apple-auth、Unicorn、iOSStore 等依赖）：

```sh
cd packages/userland/k90as-auth
./build.sh
```

预期输出（未验证）：

```text
out/dev.k90as.appleauth_0.7.0-k90.0_iphoneos-arm64.deb    # Rootless (/var/jb)
out/dev.k90as.appleauth_0.7.0-k90.0_iphoneos-arm64e.deb   # RootHide
```

K90 使用 **Rootless** 时选 `iphoneos-arm64` 包。**首轮 CI 构建已成功**：[run 52437284507](https://github.com/ZHAOTXUE/k90-Rootless-fairplayd/actions/runs/52437284507)（`macos-15`，显式选择 Xcode 26；host-tests 与插件构建均成功；artifact `k90as-auth-debs`，4,979,330 字节）。artifact 已下载并在本地拆包核对：
- zip SHA-256 `2BFB2865…D1DE3`，Rootless `.deb` `C1867888…85A8`，RootHide `.deb` `B437B989…EE9D`；
- Rootless 包 `dev.k90as.appleauth_0.7.0-k90.0_iphoneos-arm64.deb`，`AuthCompat.plist` 6 bundles/24 executables，无 `installd`/`mobileactivationd`；
- `idroid-anisetted` 含 `/v1/fairplay/auto_enroll`，`AuthCompat.dylib` 含 `fp_maybe_trigger_auto_enroll`；`AuthCompat`/导入器 arm64e，daemon 按设计混合 arm64/arm64e。
- 该 K90.0 包的 Description 仍写“self-enrollment is not yet included”，已过期；源码已更新到 `0.7.0-k90.2`（修正描述、导入器显示名/包 ID，并加 `Filter.Mode=Any`）。**尚未安装到 K90**。
- 第二轮构建 [run 52445197582](https://github.com/ZHAOTXUE/k90-Rootless-fairplayd/actions/runs/52445197582)（`macos-26`、Xcode 26.6、iOS SDK 26.5，提交 `973b765`）成功，并把 K90.0 `.deb` 发布到 `ci-artifacts` 分支（Rootless `c6b2afd9…3795`，RootHide `0f21b91a…c574`）；`ci-artifacts/SHA256SUMS` 与下载文件一致。

仓库根目录的工作流 [`.github/workflows/build-k90-plugin.yml`](../../../.github/workflows/build-k90-plugin.yml) 会在公开仓库的 macOS runner 上构建；失败时把 `build.log` 推到 `ci-logs` 分支。K90 官方文档明确 iAuth 不在 K90 支持范围内，因此 CI 构建成功不代表功能可用。

本地可先运行不依赖 Xcode 的静态检查（当前已通过）：

```sh
python3 scripts/check-k90-plugin.py
```

它只检查包名/版本/plist/filter/脚本语法/兼容矩阵，不编译，也不代表可在 K90 上运行。

> 上游 `build.sh` 会按 SDK 版本自动设置 min OS；本 fork 已改为默认 `26.0`。若用 Xcode 27 SDK 编译，请确认代码没有直接调用 iOS 27 才有的符号，然后再决定是否保留 min 26.0。

## 4. K90 运行前提与启用方式

K90 的 Rootless 与插件注入默认关闭（见 K90 官方 `docs/k90-control.md` 与 `docs/plan/2026-12-27-control-app-rootless-and-settings-expansion.md`）：

1. 在 K90 控制中启用 **无根环境（Rootless）**，确认 `/var/jb` 来自 K90 管理的 procursus；安装 **ElleKit**（`ellekit >= 1.2`）。
2. 安装本包（通过 Sileo 源或手动 `.deb`）。
3. 在 K90 控制中启用 **插件注入**（`/private/var/annibale-settings/tweaks.enabled`）；`AuthCompat.dylib` 才会被加载。
4. 在 K90 控制或 `/private/var/annibale-settings/jb-daemons.enabled` 中允许三个 LaunchDaemon：
   - `dev.idroid.ext.anisetted`
   - `dev.idroid.ext.nacd`
   - `dev.idroid.ext.fairplayd`
   K90 的 iOS launchd 不读 `/var/jb/Library/LaunchDaemons`，必须经 `annibale_jb_daemons` 的允许列表启动；安全模式会跳过全部第三方 daemon 与插件。
5. 可能需要 respring 或重启，才能让 `annibale-settingsd` 重新加载 daemon 列表和 `AuthCompat`。

**不要**在未备份、未使用测试 Apple Account 的情况下安装。K90 官方文档明确写明 iAuth 0.6.0 不在 K90 iOS 26.6.2 的适用范围内；本 fork 是实验性移植。

## 5. 尚未解决的 K90 关键缺口

### 5.1 端侧 FairPlay 凭证生成

iAuth `idroid-fairplayd` 不能自行生成 16 字节 FairPlay 凭证：它只支持导入用户自己的 `.fpauth`（Apple Silicon Mac 导出）或 16 字节凭证（`POST /v1/fairplay/import`，`application/octet-stream`，body 恰为 16 字节）。没有凭证时，`cryptid=1` 的 App Store 应用仍无法离线解密启动。

社区 K90 插件描述声称“机内自生成 16 字节 FairPlay 凭证”，这部分**不在 iAuth 里**。当前进展：

- 已从 NX789J（commit `64426ec1`）移植 `redwood_fp_enroll.{h,cpp}`、`redwood_fp_enroll_assets.h` 到 [`src/fp_enroll/`](src/fp_enroll/)，保留 GPL-3.0 头和 appleseum 署名；并已加入 `idroid-anisetted` 的编译/链接行。
- 已在 `idroid-anisetted.mm` 增加 `POST /v1/fairplay/auto_enroll`（调用 Apple `commerce/machine/authorize`、解 keybag、把 16 字节 credential 经回环 HTTP 导入 `idroid-fairplayd`），并在 `auth_compat.mm` 的 `appstored` buy 请求捕获处异步触发；已加入 5 台授权上限标记与已有 credential 跳过逻辑。
- 已在 Linux 宿主上跑通 `tests/test_fp_enroll_host.py` 的 7 组 ASan/UBSan 测试（32 个 kbsync 向量、keybag 派生、SIDB、端到端合成授权、篡改拒绝），需要 MbedTLS 3.6.2。
- **尚未完成/未验证**：上述端点与触发代码已在 `macos-15`/Xcode 26 的 CI 中**编译通过**，但未在 K90 真机上试过；`idroid-fairplayd` 仍依赖 `installd` 钩子/安装后解密路径（见 5.2 与 K90-FP-ENROLL §5），所以不能认为“自充 + 离线解密”已闭环。完整接口设计见 [K90-FP-ENROLL.md](K90-FP-ENROLL.md)。
- 另一个未验证点：iAuth 的 `idroid-fairplayd` 依赖 `installd` 钩子接受解密后二进制，而 K90 硬排除 `installd`；即使凭证能生成，安装链可能仍需改为“安装后离线解密/重签”路径（见 5.2 与 K90-FP-ENROLL §5）。

### 5.2 注入目标缺失

- `mobileactivationd`：iAuth 用它做本机激活态钩子；K90 的 Tweak 加载器硬排除它。没有它，K90 上 Apple ID 登录/设置页可能遇到激活态问题（未验证）。
- `installd`：iAuth 用它做 FairPlay 解密后二进制校验；K90 同样硬排除。纯插件路线不能改 `etc/inject.conf`（那会需要改 `boot_a`）。需要看社区 K90 插件如何绕过（例如安装后离线处理、改用 appstored/LaunchDaemon 流程），或验证 K90 本身是否不需要它。
- 这两项目前只是从 filter 移除，**不是已经解决**。

### 5.3 版本与依赖差异

- iAuth 目标 iDroid（iOS 27.2.1）；K90 是 iOS 26.6.2。私有类、selector、守护进程行为和系统框架版本可能不同，本 fork 尚未在 K90 上编译或运行。
- iAuth 的 NAC 依赖 macOS `27.0.1 (26A434)` 的 `AppleAccount` 资产和 Unicorn；K90 是否能直接使用同一资产/版本声明，需要真机验证。NX789J 也使用 `26A434`，这是有利线索，但不等于已证明。
- 上游仍限制第三方应用「通过 Apple 登录」、Apple Music、iCloud 云盘等功能；APNs 推送不在 iAuth 功能集内。K90 的完整 iCloud/APNs 仍需要额外工作。

### 5.4 安全/合规

- 本包会接收 Apple ID 登录、2FA、Anisette/NAC 令牌与 FairPlay 凭证；只从自己构建或经过审计的来源安装。不要使用主 Apple ID。
- GPL-3.0：本目录及衍生产物必须提供对应源码；保留上游版权与署名。
- 端侧 FairPlay 自充比“导入用户自己的授权”更接近自动 DRM 授权，涉及 Apple 服务条款与账号风险；在决定实现前需单独评估。

## 6. 下一步（按优先级）

1. 在 macOS/Xcode（或 macOS CI）上先构建 **未修改逻辑的 K90 fork**，确认 iOS 26 SDK 能编译、依赖可拉取、`.deb` 结构正确。
2. 在 K90 上按第 4 节安装并做最小测试：daemon 是否被 `annibale_jb_daemons` 拉起、`AuthCompat` 是否被 K90 的 tweak loader 加载、Apple ID 登录是否能过；记录日志（脱敏）。
3. 根据测试决定 `mobileactivationd`/`installd` 是否需要替代注入；不要提前修改 K90 硬排除列表。
4. 接入 FairPlay 凭证生成组件，并验证 `idroid-fairplayd` 自动解密链路。
5. 再评估 iCloud 同步、APNs、2FA 自充；不要在没有回退与测试账号的情况下并行推进。

### 6.1 Phase B：端侧 APNs 身份签发（0.7.0-k90.3，待构建/真机验证）

- `idroid-nacd` 新增 NX789J 移植的 `apns_mint.inc` / `rw_apns_crypto.h`：
  - 从 Apple 固定 CDN 恢复包抽取 macOS 27.0.1 (26A434) `apsd`（SHA-256 校验，按需缓存 `apsd_26A434`）；
  - RSA-1024 密钥 + PKCS#10 CSR + `albert.apple.com`（macOS 设备激活）+ Unicorn FairPlay 签名；
  - 输出 `apns_identity.p12` 到 rootless 状态目录和 `/private/var/mobile/Library/ApplePushService/`（0600 mobile）。
- `idroid-nacd` 接口：`GET /v1/apns/status`、`POST /v1/apns/mint[?force=1]`，以及 CLI `--apns-status` / `--mint-apns`。
- `AuthCompat` 新增 `apsd_identity.inc`：在 `apsd` 加载 p12、`APSIdentityUtilities` 四个开关、`APSKeychainClientIdentityProvider` 两个方法；不写入任何密钥。
- 约束：`albert.apple.com` 的 FairPlay 门禁可能变化；APNs 仅解决推送，不自动修复 iCloud 同步（iCloud Stage 2 仍需 `sbd`/`bird`/`cloudd` 等）。不要提交 p12、token 或设备标识。

### 6.2 iCloud Stage 2（0.7.0-k90.4/k90.5，进行中）

- `AuthCompat` 扩展 `com.apple.sbd`、`bird`、`cloudphotod`、`syncdefaultsd`、`dataaccessd`、`calaccessd`、`ProtectedCloudKeySyncing`、`icloudmailagent`、`com.apple.CloudDocs.iCloudDrive` 等目标；
- `function_hooks.mm` 为这些进程启用 `akpu -> cku` Keychain 兼容；`cloudd` 等加入 iCloud 身份对齐；
- 停止在 `accountsd` 中跳过 `BRAccountNotificationPlugin`，让 `bird`/FileProvider 能收到账户变更（K90 原生 APFS 支持 ACL）；
- 实测仍需继续验证 Notes/CloudKit（PCS）与 iCloud Drive（FileProvider/bird）；必要时再移植 NX789J 的 `cloudd` C2/Persona 钩子。

## 7. 许可与署名

- 本目录整体按 **GPL-3.0** 分发；见 [LICENSE](LICENSE)。上游 `site/`、`repo/`、`docs/` 保留其原有内容。
- 原 iAuth 作者：weishu；上游仓库：`tiann/iauth`；本 fork 的 K90 修改由 K90 Apple Services 项目维护，保留上游版权与历史。
- 本 fork 与 Apple、Xiaomi/REDMI、iDroid 或 iAuth 上游均无隶属关系。



