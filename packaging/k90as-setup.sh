#!/var/jb/usr/bin/bash
# K90 Apple Auth helper for annibale v0.3.13 / iAuth 0.7.0-k90.3 baseline.
# Syncs tweak targets, restarts Apple daemons, ensures the optional helper
# daemons are running, and mints/checks the per-device APNs identity.
# Run as root. Safe to run again; it does not delete data, accounts, or keys.
#
# NOTE: annibale v0.3.13 admits installd and mobileactivationd through the
# normal tweak filter with the conditional exception. This helper deliberately
# does NOT add a runtime kern.exec_inject group: keep the upstream package
# layout and normal injection path only.
set -u

JB=/var/jb
SETTINGSD=/annibale/bin/annibale-settingsd
SYSCTL=$JB/usr/sbin/sysctl
CURL=$JB/usr/bin/curl
KILLALL=$JB/usr/bin/killall
LAUNCHCTL=$JB/usr/bin/launchctl
NACD=$JB/usr/libexec/idroid-nacd
ANISETTED=$JB/usr/libexec/idroid-anisetted
FAIRPLAYD=$JB/usr/libexec/idroid-fairplayd
VERSION_FILE=$JB/var/db/annibale-appleauth/version
K90AS_VERSION_FILE=$JB/var/db/annibale-appleauth/k90as-version

say() { printf '%s\n' "k90as: $*"; }

if [ "$(id -u)" != "0" ]; then
  say "must run as root"
  exit 1
fi
if [ ! -x "$SETTINGSD" ] || [ ! -x "$SYSCTL" ] || [ ! -x "$CURL" ] || [ ! -x "$KILLALL" ]; then
  say "missing K90 tools; this helper is for K90 Rootless only"
  exit 1
fi

# Keep K90 Control's compatibility-package status in sync. The control app's
# manifest is 0.7.0-k90.3 while this fork carries the .k90as.1 suffix.
if [ -d "$JB/var/db/annibale-appleauth" ] || mkdir -p "$JB/var/db/annibale-appleauth" 2>/dev/null; then
  if [ ! -f "$VERSION_FILE" ]; then
    printf '%s\n' "0.7.0-k90.3" > "$VERSION_FILE" 2>/dev/null || true
    chmod 0644 "$VERSION_FILE" 2>/dev/null || true
  fi
fi

# 1. Ask annibale-settingsd to rebuild kern.exec_inject from the installed
#    TweakInject filters. On v0.3.13 the normal target list includes installd
#    and mobileactivationd; a missing entry means tweak injection is off or the
#    firmware predates the conditional exception.
say "syncing tweak targets (requires plugin injection enabled)"
"$SETTINGSD" apply-boot >/dev/null 2>&1 || true
sleep 1
cur=$("$SYSCTL" -n kern.exec_inject 2>/dev/null || true)
case "$cur" in
  *installd*|*mobileactivationd*) say "install-stage targets present in the normal tweak list" ;;
  *) say "WARNING: install-stage targets are not in kern.exec_inject; enable plugin injection and use annibale v0.3.13+" ;;
esac

# 2. Restart the Apple daemons so they load the freshly installed AuthCompat
#    and the APNs identity. This is only needed after installing/updating.
say "restarting Apple daemons"
for n in Preferences appstored akd accountsd appleaccountd amsaccountsd \
         identityservicesd cloudd cdpd itunescloudd apsd \
         installd mobileactivationd \
         com.apple.sbd cloudphotod icloudmailagent dataaccessd calaccessd \
         ProtectedCloudKeySyncing com.apple.CloudDocs.iCloudDrive \
         com.apple.CloudDocs.MobileDocuments; do
  "$KILLALL" -TERM "$n" >/dev/null 2>&1 || true
done
sleep 2
# These three are on-demand jobs; start them explicitly after killall.
for label in com.apple.SecureBackupDaemon com.apple.cloudphotod com.apple.icloudmailagent; do
  "$LAUNCHCTL" start "$label" >/dev/null 2>&1 || true
done
sleep 2

# 3. Restart the optional helper daemons so they run the newly installed
#    binaries. On v0.3.13 the K90 daemon supervisor keeps the
#    com.annibale.appleauth.* jobs alive; if it restarts them first we simply
#    wait for health. If they are not enabled yet, start them for this boot.
say "restarting optional helper daemons"
for n in idroid-anisetted idroid-fairplayd idroid-nacd; do
  "$KILLALL" -TERM "$n" >/dev/null 2>&1 || true
done
sleep 1

wait_health() {
  port=$1; probe=$2; tries=${3:-12}
  i=0
  while [ "$i" -lt "$tries" ]; do
    if "$CURL" -sS --max-time 2 "http://127.0.0.1:${port}${probe}" >/dev/null 2>&1; then
      return 0
    fi
    i=$((i + 1))
    sleep 1
  done
  return 1
}

start_opt() {
  name=$1; port=$2; path=$3; probe=$4
  if wait_health "$port" "$probe" 2; then
    return 0
  fi
  say "starting ${name} on 127.0.0.1:${port}"
  "$path" --port "$port" >/dev/null 2>&1 &
  if wait_health "$port" "$probe" 15; then
    return 0
  fi
  say "WARNING: ${name} is not answering on ${port}"
  return 1
}
start_opt idroid-anisetted 6969 "$ANISETTED" /health
start_opt idroid-fairplayd 6968 "$FAIRPLAYD" /v1/fairplay/status
start_opt idroid-nacd 19836 "$NACD" /health

# 4. Mint the per-device APNs identity if needed, and let apsd load it.
if "$CURL" -sS --max-time 2 http://127.0.0.1:19836/health >/dev/null 2>&1; then
  say "minting/checking APNs identity (may take ~20s)"
  "$CURL" -sS --max-time 240 -X POST -o /private/var/tmp/k90as-apns-mint.json \
    -w 'http=%{http_code}\n' http://127.0.0.1:19836/v1/apns/mint || true
  sleep 2
  "$CURL" -sS --max-time 8 http://127.0.0.1:19836/v1/apns/status || true
  printf '\n'
else
  say "WARNING: idroid-nacd is not listening on 19836; APNs identity was not checked"
fi

say "done. After this first setup, reboot is handled by normal v0.3.13 injection;"
say "APNs P12 persists and the optional services are kept alive by K90."
