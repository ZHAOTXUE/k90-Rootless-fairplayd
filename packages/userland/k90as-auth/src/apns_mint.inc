// SPDX-License-Identifier: GPL-3.0-or-later
//
// On-device APNs identity minting for K90 (included by idroid_nacd.mm).
// Ported from nx789j-hakios-ios26 redwood_nacd.mm / rw_apns_crypto.h
// (GPL-3.0-or-later): https://github.com/GIT-LINCC/nx789j-hakios-ios26
//
// The macOS 27.0.1 (26A434) apsd image is extracted from Apple's pinned
// restore archive, never shipped in this package. Only the FairPlay activation
// signer is emulated; the RSA-1024 key and issued P12 remain on-device.

constexpr const char* kApsdImagePath =
    "/System/Library/PrivateFrameworks/ApplePushService.framework/apsd";
constexpr const char* kApsdSha256 =
    "31f8c66c156050454a3545136098aa1eeddd864f19c59672618198cdef98834f";
constexpr uint64_t kApsdSignFnOffset = 0x1287ccULL;
constexpr uint64_t kApsdLoadBase = 0x0000'0004'0000'0000ULL;
constexpr const char* kAlbertMacActivationUrl =
    "https://albert.apple.com/deviceservices/deviceActivation?device=MacOS";
constexpr const char* kApnsP12FallbackDir = "/private/var/mobile/Library/ApplePushService";
constexpr const char* kApnsP12Fallback = "/private/var/mobile/Library/ApplePushService/apns_identity.p12";
constexpr int64_t kApnsRenewMarginDays = 30;
constexpr uid_t kMobileUid = 501;
constexpr gid_t kMobileGid = 501;

struct ApnsStatus {
  bool valid = false;
  bool apsd_cached = false;
  bool needs_renewal = true;
  std::string path;
  std::string issuer;
  time_t not_after = 0;
  int64_t days_remaining = 0;
  std::string last_error;
};

struct ApnsMintResult {
  bool ok = false;
  bool skipped = false;
  bool minted = false;
  size_t p12_bytes = 0;
  std::string issuer;
  time_t not_after = 0;
  int64_t days_remaining = 0;
  int apsd_restarted = 0;
  int64_t duration_ms = 0;
  std::string error;
};

static void apns_store_le32(uint8_t* p, uint32_t v) {
  p[0] = static_cast<uint8_t>(v & 0xffu);
  p[1] = static_cast<uint8_t>((v >> 8) & 0xffu);
  p[2] = static_cast<uint8_t>((v >> 16) & 0xffu);
  p[3] = static_cast<uint8_t>((v >> 24) & 0xffu);
}

static void apns_store_le64(uint8_t* p, uint64_t v) {
  for (int i = 0; i < 8; ++i) p[i] = static_cast<uint8_t>((v >> (i * 8)) & 0xffu);
}

static uint32_t apns_read_le32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
         (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

static bool apns_write_file_atomic_owned(const std::string& path, const void* data, size_t len,
                                         mode_t mode, uid_t uid, gid_t gid) {
  std::string tmp = path + ".tmp";
  int fd = open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, mode);
  if (fd < 0) return false;
  const uint8_t* p = static_cast<const uint8_t*>(data);
  size_t off = 0;
  while (off < len) {
    ssize_t w = write(fd, p + off, len - off);
    if (w < 0 && errno == EINTR) continue;
    if (w <= 0) {
      close(fd);
      unlink(tmp.c_str());
      return false;
    }
    off += static_cast<size_t>(w);
  }
  (void)fchown(fd, uid, gid);
  fchmod(fd, mode);
  fsync(fd);
  close(fd);
  if (rename(tmp.c_str(), path.c_str()) != 0) {
    unlink(tmp.c_str());
    return false;
  }
  return true;
}

static int apns_restart_apsd() {
  int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_ALL, 0};
  size_t sz = 0;
  if (sysctl(mib, 3, nullptr, &sz, nullptr, 0) != 0 || sz == 0) return 0;
  sz += sz / 8 + sizeof(struct kinfo_proc) * 16;
  std::vector<uint8_t> buf(sz);
  if (sysctl(mib, 3, buf.data(), &sz, nullptr, 0) != 0) return 0;
  size_t count = sz / sizeof(struct kinfo_proc);
  const auto* kp = reinterpret_cast<const struct kinfo_proc*>(buf.data());
  int killed = 0;
  for (size_t i = 0; i < count; ++i) {
    if (strcmp(kp[i].kp_proc.p_comm, "apsd") == 0 && kp[i].kp_proc.p_pid > 1) {
      if (kill(kp[i].kp_proc.p_pid, SIGTERM) == 0) ++killed;
    }
  }
  return killed;
}

static bool apns_validate_p12(const Bytes& p12_bytes, rw_apns::X509BasicInfo& info_out,
                              std::string* err_out = nullptr) {
  info_out = {};
  if (p12_bytes.size() < 128 || p12_bytes.size() > 65536) {
    if (err_out) *err_out = "invalid p12 size";
    return false;
  }
  @autoreleasepool {
    NSData* p12Data = [NSData dataWithBytes:p12_bytes.data() length:p12_bytes.size()];
    NSDictionary* opts = @{ (__bridge id)kSecImportExportPassphrase : @"" };
    CFArrayRef items = nullptr;
    OSStatus st = SecPKCS12Import((__bridge CFDataRef)p12Data,
                                  (__bridge CFDictionaryRef)opts, &items);
    if (st != errSecSuccess || !items) {
      if (err_out) *err_out = "SecPKCS12Import failed status=" + std::to_string(static_cast<int>(st));
      return false;
    }
    bool ok = false;
    for (CFIndex i = 0; i < CFArrayGetCount(items); ++i) {
      CFTypeRef elem = CFArrayGetValueAtIndex(items, i);
      if (!elem || CFGetTypeID(elem) != CFDictionaryGetTypeID()) continue;
      CFTypeRef val = CFDictionaryGetValue(static_cast<CFDictionaryRef>(elem), kSecImportItemIdentity);
      if (!val || CFGetTypeID(val) != SecIdentityGetTypeID()) continue;
      SecIdentityRef ident = const_cast<SecIdentityRef>(static_cast<const __SecIdentity*>(val));
      SecCertificateRef cert = nullptr;
      SecKeyRef key = nullptr;
      OSStatus cs = SecIdentityCopyCertificate(ident, &cert);
      OSStatus ks = SecIdentityCopyPrivateKey(ident, &key);
      if (cs == errSecSuccess && cert && ks == errSecSuccess && key) {
        CFDataRef cdata = SecCertificateCopyData(cert);
        if (cdata) {
          ok = rw_apns::parse_x509_basic_info(CFDataGetBytePtr(cdata),
                                              static_cast<size_t>(CFDataGetLength(cdata)), info_out);
          CFRelease(cdata);
        }
      }
      if (cert) CFRelease(cert);
      if (key) CFRelease(key);
      if (ok) break;
    }
    CFRelease(items);
    if (!ok && err_out && err_out->empty()) *err_out = "p12 missing valid identity or X.509 validity";
    return ok;
  }
}

// Signs the 35-byte SHA-1 DigestInfo with macOS 27.0.1 apsd's statically linked
// FairPlay activation signer. The ephemeral Unicorn arena is freed on return.
static bool apns_sign_albert_digest(const Bytes& apsd_bytes,
                                    const std::array<uint8_t, 35>& digest_info,
                                    Bytes& sig_out, Bytes& chain_out,
                                    std::string* err_out) {
  sig_out.clear();
  chain_out.clear();
  try {
    sap::Image image = sap::Image::open("apsd", apsd_bytes);
    sap::GuestMachine machine;
    sap::SapShims shims;
    shims.install(machine.engine());

    constexpr uint64_t kDataBase = 0x0000'2101'0000'0000ULL;
    machine.engine().mem_map(kDataBase, 4096);
    {
      Bytes z(4096, 0);
      apns_store_le64(z.data(), 0x1122334455667788ULL);
      machine.engine().mem_write(kDataBase, z);
    }

    constexpr uint64_t kTrapBase = 0x0000'2100'0000'0000ULL;
    machine.engine().mem_map(kTrapBase, 4096);
    {
      Bytes z(4096, 0);
      apns_store_le32(z.data(), 0xd65f'03c0u);  // RET
      machine.engine().mem_write(kTrapBase, z);
    }

    uint64_t malloc_addr = shims.resolve("_malloc");
    uint64_t calloc_addr = shims.resolve("_calloc");
    sap::SymbolResolver resolve = [&](const std::string& name) -> uint64_t {
      if (name == "___stack_chk_guard") return kDataBase;
      if (name == "_malloc_type_malloc") return malloc_addr;
      if (name == "_malloc_type_calloc") return calloc_addr;
      try {
        uint64_t a = shims.resolve(name);
        if (a != 0) return a;
      } catch (...) {
      }
      return kTrapBase;
    };

    image.relocate(kApsdLoadBase, resolve);
    sap::EngineMemory memory(machine.engine());
    image.load(memory);

    machine.begin_call();
    uint64_t in_addr = machine.scratch(BytesView(digest_info.data(), digest_info.size()), 64);
    uint64_t sig_addr = machine.scratch({}, 0x100);
    uint8_t sl_init[4];
    apns_store_le32(sl_init, 0x100);
    uint64_t sig_len_addr = machine.scratch(BytesView(sl_init, 4), 16);
    uint64_t chain_addr = machine.scratch({}, 0xfa0);
    uint8_t cl_init[4];
    apns_store_le32(cl_init, 0xfa0);
    uint64_t chain_len_addr = machine.scratch(BytesView(cl_init, 4), 16);

    uint64_t fn_addr = kApsdLoadBase + kApsdSignFnOffset;
    uint64_t rc = machine.invoke(fn_addr,
                                 {in_addr, 0x23, sig_addr, sig_len_addr, chain_addr, chain_len_addr});
    if (auto fault = shims.take_fault()) {
      if (err_out) *err_out = "apsd shim fault: " + *fault;
      return false;
    }
    uint32_t sl = apns_read_le32(machine.engine().mem_read(sig_len_addr, 4).data());
    uint32_t cl = apns_read_le32(machine.engine().mem_read(chain_len_addr, 4).data());
    if (rc != 0 || sl == 0 || sl > 0x100 || cl == 0 || cl > 0xfa0) {
      if (err_out) {
        *err_out = "apsd FairPlay sign failed rc=" + std::to_string(static_cast<int32_t>(rc)) +
                   " sl=" + std::to_string(sl) + " cl=" + std::to_string(cl);
      }
      return false;
    }
    sig_out = machine.engine().mem_read(sig_addr, sl);
    chain_out = machine.engine().mem_read(chain_addr, cl);
    return true;
  } catch (const std::exception& e) {
    if (err_out) *err_out = std::string("apsd Unicorn exception: ") + e.what();
    return false;
  }
}

static std::string apns_primary_path(const std::string& state_dir) {
  return state_dir + "/apns_identity.p12";
}

static bool apns_load_or_fetch_apsd(const std::string& state_dir, Bytes& buf,
                                    std::string* err_out) {
  char sha_hex[65] = {0};
  const std::string cache_path = state_dir + "/apsd_26A434";
  if (read_file_bytes(cache_path, 16 * 1024 * 1024, buf) &&
      verify_sha256(buf.data(), buf.size(), kApsdSha256, sha_hex)) {
    return true;
  }
  int64_t t0 = monotonic_ms();
  uint64_t b0 = assets::detail::fetched_bytes();
  uint64_t r0 = assets::detail::range_requests();
  logf("APNS   extracting macOS 27.0.1 (26A434) apsd via HTTP Range...");
  try {
    auto restore = assets::detail::PinnedRestore::open();
    // apsd is a standalone file on the restore APFS volume, not a dyld-cache
    // image (unlike AppleAccount). Read it directly from the authenticated AEA.
    auto aea = assets::detail::AeaReader::open(restore.remote, restore.file_system);
    auto vol = assets::detail::ApfsVolume::open(aea);
    Bytes exported = vol.read_file(kApsdImagePath);
    if (!verify_sha256(exported.data(), exported.size(), kApsdSha256, sha_hex)) {
      if (err_out) *err_out = std::string("apsd SHA-256 mismatch: ") + sha_hex;
      logf("ERROR  %s", err_out ? err_out->c_str() : "apsd SHA-256 mismatch");
      return false;
    }
    int64_t elapsed = monotonic_ms() - t0;
    double dl_mb = static_cast<double>(assets::detail::fetched_bytes() - b0) / 1e6;
    uint64_t reqs = assets::detail::range_requests() - r0;
    if (write_file_atomic(cache_path, exported.data(), exported.size())) {
      logf("APNS   cached verified apsd_26A434 (%zu B sha256=%.16s dl=%.2fMB reqs=%llu in %lldms)",
           exported.size(), sha_hex, dl_mb, static_cast<unsigned long long>(reqs),
           static_cast<long long>(elapsed));
    } else {
      logf("WARN   verified apsd_26A434 (%zu B) but cache write failed (errno=%d)",
           exported.size(), errno);
    }
    buf = std::move(exported);
    return true;
  } catch (const std::exception& e) {
    if (err_out) *err_out = std::string("apsd extraction failed: ") + e.what();
    logf("ERROR  %s", err_out ? err_out->c_str() : "apsd extraction failed");
    return false;
  }
}

static ApnsStatus apns_inspect_status(const std::string& state_dir) {
  ApnsStatus st;
  st.apsd_cached = (access("/private/var/mobile/Library/ApplePushService/apns_identity.p12", R_OK) == 0);
  const std::string primary = apns_primary_path(state_dir);
  Bytes raw;
  if (read_file_bytes(primary, 65536, raw) || read_file_bytes(kApnsP12Fallback, 65536, raw)) {
    rw_apns::X509BasicInfo info{};
    std::string verr;
    if (apns_validate_p12(raw, info, &verr)) {
      time_t now = time(nullptr);
      st.valid = true;
      st.path = primary;
      st.issuer = info.issuer_cn;
      st.not_after = info.not_after;
      st.days_remaining = (info.not_after > now) ? ((info.not_after - now) / 86400LL) : 0;
      st.needs_renewal = rw_apns::cert_needs_renewal(info.not_after, now, kApnsRenewMarginDays);
    } else {
      st.last_error = verr;
    }
  }
  return st;
}

static bool apns_mint(const std::string& state_dir, ApnsMintResult& res) {
  res = {};
  int64_t t0 = monotonic_ms();
  Bytes apsd_buf;
  if (!apns_load_or_fetch_apsd(state_dir, apsd_buf, &res.error)) return false;

  @autoreleasepool {
    NSDictionary* keyAttrs = @{
      (__bridge id)kSecAttrKeyType : (__bridge id)kSecAttrKeyTypeRSA,
      (__bridge id)kSecAttrKeySizeInBits : @1024,
      (__bridge id)kSecAttrIsPermanent : @NO,
    };
    CFErrorRef cfErr = nullptr;
    SecKeyRef privKey = SecKeyCreateRandomKey((__bridge CFDictionaryRef)keyAttrs, &cfErr);
    if (!privKey) {
      res.error = "SecKeyCreateRandomKey(RSA-1024) failed";
      if (cfErr) CFRelease(cfErr);
      return false;
    }
    SecKeyRef pubKey = SecKeyCopyPublicKey(privKey);
    CFDataRef privData = pubKey ? SecKeyCopyExternalRepresentation(privKey, &cfErr) : nullptr;
    if (cfErr) { CFRelease(cfErr); cfErr = nullptr; }
    CFDataRef pubData = (pubKey && privData) ? SecKeyCopyExternalRepresentation(pubKey, &cfErr) : nullptr;
    if (cfErr) { CFRelease(cfErr); cfErr = nullptr; }
    if (!pubKey || !privData || !pubData) {
      if (privData) CFRelease(privData);
      if (pubData) CFRelease(pubData);
      if (pubKey) CFRelease(pubKey);
      CFRelease(privKey);
      res.error = "RSA-1024 key export failed";
      return false;
    }

    rw_apns::Bytes priv_pkcs1(CFDataGetBytePtr(privData),
                              CFDataGetBytePtr(privData) + CFDataGetLength(privData));
    rw_apns::Bytes pub_pkcs1(CFDataGetBytePtr(pubData),
                             CFDataGetBytePtr(pubData) + CFDataGetLength(pubData));
    CFRelease(privData);
    CFRelease(pubData);
    CFRelease(pubKey);
    auto zero_priv = [&]() { rw_apns::secure_zero(priv_pkcs1.data(), priv_pkcs1.size()); };

    rw_apns::Bytes csr_info = rw_apns::build_pkcs10_csr_info_der(pub_pkcs1, "Client Push Certificate");
    NSData* csrInfoData = [NSData dataWithBytes:csr_info.data() length:csr_info.size()];
    CFDataRef csrSigData = SecKeyCreateSignature(
        privKey, kSecKeyAlgorithmRSASignatureMessagePKCS1v15SHA1,
        (__bridge CFDataRef)csrInfoData, &cfErr);
    CFRelease(privKey);
    if (!csrSigData) {
      if (cfErr) CFRelease(cfErr);
      zero_priv();
      res.error = "SecKeyCreateSignature(CSR SHA-1) failed";
      return false;
    }
    rw_apns::Bytes csr_sig(CFDataGetBytePtr(csrSigData),
                           CFDataGetBytePtr(csrSigData) + CFDataGetLength(csrSigData));
    CFRelease(csrSigData);
    std::string csr_pem = rw_apns::build_pkcs10_csr_pem(csr_info, csr_sig);

    SyntheticIdentity ident = SyntheticIdentity::load_from_state_dir(state_dir);
    NSString* actRand = [[NSUUID UUID] UUIDString];
    NSString* udidStr = [NSString stringWithUTF8String:ident.platform_uuid.c_str()] ?: [[NSUUID UUID] UUIDString];
    NSString* serialStr = [NSString stringWithUTF8String:ident.serial_number.c_str()] ?: @"C02ZJ123MD";
    NSString* prodType = [NSString stringWithUTF8String:ident.hw_model.c_str()] ?: @"Mac14,2";
    NSData* csrPemData = [NSData dataWithBytes:csr_pem.data() length:csr_pem.size()];
    NSDictionary* actDict = @{
      @"ActivationRandomness" : actRand,
      @"ActivationState" : @"Unactivated",
      @"BuildVersion" : @"26A434",
      @"DeviceCertRequest" : csrPemData,
      @"DeviceClass" : @"MacOS",
      @"ProductType" : prodType,
      @"ProductVersion" : @"27.0.1",
      @"SerialNumber" : serialStr,
      @"UniqueDeviceID" : udidStr,
    };
    NSData* actXmlData = [NSPropertyListSerialization
        dataWithPropertyList:actDict format:NSPropertyListXMLFormat_v1_0 options:0 error:nil];
    if (!actXmlData || actXmlData.length == 0) {
      zero_priv();
      res.error = "ActivationInfoXML serialization failed";
      return false;
    }

    auto digest_info = rw_apns::build_sha1_digest_info(
        static_cast<const uint8_t*>(actXmlData.bytes), actXmlData.length);
    Bytes fp_sig, fp_chain;
    if (!apns_sign_albert_digest(apsd_buf, digest_info, fp_sig, fp_chain, &res.error)) {
      zero_priv();
      return false;
    }

    NSDictionary* outerDict = @{
      @"ActivationInfoComplete" : @YES,
      @"ActivationInfoXML" : actXmlData,
      @"FairPlayCertChain" : [NSData dataWithBytes:fp_chain.data() length:fp_chain.size()],
      @"FairPlaySignature" : [NSData dataWithBytes:fp_sig.data() length:fp_sig.size()],
    };
    NSData* outerXmlData = [NSPropertyListSerialization
        dataWithPropertyList:outerDict format:NSPropertyListXMLFormat_v1_0 options:0 error:nil];
    if (!outerXmlData || outerXmlData.length == 0) {
      zero_priv();
      res.error = "outer plist serialization failed";
      return false;
    }
    std::string_view outer_sv(static_cast<const char*>(outerXmlData.bytes), outerXmlData.length);
    std::string form_body = "activation-info=" + rw_apns::url_encode_form_value(outer_sv);

    http::Response resp;
    try {
      http::Request req;
      req.method = "POST";
      req.url = kAlbertMacActivationUrl;
      req.headers.set("Content-Type", "application/x-www-form-urlencoded");
      req.body = Bytes(form_body.begin(), form_body.end());
      resp = http::send(req, 2 * 1024 * 1024);
    } catch (const std::exception& e) {
      zero_priv();
      res.error = std::string("albert POST exception: ") + e.what();
      return false;
    }
    if (resp.status != 200 || resp.body.empty()) {
      zero_priv();
      res.error = "albert HTTP " + std::to_string(resp.status);
      return false;
    }

    std::string plist_xml;
    std::string_view resp_sv(reinterpret_cast<const char*>(resp.body.data()), resp.body.size());
    if (!rw_apns::extract_plist_from_albert_xml(resp_sv, plist_xml)) {
      zero_priv();
      res.error = "albert response missing <plist>";
      return false;
    }
    NSData* plData = [NSData dataWithBytes:plist_xml.data() length:plist_xml.size()];
    id plObj = [NSPropertyListSerialization propertyListWithData:plData
                                                         options:NSPropertyListImmutable
                                                          format:nullptr
                                                           error:nil];
    NSDictionary* root = [plObj isKindOfClass:[NSDictionary class]] ? (NSDictionary*)plObj : nil;
    NSDictionary* da = [root[@"device-activation"] isKindOfClass:[NSDictionary class]]
                           ? root[@"device-activation"] : root;
    NSDictionary* ar = [da[@"activation-record"] isKindOfClass:[NSDictionary class]]
                           ? da[@"activation-record"] : da;
    NSData* devCertData = [ar[@"DeviceCertificate"] isKindOfClass:[NSData class]]
                              ? ar[@"DeviceCertificate"] : nil;
    if (!devCertData || devCertData.length < 200) {
      zero_priv();
      res.error = "albert returned empty DeviceCertificate";
      return false;
    }

    rw_apns::Bytes cert_der;
    std::string_view cert_sv(static_cast<const char*>(devCertData.bytes), devCertData.length);
    if (cert_sv.find("-----BEGIN CERTIFICATE-----") != std::string_view::npos) {
      if (!rw_apns::pem_decode(cert_sv, "CERTIFICATE", cert_der)) {
        zero_priv();
        res.error = "DeviceCertificate PEM decode failed";
        return false;
      }
    } else {
      const uint8_t* p = static_cast<const uint8_t*>(devCertData.bytes);
      cert_der.assign(p, p + devCertData.length);
    }

    rw_apns::Bytes p12;
    bool packed = rw_apns::build_pkcs12_legacy_3des_sha1(
        cert_der, priv_pkcs1, "", "Apple Push Services", p12);
    zero_priv();
    if (!packed || p12.empty()) {
      res.error = "PKCS#12 encoding failed";
      return false;
    }

    rw_apns::X509BasicInfo info{};
    if (!apns_validate_p12(p12, info, &res.error)) return false;

    const std::string primary = apns_primary_path(state_dir);
    mkdir(state_dir.c_str(), 0755);
    if (mkdir(kApnsP12FallbackDir, 0755) == 0) {
      (void)chown(kApnsP12FallbackDir, kMobileUid, kMobileGid);
    }
    bool ok1 = apns_write_file_atomic_owned(primary, p12.data(), p12.size(),
                                            0600, kMobileUid, kMobileGid);
    bool ok2 = apns_write_file_atomic_owned(kApnsP12Fallback, p12.data(), p12.size(),
                                            0600, kMobileUid, kMobileGid);
    rw_apns::secure_zero(p12.data(), p12.size());
    if (!ok1 && !ok2) {
      res.error = "failed to write apns_identity.p12 (errno=" + std::to_string(errno) + ")";
      return false;
    }

    int restarted = apns_restart_apsd();
    time_t now = time(nullptr);
    res.ok = true;
    res.minted = true;
    res.p12_bytes = p12.size();
    res.issuer = info.issuer_cn;
    res.not_after = info.not_after;
    res.days_remaining = (info.not_after > now) ? ((info.not_after - now) / 86400LL) : 0;
    res.apsd_restarted = restarted;
    res.duration_ms = monotonic_ms() - t0;
    logf("APNS   identity minted OK (p12=%zu B issuer='%s' days=%lld apsd_restarted=%d in %lldms)",
         res.p12_bytes, res.issuer.c_str(), static_cast<long long>(res.days_remaining),
         restarted, static_cast<long long>(res.duration_ms));
    return true;
  }
}

static bool apns_ensure(const std::string& state_dir, bool force, ApnsMintResult& res) {
  res = {};
  int64_t t0 = monotonic_ms();
  if (!force) {
    ApnsStatus cur = apns_inspect_status(state_dir);
    if (cur.valid && !cur.needs_renewal) {
      res.ok = true;
      res.skipped = true;
      res.issuer = cur.issuer;
      res.not_after = cur.not_after;
      res.days_remaining = cur.days_remaining;
      res.duration_ms = monotonic_ms() - t0;
      return true;
    }
  }
  bool ok = apns_mint(state_dir, res);
  if (res.duration_ms == 0) res.duration_ms = monotonic_ms() - t0;
  return ok;
}
