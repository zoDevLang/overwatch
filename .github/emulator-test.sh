#!/bin/bash
adb install -r app.apk
adb logcat -c
adb shell am start -n org.overwatch.dashboard/org.qtproject.qt.android.bindings.QtActivity
sleep 20
adb exec-out screencap -p > screen.png
adb logcat -d > logcat.txt
echo "--- process alive?"; adb shell pidof org.overwatch.dashboard || echo "NOT RUNNING"
echo "--- crash lines"; grep -E "FATAL|AndroidRuntime|qt\.|QML|qml|Qt A|libc.*Fatal|signal [0-9]+" logcat.txt | head -60
