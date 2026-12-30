#!/var/jb/usr/bin/bash
# K90 Apple Auth helper: sync tweak targets, enable install-stage hooks,
# restart Apple daemons, and mint/load the per-device APNs identity.
# Run as root on the K90 (e.g. via the root USB shell).
# Safe to run again; it does not delete data, accounts, or keys.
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
EXTRA='/var/jb/usr/lib/TweakInject/AuthCompat.dylib installd mobileactivationd'

say() { printf '%s\n' "k90as: $*"; }

if [ "$(id -u)" != "0" ]; then
  say "must run as root"
  exit 1
fi
if [ ! -x "$SETTINGSD" ] || [ ! -x "$SYSCTL" ] || [ ! -x "$CURL" ] || [ ! -x "$KILLALL" ]; then
  say "missing K90 tools; this helper is for K90 Rootless only"
  exit 1
fi

# 1. Ask annibale-settingsd to rebuild kern.exec_inject from the installed
#    TweakInject filters (requires tweak injection to be enabled in K90 Control).
say "syncing tweak targets (requires plugin injection enabled)"
"$SETTINGSD" apply-boot >/dev/null 2>&1 || true
sleep 1

# 2. Append the install-stage group that K90's target collector deliberately
#    filters out. This is runtime-only; rerun this helper after a reboot or
#    after K90 Control resyncs the target list.
cur=$("$SYSCTL" -n kern.exec_inject 2>/dev/null || true)
case "$cur" in
  *"$EXTRA"*) say "install-stage hook group already present" ;;
  *)
    if "$SYSCTL" -w "kern.exec_inject=${cur};${EXTRA}" >/dev/null 2>&1; then
      say "install-stage hook group added"
    else
      say "WARNING: could not append install-stage hook group"
    fi
    ;;
esac

# 3. Restart the Apple daemons so they load AuthCompat and the APNs identity.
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

# 4. Restart the optional helper daemons so they run the newly installed
#    binaries. If the three dev.idroid.ext.* services are enabled in K90
#    Control, its manager may restart them itself; otherwise we start them
#    for this boot (they are restarted by K90 Control again after a reboot).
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

# 5. Mint the per-device APNs identity if needed, and restart apsd via nacd.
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

say "done. If you rebooted, rerun this helper; APNs P12 and package files persist."
