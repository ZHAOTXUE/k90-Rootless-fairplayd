#!/system/bin/sh
# Ensure the KernelSU Action button can execute action.sh even if the module
# installer did not preserve its executable bit.
MODDIR=${0%/*}
chmod 0755 "$MODDIR/action.sh" 2>/dev/null
