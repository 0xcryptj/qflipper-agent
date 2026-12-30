#pragma once

#include <QDateTime>
#include <QVariantMap>
#include <QRegularExpression>

// Reads the first two lines of the Flipper's "top" command:
//   Threads: 22, ISR Time: 1.00%, Uptime: 69h6m52s
//   Heap: total 189648, free 49328, minimum 31848, max block 34944
inline const QVariantMap parseSystemReport(const QByteArray &report, qint64 now = QDateTime::currentMSecsSinceEpoch())
{
    static const QRegularExpression head(QStringLiteral("Threads: (\\d+).*Uptime: (\\d+)h(\\d+)m(\\d+)s"));
    static const QRegularExpression heap(QStringLiteral("Heap: total (\\d+), free (\\d+)"));

    const auto text = QString::fromLatin1(report);
    QVariantMap result;

    const auto headMatch = head.match(text);
    if(headMatch.hasMatch()) {
        const auto seconds = headMatch.captured(2).toLongLong() * 3600 + headMatch.captured(3).toLongLong() * 60 + headMatch.captured(4).toLongLong();
        result.insert(QStringLiteral("system.threads"), headMatch.captured(1).toInt());
        result.insert(QStringLiteral("system.boottime"), now - seconds * 1000);
    }

    const auto heapMatch = heap.match(text);
    if(heapMatch.hasMatch()) {
        result.insert(QStringLiteral("heap.total"), heapMatch.captured(1).toInt());
        result.insert(QStringLiteral("heap.free"), heapMatch.captured(2).toInt());
    }

    return result;
}
