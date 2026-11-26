# SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
# SPDX-License-Identifier: MIT
"""A wallpaper for the hidden KWin: a frameless full-screen picture.   wall.py PICTURE WIDTH HEIGHT"""
import sys
from PyQt6.QtWidgets import QApplication, QLabel
from PyQt6.QtGui import QPixmap
from PyQt6.QtCore import Qt
a = QApplication(sys.argv)
l = QLabel()
l.setWindowFlag(Qt.WindowType.FramelessWindowHint)
l.setPixmap(QPixmap(sys.argv[1]).scaled(int(sys.argv[2]), int(sys.argv[3]), Qt.AspectRatioMode.KeepAspectRatioByExpanding, Qt.TransformationMode.SmoothTransformation))
l.showFullScreen()
a.exec()
