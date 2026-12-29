# K90 端侧 FairPlay 凭证生成：现状与接入设计

> 状态：**核心算法已移植并通过宿主测试；`idroid-anisetted` 的 `/v1/fairplay/auto_enroll` 端点和 `AuthCompat` 触发已编译进 K90.0 artifact，并在拆包字符串中确认存在；但尚未在 K90 真机上验证。** iAuth 的离线解密仍需安装链验证（见 §5），不能把本页当作已工作功能。

## 1. 为什么需要这一步

iAuth 的 `idroid-fairplayd` 能离线解密 App Store IPA，但要求用户先提供：

- Apple Silicon Mac 导出的 `.fpauth`，或
- 16 字节 iPhone FairPlay credential（`POST /v1/fairplay/import`，`application/octet-stream`，body 恰 16 字节）。

否则 `cryptid=1` 的应用安装后仍无法启动。社区 K90 插件声称“机内自生成 16 字节 FairPlay 凭证”，这一步正是当前 fork 缺失的部分。

## 2. 已移植并验证的部分

`src/fp_enroll/` 现在包含 NX789J 的纯 C++20 FairPlay 授权核心（GPL-3.0，来自 commit `64426ec1`）：

- `derive_machine_authorize(hw6, dsid, kbsync[212], payload[52])`；
- `import_keybag()` / `extract_sidb_keys()` / `unwrap_keybag_to_keys()`；
- `AccountKey.credential = model_key ^ 0x30`，16 字节；
- 仅依赖 MbedTLS 3.6.2，无 Apple 二进制。

2026-12-29 在 Linux 宿主上运行 `tests/test_fp_enroll_host.py`（clang + ASan/UBSan + MbedTLS 3.6.2）通过 7 组测试：32 个 kbsync 向量、keybag 派生、SIDB、端到端合成授权及篡改拒绝。**这证明核心算法可移植，不证明真实 Apple 授权会成功。**

## 3. 参考的 NX789J 流程

NX789J 的 `userland/redwood_anisetted.mm` 已有完整自动授权函数 `FairPlayAutoEnroll::enroll_sync`（约 3.2k–3.7k 行），`userland/inject_store26.m` 在 `appstored` 的购买/下载请求里捕获 `dsid`、`X-Token`、buy host、storefront 后，异步 `POST /v1/fairplay/auto_enroll`。主要步骤：

1. 从 Anisette 状态取得 `store_guid`（12 位 hex，取前 6 字节作 `hw6`）、GSA ADI 头、Store AMD 头、`device_id`、`local_user_hash`、`routing_info`。
2. `derive_machine_authorize(hw6, dsid, kbsync, payload)`。
3. 向 buy host（默认 `https://buy.itunes.apple.com/commerce/machine/authorize`）发 `application/x-apple-plist` 请求，plist 键包括 `kbsync`、`guid`、`machineName`、`ownerDsid`、`needDiv=1`、`xToken`、`reason=refetchApps`，并带 `X-Token`、`X-DSID`、`X-Apple-Store-Front`、`X-Apple-I-MD*`、`X-Apple-AMD*` 等头。
4. 解析返回 plist 的 `keybag`；`unwrap_keybag_to_keys()` 解出 `user_id` 与多组 `(key_id, credential)`。
5. 把 16 字节 credential 写入 `idroid-fairplayd` 可用的 credential store；处理 5 台电脑授权上限（`failureType` `2015`/`3005`/`5002` 等）、退避和 401 过期。
6. 成功后触发离线解密扫描；不要记录 token、X-Token 或明文 credential。

## 4. 接入 iAuth（K90 建议实现）

### 4.1 在 `idroid-anisetted` 增加自动授权端点

- 路由：`POST /v1/fairplay/auto_enroll`（JSON body：`dsid`、`x_token`、`storefront`、`pod?`、`force?`），**已写入源码**；调用 Apple 的 `commerce/machine/authorize`，解出 16 字节 credential 后通过回环 HTTP 导入 `idroid-fairplayd`（`POST /v1/fairplay/import`）。
- 复用 iAuth 的 `AuthState`：`store_guid`、GSA/Store profile 头、`device_id`、`local_user_hash`、`routing_info` 都已存在；需要确认 `store_guid` 与 NX 的 `hw6` 语义一致（都为 6 字节 Android/ADI 设备标识）。
- 将 iAuth 的 `/kbsync` 与 NX 的 `derive_machine_authorize` 区分开：前者是通用 ADI KBSYNC，后者是绑定 `(hw6, dsid, payload)` 的 FairPlay 型 212 字节 kbsync；不能混用。
- 成功后不要直接写 iAuth 内部结构：调用 `idroid-fairplayd` 的 `POST /v1/fairplay/import`（每个 credential 16 字节）导入，保持两个 daemon 的存储格式解耦。
- 状态/退避（可按 NX 的 `fp_enroll_state.json` 精简）：`limit_reached_dsids`、`last_dsid`、`last_attempt_ts`、`backoff_until_ms`；不要永久重试超限账号。

### 4.2 在 `auth_compat.mm` 触发

- `AuthCompat` 已捕获 App Store 请求的 `X-Token`、DSID、storefront（`g_dd_*`）；**已在 `dd_capture_request` 中异步触发** `POST /v1/fairplay/auto_enroll`（`appstored`、buy 请求、DSID + X-Token 齐全，按 DSID 120 秒退避）。
- 参考 NX 的 `rw_fp_should_auto_enroll`：只在 `appstored`、回环地址、`dsid != 0`、有 `x_token`、当前 DSID 未成功、未在 120 秒退避内时触发。
- 加一个“已有 credential 就跳过”的检查；已有 16 字节 credential 时不重复占用 5 台授权。
- 只使用回环 HTTP；不要跨进程读/写 token 日志。

### 4.3 构建接线

- `src/fp_enroll/redwood_fp_enroll.cpp` 已加入 `idroid-anisetted` 的编译/链接行（`build.sh`），它已经链接 MbedTLS；`src/fp_enroll` 已加入 include path。**目前只是编入二进制，尚未有路由调用它。**
- 不需要把 FairPlay 核心放进 `idroid-fairplayd`；它只作为 anisetted 的生成器。
- 编译后先跑 `tests/test_fp_enroll_host.py`，再做 K90 真机验证。
- 若 `idroid-anisetted` 的 `AuthState` 无法提供所需字段，可把自动授权拆成独立 `k90-fpenroll` daemon，经回环 HTTP 从 anisetted 获取 GSA/AMD 头；不要复制整套 iAuth 状态。

## 5. 与离线解密/安装的衔接未解决问题

- iAuth 的 `idroid-fairplayd` 会改写 `AppInstallDownloadTask` 的 `package_url` 指向本地解密 IPA；其 `installd` 钩子（`g_is_installd`）负责让 `installd` 接受解密后的二进制。K90 的 Tweak 加载器硬排除 `installd`，不能加载这些钩子。
- 因此 K90 上即使生成了 credential 并完成离线解密，**安装链仍可能因内容校验失败**。需要验证：
  1. 不注入 `installd` 时，`AppInstallInstallTask` 是否接受 `idroid-fairplayd` 的 IPA；
  2. 若不行，是否改用“安装后离线解密/重签”的 daemon 路径（社区 K90 插件声称“安装后自动离线解密”）；
  3. 是否能把所需校验通过 `appstored`/`AppStore` 侧钩子完成，而不是注入 `installd`。
- **K90 已有证据支持“安装后重签”路线**：K90 基础系统用的是 `MiniAMFI`（trust cache 为空、无 Apple 签名策略，接受 ad-hoc 签名），且 [`tools/k90auto/install-ipa.py`](../../../../phase0/src/k90-top/tools/k90auto/install-ipa.py) 会先把 IPA 内所有 Mach-O 递归 ad-hoc 重签（保留原 entitlements 里的 App Group）再由 `trollstorehelper` 安装。若 App Store 先安装**原始加密包**（Apple 签名可被 `installd` 接受），再对已安装 bundle 调 `idroid-fairplayd` 解密、重新 ad-hoc 签名并刷新 LaunchServices，就无需注入 `installd`。
  - 这条路线尚未实现；需要设备侧 Mach-O ad-hoc 签名器（可移植 `install-ipa.py` 的纯 Python 签名逻辑到 C/ObjC，或复用 rootless 中的 `ldid`/TrollStore 辅助工具），并验证安装后解密能否让已安装应用直接启动、以及能否通过 `LSApplicationWorkspace` 刷新图标。
  - 如果采用该路线，K90 上应关闭 iAuth 的 `AppInstallDownloadTask` 预解密改写（否则会进入依赖 `installd` 的路径），保留下载/购买与账号/Store 适配；具体开关与回滚方案需在真机测试前确定。
- `mobileactivationd` 同样被 K90 硬排除；Apple ID 登录/设置页若依赖激活态钩子，需要真机确认，再决定是否用替代注入。
- 以上两点属于 K90 适配的核心风险，需在构建与真机测试阶段逐项解决。

## 6. 不建议的做法

- 不要直接把 NX789J 整个 `redwood_anisetted.mm` 覆盖 iAuth 的 `idroid_anisetted.mm`；两者对 GSA ADI、Store AMD、SAP、Configurator 和 iAuth 的 Store 流程耦合不同。
- 不要在 `AuthCompat` 内生成或保存 credential；生成逻辑应留在独立 daemon，避免把长密钥/Apple 响应暴露给每个被注入进程。
- 不要让 `auto_enroll` 在用户未登录、未购买或已超限时循环重试；这会放大账号风控。
- 不要把 16 字节 credential、X-Token、keybag 或 SIDB 写入日志、仓库或测试证据。
