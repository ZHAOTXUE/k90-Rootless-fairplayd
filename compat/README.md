# 兼容矩阵

`compat/k90-vX.Y.Z.json` 记录「某个 K90 发布版本 + 某套内核补丁/用户态包」的已验证状态。Phase 0 只有 `k90-v0.3.11.json`，状态为 `research-only`，`artifacts` 为空。

## 1. 字段含义

| 字段 | 含义 |
|---|---|
| `status` | `research-only` / `build-only` / `device-tested` / `release`；没有真机证据不得写 `device-tested`/`release` |
| `k90` | K90 顶层、内核、用户态 commit，iOS/XNU 版本 |
| `reference` | NX789J 参考 commit 与评审基线 |
| `source_hashes` | K90/NX789J 源码 tarball 的 SHA-256 |
| `artifacts` | 已构建的 `boot-ios.img`、内核补丁集、用户态包和 GPL 源码包的 SHA-256/文件名；未构建则为 `null`/空 |
| `features` | 各项能力的状态：`not-started` / `experimental` / `tested` / `unsupported` |
| `verification` | 构建、真机、Apple 服务和测试结果 |
| `build_environment` | 构建机与 Xcode 约束 |
| `blockers` | 当前阻塞项 |

## 2. 更新规则

1. 每个 K90 tag 只新增/更新自己的 `k90-vX.Y.Z.json`，不要覆盖旧版本；旧版本保留其镜像和回退说明。
2. 只有在完成 [05 测试矩阵](../docs/phase0/05-test-and-acceptance.md) 对应门槛后，才能把 `status` 提升；`features` 要写明验证范围（例如 non-ADP、测试账号、是否验证第三方推送）。
3. `artifacts` 中的每个文件都必须能由 `source_hashes` + 补丁集 + 用户态包源码重建；GPL 源码包必须与二进制同时提供。
4. 不把个人设备序列号、Apple ID、token、IMEI/MAC 写进清单。
5. 每次 K90 更新时重新生成清单，不直接沿用旧 `artifacts`。
