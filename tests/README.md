# 测试目录

**Phase 0：尚无自动化测试。** 测试矩阵见 [docs/phase0/05-test-and-acceptance.md](../docs/phase0/05-test-and-acceptance.md)。

计划：

- 移植 NX789J 的 host 测试（FairPlay 核心、App Store/2FA 逻辑、APNs 加密打包等）到本项目；
- 为 K90 的注入目标、`kern.exec_inject` 预算、Tweak 过滤器和 `annibale_jb_daemons` 允许列表补充宿主测试；
- 编写真机验收记录模板，确保所有证据脱敏；
- 在 `compat/k90-vX.Y.Z.json` 中记录测试状态；未通过测试不得发布。

当前 `compat/k90-v0.3.11.json` 的 `verification` 全部为构建/真机未验证状态。
