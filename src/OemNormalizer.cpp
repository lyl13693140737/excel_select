#include "OemNormalizer.h"

QString OemNormalizer::normalize(const QString &value)
{
    QString normalized;
    normalized.reserve(value.size());

    for (const QChar ch : value) {
        if (ch.isLetterOrNumber()) {
            normalized.append(ch.toUpper());
        }
    }

    return normalized;
}
