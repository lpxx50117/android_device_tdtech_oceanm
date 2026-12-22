#!/system/bin/sh
# First-boot: disable keyguard until SetupWizard finishes so factory-reset
# does not land on a lock screen before the wizard. Once setup is complete,
# re-enable so the device has a normal lock screen again.
setup="$(settings get secure user_setup_complete 2>/dev/null)"
if [ "$setup" = "1" ]; then
    settings put secure lockscreen.disabled 0 2>/dev/null
    locksettings set-disabled false --user 0 2>/dev/null
    exit 0
fi
settings put secure lockscreen.disabled 1 2>/dev/null
locksettings set-disabled true --user 0 2>/dev/null
exit 0
