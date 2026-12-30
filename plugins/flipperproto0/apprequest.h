#pragma once

#include "mainrequest.h"

class AppStartRequest : public MainRequest
{
public:
    AppStartRequest(uint32_t id, const QByteArray &name, const QByteArray &args);

private:
    QByteArray m_name;
    QByteArray m_args;
};
