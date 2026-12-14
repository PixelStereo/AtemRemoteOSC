#pragma once

#include "OscTypes.h"
#include <QByteArray>
#include <QList>
#include <pxs/core/osc/codec.h>

namespace Osc {

class Packet {
public:
    static QByteArray encodeMessage(const Message &msg);
    static bool decode(const QByteArray &data, QList<Message> &outMessages);
    // A message pxs-core decoded; false when it has a type tag this application does not take
    static bool fromCore(const pxs::core::osc::Message &wire, Message &out);
};

} // namespace Osc
