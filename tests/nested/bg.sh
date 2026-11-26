#!/bin/bash
# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
cd /tmp/claude-1000/-home-musab/0a41c3eb-eb89-4214-96c6-26ccf0aea78f/scratchpad/vk
rm -rf bgc; mkdir -p bgc/glasstube bgd
printf '[notify]\non=true\n' > bgc/glasstube/glasstube.ini
cat > mock.py <<'P'
import dbus, dbus.service, dbus.mainloop.glib
from gi.repository import GLib
dbus.mainloop.glib.DBusGMainLoop(set_as_default=True)
bus=dbus.SessionBus(); n=dbus.service.BusName('org.freedesktop.Notifications',bus)
class N(dbus.service.Object):
    @dbus.service.method('org.freedesktop.Notifications',in_signature='susssasa{sv}i',out_signature='u')
    def Notify(self,app,rid,icon,summary,body,actions,hints,t):
        print('NOTIFY',app,'|',summary,'|',body,'|',list(map(str,actions)),'|',{str(k):str(v) for k,v in hints.items()},flush=True); return 7
N(bus,'/org/freedesktop/Notifications'); GLib.MainLoop().run()
P
python3 mock.py > mock.log 2>&1 & M=$!
export XDG_CONFIG_HOME=$PWD/bgc XDG_DATA_HOME=$PWD/bgd XDG_CACHE_HOME=$PWD/cache QT_QPA_PLATFORM=offscreen
~/Projects/glasstube/build/bin/glasstube --background > bg.log 2>&1 & A=$!
for i in $(seq 16); do sleep 2; echo "$((i*2))s $(ps -o rss= -p $A) KB | $(pgrep -P $A -a | cut -c1-70)"; done; echo "before look: $(ps -o rss= -p $A) KB, engines $(pgrep -P $A -a | cut -c1-60 | tr '\n' ';')"
sleep 14; echo "during: engines $(pgrep -P $A -a | cut -c1-60 | tr '\n' ';')"
sleep 12; echo "after: $(ps -o rss= -p $A) KB, engines $(pgrep -P $A -a | cut -c1-60 | tr '\n' ';'), cpu $(ps -o cputime= -p $A)"
kill $A; sleep 1; kill $M; cat bg.log | head -5; cat mock.log | head
