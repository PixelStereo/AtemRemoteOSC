#include "OscClient.h"
#include "OscPacket.h"
#include <pxs/Convert.h>
#include <utility>

namespace Osc {

Client::Client(pxs::core::net::Loop &loop, QObject *parent)
    : QObject(parent)
    , m_socket(loop)
{
}

bool Client::setTarget(const QString &host, quint16 port) {
    pxs::core::net::Address address;
    m_failing = false;
    if (port > 0 && pxs::core::net::Address::parse(pxs::convert::toUtf8(host.trimmed()), port, address)) m_target = address;
    else m_target.reset();
    return isValidTarget();
}

void Client::sendMessage(const Message &msg) {
    if (!m_target) return;
    std::string error;
    if (!m_socket.isOpen() && !m_socket.open({.broadcast = true}, &error)) return failed(error);
    const QByteArray data = Packet::encodeMessage(msg);
    if (!m_socket.send(reinterpret_cast<const std::uint8_t *>(data.constData()), size_t(data.size()), *m_target, &error)) return failed(error);
    m_failing = false;
}

void Client::failed(const std::string &error) {
    if (std::exchange(m_failing, true)) return;
    emit errorOccurred(pxs::convert::fromUtf8(error));
}

void Client::sendMessage(const QString &address, const QVector<Value> &args) {
    Message msg(address);
    for (const auto &v : args) {
        msg.addValue(v);
    }
    sendMessage(msg);
}

} // namespace Osc
