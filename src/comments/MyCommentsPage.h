// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#pragma once
#include "pages/Page.h"

class QLineEdit;
class QScrollArea;
class QStackedWidget;

/// The Comments page: comment sections saved here, and comments written from GlassTube.
class MyCommentsPage : public Page
{
public:
    MyCommentsPage();

private:
    void fill();
    QLineEdit *m_search;
    QScrollArea *m_area;
    QStackedWidget *m_stack;
};
