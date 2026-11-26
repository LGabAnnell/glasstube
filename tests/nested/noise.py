import sys
from PyQt6.QtGui import QImage
for n in sys.argv[1:]:
    i=QImage(n+'.png'); print(n,[max(abs(i.pixelColor(420,yy).green()-i.pixelColor(420,yy+1).green()) for yy in range(y,y+30)) for y in (240,330,400,470)])
