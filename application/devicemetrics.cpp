#include "devicemetrics.h"

#include "applicationbackend.h"
#include "systemreport.h"

#include "flipperzero/flipperzero.h"
#include "flipperzero/devicestate.h"
#include "flipperzero/protobufsession.h"
#include "flipperzero/rpc/propertygetoperation.h"
#include "flipperzero/rpc/storageinfooperation.h"

using namespace Flipper::Zero;

DeviceMetrics::DeviceMetrics(ApplicationBackend *backend, QObject *parent):
    QObject(parent),
    m_backend(backend),
    m_hasFailed(false),
    m_hasReport(false)
{
    connect(backend, &ApplicationBackend::currentDeviceChanged, this, &DeviceMetrics::clear);
    connect(backend, &ApplicationBackend::backendStateChanged, this, &DeviceMetrics::refresh);
}

const QVariantMap &DeviceMetrics::values() const
{
    return m_values;
}

void DeviceMetrics::refresh()
{
    auto *device = m_backend->device();

    // An error also cancels everything else waiting for the Flipper, so do not repeat it
    if(m_hasFailed || m_backend->backendState() != ApplicationBackend::BackendState::Ready ||
       !device || device->deviceState()->isRecoveryMode() || !device->rpc()->isSessionUp()) {
        return;
    }

    if(!m_hasReport) {
        m_hasReport = true;
        insert(parseSystemReport(device->rpc()->systemReport()));
        readProperties(QByteArrayLiteral("devinfo"));
    }

    readProperties(QByteArrayLiteral("pwrinfo"));

    auto *operation = device->rpc()->storageInfo(QByteArrayLiteral("/ext"));
    connect(operation, &AbstractOperation::finished, this, [=]() {
        if(!operation->isError() && operation->isPresent()) {
            insert({{QStringLiteral("sd.total"), operation->sizeTotal()}, {QStringLiteral("sd.free"), operation->sizeFree()}});
        }
    });
}

void DeviceMetrics::readProperties(const QByteArray &key)
{
    auto *operation = m_backend->device()->rpc()->propertyGet(key);
    connect(operation, &AbstractOperation::finished, this, [=]() {
        if(operation->isError()) {
            m_hasFailed = true;
        } else {
            insert(operation->values());
        }
    });
}

void DeviceMetrics::clear()
{
    m_values.clear();
    m_hasFailed = false;
    m_hasReport = false;
    emit valuesChanged();
}

void DeviceMetrics::insert(const QVariantMap &values)
{
    m_values.insert(values);
    emit valuesChanged();
}
