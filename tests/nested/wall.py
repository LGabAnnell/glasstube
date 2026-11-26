import sys
from PyQt6.QtWidgets import QApplication, QLabel
from PyQt6.QtGui import QPixmap
from PyQt6.QtCore import Qt
a=QApplication(sys.argv); l=QLabel(); l.setWindowFlag(Qt.WindowType.FramelessWindowHint)
l.setPixmap(QPixmap(sys.argv[1]).scaled(1600,1000,Qt.AspectRatioMode.KeepAspectRatioByExpanding)); l.showFullScreen(); a.exec()
