#pragma once

#include <QObject>
#include <optional>
#include <pxs/core/net/udp.h>
#include "OscTypes.h"

namespace Osc {

// Where the feedback of a switcher goes, over UDP
class Client : public QObject {
    Q_OBJECT
public:
    explicit Client(pxs::core::net::Loop &loop, QObject *parent = nullptr);

    // An IP address. False: it is none (nothing is sent), or the port is 0
    bool setTarget(const QString &host, quint16 port);
    void sendMessage(const Message &msg);
    void sendMessage(const QString &address, const QVector<Value> &args);

    bool isValidTarget() const { return m_target.has_value(); }

signals:
    void errorOccurred(const QString &error); // sending stopped working; said once until it works again

private:
    void failed(const std::string &error);

    pxs::core::net::UdpSocket m_socket;
    std::optional<pxs::core::net::Address> m_target;
    bool m_failing = false;
};

} // namespace Osc
