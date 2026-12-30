#pragma once

#include "abstractoperationhelper.h"

#include <QSerialPortInfo>

class QTimer;

namespace Flipper {
namespace Zero {

class SerialInitHelper : public AbstractOperationHelper
{
    Q_OBJECT

    enum State {
        OpeningPort = AbstractOperationHelper::User,
        SkippingMOTD,
        ReadingSystemReport,
        StartingRPCSession
    };

public:
    SerialInitHelper(const QSerialPortInfo &portInfo, QObject *parent = nullptr);
    QSerialPort *serialPort() const;
    // Empty if the device did not provide it
    const QByteArray &systemReport() const;

private:
    void nextStateLogic() override;

    void openPort();
    void skipMOTD();
    void readSystemReport();
    void startRPCSession();

    QSerialPort *m_serialPort;
    QTimer *m_retryTimer;
    int m_retryCount;
    QByteArray m_systemReport;
};

}
}

