// SPDX-License-Identifier: GPL-3.0-or-later
//
// APNs client identity injection for K90's apsd (included by auth_compat.mm).
// Ported from nx789j-hakios-ios26 inject_store26.m PART 4F (GPL-3.0-or-later):
// https://github.com/GIT-LINCC/nx789j-hakios-ios26
//
// Loads an Apple-issued apns_identity.p12 into memory, disables the BAA /
// multi-identity probes, and serves the identity through the legacy
// APSKeychainClientIdentityProvider path. The P12 is minted on-device by
// idroid-nacd; this file never contains private keys or certificates.

static pthread_mutex_t g_apsd_id_mu = PTHREAD_MUTEX_INITIALIZER;
static SecIdentityRef g_apsd_identity = nullptr;
static int64_t g_apsd_last_attempt_ms = 0;
static bool g_apsd_logged_miss = false;
static bool g_apsd_logged_loaded = false;

static const char* const kApsdP12FallbackPath =
    "/private/var/mobile/Library/ApplePushService/apns_identity.p12";

static BOOL (*orig_aps_util_baa_enabled)(id, SEL) = nullptr;
static BOOL (*orig_aps_util_use_multi)(id, SEL) = nullptr;
static BOOL (*orig_aps_util_dev_id_supported)(id, SEL) = nullptr;
static BOOL (*orig_aps_util_albert_supported)(id, SEL) = nullptr;
static void (*orig_aps_kc_copy_identity)(id, SEL, SecIdentityRef*) = nullptr;
static BOOL (*orig_aps_kc_has_underlying_changed)(id, SEL) = nullptr;

static std::string apsd_p12_primary_path() {
  return std::string(idroid_jbpath("/var/db/idroid-auth/apns_identity.p12"));
}

static bool apsd_read_p12_file(const std::string& path, std::vector<uint8_t>& out) {
  out.clear();
  int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
  if (fd < 0) return false;
  struct stat st{};
  if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 128 ||
      st.st_size > 65536 || (st.st_mode & 077) != 0) {
    close(fd);
    return false;
  }
  out.resize(static_cast<size_t>(st.st_size));
  size_t off = 0;
  while (off < out.size()) {
    ssize_t n = read(fd, out.data() + off, out.size() - off);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) {
      out.clear();
      close(fd);
      return false;
    }
    off += static_cast<size_t>(n);
  }
  close(fd);
  return true;
}

static void apsd_load_identity_locked() {
  std::vector<uint8_t> p12;
  std::string chosen;
  if (apsd_read_p12_file(apsd_p12_primary_path(), p12)) {
    chosen = "primary";
  } else if (apsd_read_p12_file(kApsdP12FallbackPath, p12)) {
    chosen = "fallback";
  } else {
    if (!g_apsd_logged_miss) {
      g_apsd_logged_miss = true;
      logf("APNs  no readable apns_identity.p12 yet (apsd identity stays native)");
    }
    return;
  }

  @autoreleasepool {
    NSData* p12Data = [NSData dataWithBytes:p12.data() length:p12.size()];
    NSDictionary* opts = @{
      (__bridge id)kSecImportExportPassphrase : @"",
    };
    CFArrayRef items = nullptr;
    OSStatus st = SecPKCS12Import((__bridge CFDataRef)p12Data,
                                  (__bridge CFDictionaryRef)opts, &items);
    if (st != errSecSuccess || items == nullptr) {
      logf("APNs  SecPKCS12Import failed status=%d bytes=%zu (identity stays native)",
           static_cast<int>(st), p12.size());
      return;
    }
    for (CFIndex i = 0; i < CFArrayGetCount(items); ++i) {
      CFTypeRef elem = CFArrayGetValueAtIndex(items, i);
      if (elem == nullptr || CFGetTypeID(elem) != CFDictionaryGetTypeID()) continue;
      CFTypeRef val = CFDictionaryGetValue(static_cast<CFDictionaryRef>(elem), kSecImportItemIdentity);
      if (val == nullptr || CFGetTypeID(val) != SecIdentityGetTypeID()) continue;
      SecIdentityRef ident = const_cast<SecIdentityRef>(static_cast<const __SecIdentity*>(val));
      SecCertificateRef cert = nullptr;
      SecKeyRef key = nullptr;
      OSStatus cs = SecIdentityCopyCertificate(ident, &cert);
      OSStatus ks = SecIdentityCopyPrivateKey(ident, &key);
      if (cs == errSecSuccess && cert != nullptr && ks == errSecSuccess && key != nullptr) {
        g_apsd_identity =
            const_cast<SecIdentityRef>(static_cast<const __SecIdentity*>(CFRetain(ident)));
        if (!g_apsd_logged_loaded) {
          g_apsd_logged_loaded = true;
          logf("APNs  loaded apns_identity.p12 from %s (%zu bytes); serving software identity",
               chosen.c_str(), p12.size());
        }
      }
      if (cert != nullptr) CFRelease(cert);
      if (key != nullptr) CFRelease(key);
      if (g_apsd_identity != nullptr) break;
    }
    CFRelease(items);
  }
  if (g_apsd_identity == nullptr) {
    logf("APNs  apns_identity.p12 parsed but no usable identity (identity stays native)");
  }
}

static SecIdentityRef apsd_copy_cached_identity() {
  if (!g_is_apsd) return nullptr;
  pthread_mutex_lock(&g_apsd_id_mu);
  if (g_apsd_identity != nullptr) {
    SecIdentityRef out =
        const_cast<SecIdentityRef>(static_cast<const __SecIdentity*>(CFRetain(g_apsd_identity)));
    pthread_mutex_unlock(&g_apsd_id_mu);
    return out;
  }
  int64_t now = monotonic_ms();
  if (g_apsd_last_attempt_ms == 0 || (now - g_apsd_last_attempt_ms) >= 5000) {
    g_apsd_last_attempt_ms = now;
    apsd_load_identity_locked();
  }
  SecIdentityRef out = g_apsd_identity
      ? const_cast<SecIdentityRef>(static_cast<const __SecIdentity*>(CFRetain(g_apsd_identity)))
      : nullptr;
  pthread_mutex_unlock(&g_apsd_id_mu);
  return out;
}

static bool apsd_has_identity() {
  SecIdentityRef ident = apsd_copy_cached_identity();
  if (ident != nullptr) {
    CFRelease(ident);
    return true;
  }
  return false;
}

static BOOL hook_aps_util_baa_enabled(id self, SEL _cmd) {
  if (g_is_apsd && apsd_has_identity()) return NO;
  BOOL (*fn)(id, SEL) = orig_aps_util_baa_enabled;
  return fn ? fn(self, _cmd) : NO;
}

static BOOL hook_aps_util_use_multi(id self, SEL _cmd) {
  if (g_is_apsd && apsd_has_identity()) return NO;
  BOOL (*fn)(id, SEL) = orig_aps_util_use_multi;
  return fn ? fn(self, _cmd) : NO;
}

static BOOL hook_aps_util_dev_id_supported(id self, SEL _cmd) {
  if (g_is_apsd && apsd_has_identity()) return NO;
  BOOL (*fn)(id, SEL) = orig_aps_util_dev_id_supported;
  return fn ? fn(self, _cmd) : NO;
}

static BOOL hook_aps_util_albert_supported(id self, SEL _cmd) {
  if (g_is_apsd && apsd_has_identity()) return YES;
  BOOL (*fn)(id, SEL) = orig_aps_util_albert_supported;
  return fn ? fn(self, _cmd) : NO;
}

static void hook_aps_kc_copy_identity(id self, SEL _cmd, SecIdentityRef* out_identity) {
  if (g_is_apsd) {
    SecIdentityRef ident = apsd_copy_cached_identity();
    if (ident != nullptr) {
      if (out_identity != nullptr) {
        *out_identity = ident;
      } else {
        CFRelease(ident);
      }
      return;
    }
  }
  void (*fn)(id, SEL, SecIdentityRef*) = orig_aps_kc_copy_identity;
  if (fn != nullptr) fn(self, _cmd, out_identity);
}

static BOOL hook_aps_kc_has_underlying_changed(id self, SEL _cmd) {
  if (g_is_apsd && apsd_has_identity()) return NO;
  BOOL (*fn)(id, SEL) = orig_aps_kc_has_underlying_changed;
  return fn ? fn(self, _cmd) : NO;
}

static void install_apsd_identity_hooks() {
  if (!g_is_apsd) return;
  int added = 0;
  if (objc_getClass("APSIdentityUtilities") != Nil) {
    added += hook_method("APSIdentityUtilities", "baaPushIdentityEnabled", false,
                         (IMP)hook_aps_util_baa_enabled, (IMP*)&orig_aps_util_baa_enabled) ? 1 : 0;
    added += hook_method("APSIdentityUtilities", "useMultiIdentityProvider", false,
                         (IMP)hook_aps_util_use_multi, (IMP*)&orig_aps_util_use_multi) ? 1 : 0;
    added += hook_method("APSIdentityUtilities", "deviceIdentitySupported", false,
                         (IMP)hook_aps_util_dev_id_supported, (IMP*)&orig_aps_util_dev_id_supported) ? 1 : 0;
    added += hook_method("APSIdentityUtilities", "albertIdentitySupported", false,
                         (IMP)hook_aps_util_albert_supported, (IMP*)&orig_aps_util_albert_supported) ? 1 : 0;
  }
  if (objc_getClass("APSKeychainClientIdentityProvider") != Nil) {
    added += hook_method("APSKeychainClientIdentityProvider", "_copyClientIdentityFromKeychain:", false,
                         (IMP)hook_aps_kc_copy_identity, (IMP*)&orig_aps_kc_copy_identity) ? 1 : 0;
    added += hook_method("APSKeychainClientIdentityProvider", "hasUnderlyingIdentityChanged", false,
                         (IMP)hook_aps_kc_has_underlying_changed, (IMP*)&orig_aps_kc_has_underlying_changed) ? 1 : 0;
  }
  if (added > 0) logf("APNs  installed %d apsd identity hook(s)", added);
}
