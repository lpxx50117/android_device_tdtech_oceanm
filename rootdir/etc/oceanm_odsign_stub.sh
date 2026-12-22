#!/system/bin/sh
# Bring-up stub: real /system/bin/odsign needs libstatspull from statsd APEX,
# which is not mounted yet when post-fs-data starts odsign. Crash/exit here
# can make apexd revert activated APEXes and reboot.
setprop odsign.key.done 1
setprop odsign.verification.done 1
setprop odsign.verification.success false
setprop keystore.module_hash.sent true
exit 0
