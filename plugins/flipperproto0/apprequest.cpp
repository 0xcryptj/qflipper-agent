#include "apprequest.h"

AppStartRequest::AppStartRequest(uint32_t id, const QByteArray &name, const QByteArray &args):
    MainRequest(id, PB_Main_app_start_request_tag),
    m_name(name),
    m_args(args)
{
    auto &content = m_message.content.app_start_request;
    content.name = m_name.data();
    content.args = m_args.data();
}
