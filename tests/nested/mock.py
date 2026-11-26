import dbus, dbus.service, dbus.mainloop.glib
from gi.repository import GLib
dbus.mainloop.glib.DBusGMainLoop(set_as_default=True)
bus=dbus.SessionBus(); n=dbus.service.BusName('org.freedesktop.Notifications',bus)
class N(dbus.service.Object):
    @dbus.service.method('org.freedesktop.Notifications',in_signature='susssasa{sv}i',out_signature='u')
    def Notify(self,app,rid,icon,summary,body,actions,hints,t):
        print('NOTIFY',app,'|',summary,'|',body,'|',list(map(str,actions)),'|',{str(k):str(v) for k,v in hints.items()},flush=True); return 7
N(bus,'/org/freedesktop/Notifications'); GLib.MainLoop().run()
