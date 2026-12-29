# GitHub Actions 构建（无本地 Mac）

当前仓库没有配置 GitHub remote；工作流已准备好，推到公开仓库后自动运行。

## 1. 创建并推送

在 GitHub 创建一个**空的公开仓库**（不要初始化 README / .gitignore / license），然后：

```powershell
cd D:\hackios-k90\k90-apple-services
git remote add origin https://github.com/<用户名>/<仓库名>.git
git push -u origin main
```

如果本地已有 `origin`，先 `git remote set-url origin <URL>`；如果远端已有提交，先 `git pull --rebase origin main` 再推。公开仓库的标准 macOS runner 免费；私有仓库的 macOS 分钟数计费。

## 2. 工作流

`.github/workflows/build-k90-plugin.yml` 有两个并行 job：

| job | runner | 内容 |
|---|---|---|
| `host-tests` | `ubuntu-latest` | 运行 `scripts/check-k90-plugin.py`、iAuth 的 jbroot/filter 测试、FairPlay 自充核心 7 组宿主测试（MbedTLS 3.6.2） |
| `build-plugin` | `macos-26`（默认 Xcode 26.6、iOS 26.5/26.6 SDK；`macos-15` 也验证过，但需显式选 `Xcode_26`） | 打印 Xcode/iOS SDK，执行 `packages/userland/k90as-auth/build.sh`，上传 `.deb` artifact |

触发方式：push 到 `main`（命中 `packages/userland/k90as-auth/**` 或工作流文件），或在 Actions 页面选择 `Build K90 Apple Auth plugin (experimental)` → **Run workflow**。

## 3. 预期产物

```text
out/dev.k90as.appleauth_0.7.0-k90.0_iphoneos-arm64.deb    # Rootless，K90 用这个
out/dev.k90as.appleauth_0.7.0-k90.0_iphoneos-arm64e.deb   # RootHide（备用）
```

**这些是未验证的实验产物**：没有在 K90 上安装或测试；不要直接当可用的 Apple 服务插件。

## 3.1 首轮构建结果

- 运行：[run 52437284507](https://github.com/ZHAOTXUE/k90-Rootless-fairplayd/actions/runs/52437284507)，提交 `c8da303`。
- `macos-15` runner 默认 Xcode 16.4，没有 iOS 26 SDK；工作流会显式选择最新的 `Xcode_26*.app`（本次为 Xcode 26.x）。
- `host-tests`：成功（静态检查、iAuth jbroot/filter 测试、FairPlay 自充核心 7 组宿主测试）。
- `build-plugin`：成功（编译、打包、上传 `k90as-auth-debs`，artifact 大小 4,979,330 字节）。
- 构建产物已下载并本地拆包核对（不是 CI 侧哈希比对）：zip SHA-256 `2BFB2865D69F88C092A23BCFC40215C1CC7381699071EEDB7196F8DC192D1DE3`；Rootless `.deb` SHA-256 `C18678889C4C1A32426623616F219F10376F415BC6BE04EB838274486D0B85A8`，RootHide `.deb` SHA-256 `B437B9896009C53B75C2602D695B21A71986AFA23C5790755EC24B48C599EE9D`。
- 拆包结果：Rootless 包 `Package: dev.k90as.appleauth`、`Version: 0.7.0-k90.0`、`Architecture: iphoneos-arm64`；`AuthCompat.plist` 为 6 个 bundle、24 个 executable，无 `installd`/`mobileactivationd`；`idroid-anisetted` 含 `/v1/fairplay/auto_enroll`，`AuthCompat.dylib` 含 `fp_maybe_trigger_auto_enroll`；`AuthCompat.dylib` 与导入器为 arm64e，三个 daemon 按设计混合 arm64/arm64e。
- 该 K90.0 包的 `Description` 仍写“FairPlay self-enrollment is not yet included”，已过期；源码已更新为 `0.7.0-k90.2`（修正描述、导入器显示名/包 ID，并加 `Filter.Mode=Any`），待新构建。
- **尚未安装到 K90**；不构成功能可用证明。
- 成功构建后，工作流还会把 `.deb`、`build.log`、`BUILD-INFO.txt` 和 `SHA256SUMS` 推到 `ci-artifacts` 分支（无需 GitHub 登录即可用 git 获取）：`git fetch origin ci-artifacts`。失败时则把 `build.log` 推到 `ci-logs` 分支。
- 第二轮构建 [run 52445197582](https://github.com/ZHAOTXUE/k90-Rootless-fairplayd/actions/runs/52445197582)（提交 `973b765`）在 `macos-26` 上成功：Xcode 26.6 (17F113)、iOS SDK 26.5。其 K90.0 `.deb` 已发布到 `ci-artifacts`，`SHA256SUMS` 与下载文件一致：Rootless `c6b2afd9…3795`，RootHide `0f21b91a…c574`。
- **K90.1/K90.2 构建尚未发生**：K90.1 改了包描述/导入器名称，K90.2 给 `AuthCompat.plist` 加了 `Filter.Mode=Any`（K90 loader 默认 AND，不加会导致 `appstored` 等不加载）。待新构建成功后更新本节和兼容矩阵。

## 4. 首次构建常见失败

- runner 的 `macos-latest` 没有 iOS 26 SDK：看 `Show Xcode and iOS SDK` 步骤的 `xcrun --sdk iphoneos --show-sdk-version`；
- iAuth 0.7.0 原本面向 iOS 27.2.1，iOS 26 SDK 编译可能遇到私有/新 API；
- `fetch_deps.sh` 拉取依赖或 `cmake`/Unicorn 编译失败；
- K90 适配改动（iOS 26.0、包名、filter）导致的编译或打包问题。

失败时把 run URL 或失败步骤日志发来，按日志修。为方便无管理权限时排查，macOS 构建失败时工作流会把 `build.log` 推到 `ci-logs` 分支（不包含凭据/账户数据）；可直接查看 `https://raw.githubusercontent.com/ZHAOTXUE/k90-Rootless-fairplayd/ci-logs/build.log`。构建成功也先只做静态审查，再决定是否在测试机安装；不要用主 Apple ID。
