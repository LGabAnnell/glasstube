// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include <QWidget>

#include <functional>
class QToolButton;

/// A flat tool button with an icon from the theme, the way most actions in pages look.
QToolButton *flatButton(const char *icon, const QString &text, const QString &tip = {});
