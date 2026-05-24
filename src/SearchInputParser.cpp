#include "SearchInputParser.h"

#include "OemNormalizer.h"

#include <QRegularExpression>
#include <QSet>

QStringList SearchInputParser::parseClipboardText(const QString &text)
{
    QStringList values;
    QSet<QString> seenNormalized;

    const QStringList parts = text.split(QRegularExpression(QStringLiteral("[\\t\\r\\n]+")), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        const QString trimmed = part.trimmed();
        const QString normalized = OemNormalizer::normalize(trimmed);
        if (trimmed.isEmpty() || normalized.isEmpty() || seenNormalized.contains(normalized)) {
            continue;
        }

        values.append(trimmed);
        seenNormalized.insert(normalized);
    }

    return values;
}
