import dbus,os,sys
from PyQt6.QtGui import QImage
r,w=os.pipe()
o=dbus.SessionBus().get_object('org.kde.KWin','/org/kde/KWin/ScreenShot2')
m=o.CaptureWorkspace({'include-cursor':False},dbus.types.UnixFd(w),dbus_interface='org.kde.KWin.ScreenShot2')
os.close(w); W,H,st,fmt=int(m['width']),int(m['height']),int(m['stride']),int(m['format'])
b=b''
while len(b)<st*H:
    c=os.read(r,1<<20)
    if not c: break
    b+=c
print(W,H,fmt,QImage(b,W,H,st,QImage.Format(fmt)).convertToFormat(QImage.Format.Format_RGB32).save(sys.argv[1]))
