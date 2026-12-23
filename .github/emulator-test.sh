#!/bin/bash
adb install -r app.apk
adb logcat -c
adb shell am start -n org.overwatch.dashboard/org.qtproject.qt.android.bindings.QtActivity
for i in $(seq 1 45); do
  sleep 2
  adb logcat -d > logcat.txt
  grep -q "TLS supported" logcat.txt && break
done
sleep 5
adb exec-out screencap -p > screen.png
adb logcat -d > logcat.txt
echo "--- process alive?"; adb shell pidof org.overwatch.dashboard || echo "NOT RUNNING"
PID=$(grep "Start proc" logcat.txt | grep overwatch | sed -E 's/.*Start proc ([0-9]+):.*/\1/' | head -1)
echo "--- app pid $PID"
echo "--- app log"; awk -v p="$PID" '$3==p' logcat.txt | cut -c1-300 | head -120
echo "--- crash dumps"; grep -E " DEBUG | F DEBUG|backtrace|Fatal signal|AndroidRuntime" logcat.txt | cut -c1-300 | head -60
pidof_out=$(adb shell pidof org.overwatch.dashboard); test -n "$pidof_out" || { echo "APP CRASHED ON LAUNCH"; exit 1; }
grep -E "TLS supported" logcat.txt | cut -c1-200
grep -q "TLS supported: true" logcat.txt || { echo "NO TLS SUPPORT IN APP"; exit 1; }
