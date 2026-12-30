#pragma once

#include "simpleserialoperation.h"

namespace Flipper {
namespace Zero {

// Asks the command line for memory use and uptime. RPC does not offer them,
// and the command line is gone once the RPC session starts.
class SystemReportOperation : public SimpleSerialOperation
{
    Q_OBJECT

public:
    SystemReportOperation(QSerialPort *serialPort, QObject *parent = nullptr);
    const QString description() const override;
    const QByteArray report() const;

private:
    QByteArray endOfMessageToken() const override;
    QByteArray commandLine() const override;
};

}
}
