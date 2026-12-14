#include "OscPacket.h"
#include <pxs/Convert.h>

namespace Osc {

QByteArray Packet::encodeMessage(const Message &msg)
{
    pxs::core::osc::Message wire;
    wire.address = pxs::convert::toUtf8(msg.address());
    for (const auto &arg : msg.arguments()) {
        wire.types.push_back(static_cast<char>(arg.type()));
        switch (arg.type()) {
        case Type::Int32: wire.args.emplace_back(static_cast<std::int32_t>(arg.toInt())); break;
        case Type::Float32: wire.args.emplace_back(arg.toFloat()); break;
        case Type::Int64: wire.args.emplace_back(static_cast<std::int64_t>(arg.wireInt64())); break;
        case Type::Double: wire.args.emplace_back(arg.wireDouble()); break;
        case Type::String: wire.args.emplace_back(pxs::convert::toUtf8(arg.toString())); break;
        case Type::Blob: {
            const QByteArray blob = arg.toBlob();
            wire.args.emplace_back(pxs::core::osc::Blob(blob.begin(), blob.end()));
            break;
        }
        default: wire.args.emplace_back(); break;
        }
    }
    const auto bytes = pxs::core::osc::encode(wire);
    return QByteArray(reinterpret_cast<const char *>(bytes.data()), static_cast<qsizetype>(bytes.size()));
}

bool Packet::fromCore(const pxs::core::osc::Message &wire, Message &out)
{
    Message msg(pxs::convert::fromUtf8(wire.address));
    for (std::size_t i = 0; i < wire.types.size(); ++i) {
        const auto &arg = wire.args.at(i);
        switch (wire.types[i]) {
        case 'i': msg.addInt(std::get<std::int32_t>(arg)); break;
        case 'r': msg.addInt(static_cast<std::int32_t>(std::get<std::uint32_t>(arg))); break;
        case 'f': msg.addFloat(std::get<float>(arg)); break;
        case 's':
        case 'S': msg.addString(pxs::convert::fromUtf8(std::get<std::string>(arg))); break;
        case 'b': {
            const auto &blob = std::get<pxs::core::osc::Blob>(arg);
            msg.addBlob(QByteArray(reinterpret_cast<const char *>(blob.data()), static_cast<qsizetype>(blob.size())));
            break;
        }
        case 'h': msg.addValue(Value(static_cast<int64_t>(std::get<std::int64_t>(arg)))); break;
        case 'd': msg.addValue(Value(std::get<double>(arg))); break;
        case 'T': msg.addBool(true); break;
        case 'F': msg.addBool(false); break;
        case 'N': msg.addNil(); break;
        case 'I': msg.addBang(); break;
        default: return false;
        }
    }
    out = std::move(msg);
    return true;
}

bool Packet::decode(const QByteArray &data, QList<Message> &outMessages)
{
    std::vector<pxs::core::osc::Message> decoded;
    if (!pxs::core::osc::decode(reinterpret_cast<const std::uint8_t *>(data.constData()),
                                static_cast<std::size_t>(data.size()), decoded))
        return false;
    QList<Message> messages;
    for (const auto &wire : decoded) {
        Message msg;
        if (!fromCore(wire, msg)) return false;
        messages.append(std::move(msg));
    }
    outMessages.append(messages);
    return true;
}

} // namespace Osc
