// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

#include "widgets/FileNames.h"

#include <QRegularExpression>

using namespace Qt::StringLiterals;

QString FileNames::safe(const QString &title, int maxLength)
{
    static const QRegularExpression bad(u"[/\\\\:*?\"<>|\\x00-\\x1f]"_s);
    return QString(title).replace(bad, u"_"_s).left(maxLength).trimmed();
}
