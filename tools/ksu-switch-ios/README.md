# K90 一键切 iOS（KernelSU 模块）

在**安卓槽**上通过 KernelSU 的模块「执行」按钮，把活动槽位切到 `a`（xnuloader / iOS）并重启。只改活动槽位，不写 `boot_a`/`boot_b`，不刷任何分区。

## 适用前提

仅适用于当前这台 K90 的布局：

- `boot_a` = **xnuloader**（iOS 26）
- `boot_b` = **Android**，当前 Android 运行在 `_b`
- 安卓已安装 **KernelSU**（模块需 root 执行）
- 不要在 Android 系统 OTA 下载/合并期间使用

如果布局相反或以后改过槽位，**不要使用**；脚本会在当前槽位不是 `_b` 时拒绝执行。

## 安装

1. 把 `k90-switch-ios-1.0.0.zip` 放到安卓手机上。
2. 打开 KernelSU 管理器 → 模块 → 安装 → 选择该 zip。
3. 安装后按提示重启安卓（让模块和 `post-fs-data.sh` 生效）。
4. 回到 KernelSU 管理器 → 模块 → `K90 一键切 iOS` → 点 **执行（Action）**。
5. 脚本会：
   - 确认当前槽位为 `_b`；
   - 调 `service call android.hardware.boot.IBootControl/default 9 i32 0`；
   - 调事务 `1` 回读，必须看到 `00000000`（a 槽）才重启；
   - 回读失败或仍为 b 时**不会重启**。

如果 KernelSU 管理器没有「执行」按钮，可用 root 终端手动运行：

```sh
su -c sh /data/adb/modules/k90-switch-ios/action.sh
```

运行日志在 `/data/local/tmp/k90-switch-ios.log`。

## 回 iOS 之后

- iOS 开机后默认进入 iOS 26；`boot_a` 仍是 xnuloader，普通重启会继续进 iOS。
- 想回安卓：开机 xnuloader 5 秒菜单里用音量键选 `Boot Android`，或从安卓伴侣以后切换。
- 本模块不安装任何 Apple 服务包；插件、Python/源等仍在单独的 `k90-apple-services` 项目里。

## 回退

- 在 KernelSU 管理器里禁用/卸载 `K90 一键切 iOS` 模块即可。
- 它只改活动槽位，不会改 `boot_a`/`boot_b` 内容；禁用后不影响安卓启动。
- 如果当前已经在 iOS/a 槽，脚本不会再切槽，只会提示无需切换（本模块在安卓上运行）。

## 验证记录（宿主侧）

- 已用 K90 的 `boot_a`/`boot_b` 头核对：`boot_a` 为 v1 xnuloader（page 2048、gzip），`boot_b` 为 v4 Android。
- 已用 AIDL 事务 `9 i32 0` 实测切槽成功；事务 `1` 回读为 `00000000`，重启后进入 iOS。
