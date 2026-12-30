#include "systemreportoperation.h"

#include <QSerialPort>

using namespace Flipper;
using namespace Zero;

SystemReportOperation::SystemReportOperation(QSerialPort *serialPort, QObject *parent):
    SimpleSerialOperation(serialPort, parent)
{}

const QString SystemReportOperation::description() const
{
    return QStringLiteral("System Report @%1").arg(QString(serialPort()->portName()));
}

const QByteArray SystemReportOperation::report() const
{
    return receivedData();
}

QByteArray SystemReportOperation::endOfMessageToken() const
{
    return QByteArrayLiteral("\r\n>: ");
}

QByteArray SystemReportOperation::commandLine() const
{
    // 0 is the refresh interval: print once and exit
    return QByteArrayLiteral("top 0\r");
}
