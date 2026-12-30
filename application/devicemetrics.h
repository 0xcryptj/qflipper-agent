#pragma once

#include <QObject>
#include <QVariantMap>

class ApplicationBackend;

// Everything the Flipper reports about itself: its "devinfo" and "pwrinfo" properties
// under their own names (e.g. "charge.level"), plus "sd.total" and "sd.free" in bytes
// and what systemreport.h reads. The latter is from the moment of connecting.
// Which properties exist depends on the firmware.
class DeviceMetrics : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap values READ values NOTIFY valuesChanged)

public:
    DeviceMetrics(ApplicationBackend *backend, QObject *parent = nullptr);

    const QVariantMap &values() const;
    Q_INVOKABLE void refresh();

signals:
    void valuesChanged();

private:
    void clear();
    void insert(const QVariantMap &values);
    void readProperties(const QByteArray &key);

    ApplicationBackend *m_backend;
    QVariantMap m_values;
    bool m_hasFailed;
    bool m_hasReport;
};
