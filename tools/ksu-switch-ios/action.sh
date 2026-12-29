#!/system/bin/sh
# SPDX-License-Identifier: MIT
#
# K90 one-click slot switch: Android (b) -> xnuloader/iOS (a).
#
# Run from KernelSU's module "Action" button (action.sh). It only changes
# the active boot slot through Android's Stable AIDL IBootControl and then
# reboots. It never writes boot_a/boot_b and never flashes anything.
#
# Layout assumption (verified on this K90): boot_a = xnuloader (iOS),
# boot_b = Android. If the current Android slot is not b, it refuses.

LOG=/data/local/tmp/k90-switch-ios.log
SVC=android.hardware.boot.IBootControl/default

touch "$LOG" 2>/dev/null || true

log() {
    echo "$1"
    echo "$1" >> "$LOG" 2>/dev/null || true
}

fail() {
    log "失败：$1"
    log "未执行重启，未改动任何分区。"
    exit 1
}

if [ "$(id -u 2>/dev/null)" != "0" ]; then
    fail "需要 root（KernelSU 动作通常以 root 执行）"
fi

slot=$(getprop ro.boot.slot_suffix 2>/dev/null)
log "当前槽位：${slot:-unknown}"

case "$slot" in
    _b|b)
        ;;
    _a|a)
        log "当前已经是 a 槽（xnuloader/iOS），无需切换。"
        exit 0
        ;;
    *)
        fail "无法识别当前槽位（需要 _b）"
        ;;
esac

[ -e /dev/block/by-name/boot_a ] || fail "找不到 /dev/block/by-name/boot_a"

command -v service >/dev/null 2>&1 || fail "系统缺少 service 命令"

if ! service list 2>/dev/null | grep -q "$SVC"; then
    fail "系统没有注册 $SVC"
fi

log "正在把活动槽位切到 a（0）..."
set_result=$(service call "$SVC" 9 i32 0 2>&1)
log "setActiveBootSlot(0): $set_result"

# service call exits 0 even for Binder failures, so read the slot back and
# parse the second 32-bit word of the Parcel: 00000000 = a, 00000001 = b.
read_result=$(service call "$SVC" 1 2>&1)
log "getActiveBootSlot: $read_result"

parcel=${read_result#*Parcel(}
set -- $parcel
active=${2:-}

case "$active" in
    00000000)
        log "回读确认：活动槽位为 a（xnuloader/iOS）。"
        ;;
    00000001)
        fail "回读仍为 b（Android），已取消重启"
        ;;
    *)
        fail "无法解析回读结果（$active），已取消重启"
        ;;
esac

log "回读校验通过，2 秒后重启进入 iOS。"
sleep 2
reboot
