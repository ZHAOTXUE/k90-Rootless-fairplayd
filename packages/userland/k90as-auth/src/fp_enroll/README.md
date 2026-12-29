# FairPlay enrollment core (from NX789J)

This directory contains the pure-C++20 FairPlay type-2 machine-authorization core
for on-device **16-byte iPhone credential** generation. It is copied from
[GIT-LINCC/nx789j-hakios-ios26](https://github.com/GIT-LINCC/nx789j-hakios-ios26)
(`userland/redwood_fp_enroll.{h,cpp}`, `redwood_fp_enroll_assets.h`) at commit
`64426ec1a394995c97f447dc77f98b1e6725e902`.

- License: **GPL-3.0-or-later** (see headers); protocol constants adapted from
  `hyperion-cs/appleseum` (Apache-2.0, commit 9122070). Keep all upstream headers.
- Dependencies: MbedTLS 3.6.2 only (`aes`, `md5`, `sha1`, `platform_util`,
  `constant_time`); no Apple binaries.
- API: `derive_machine_authorize()`, `import_keybag()`, `extract_sidb_keys()`,
  `unwrap_keybag_to_keys()`.
- Status: **host-tested locally on 2026-12-29** and added to the `idroid-anisetted` compile/link line, but the HTTP auto-enroll endpoint, `AuthCompat` trigger and live Apple authorization are not implemented/verified. See [K90-FP-ENROLL.md](../../K90-FP-ENROLL.md).

Host test:

```sh
cd packages/userland/k90as-auth
K90AS_MBEDTLS_DIR=/path/to/mbedtls-3.6.2 python3 tests/test_fp_enroll_host.py
```

The test covers 32 `appleseum` kbsync vectors, keybag seed/session-key vectors,
SIDB parsing, end-to-end synthetic enrollment, and tamper rejection. It does not
prove that Apple accepts a live enrollment request from K90.
