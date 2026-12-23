#include "AtemRemoteOscApp.h"
#include "../osc/OscPacket.h"
#include <utility>
#include <pxs/Convert.h>
#include <QUuid>

AtemRemoteOscApp::AtemRemoteOscApp(QObject *parent)
    : QObject(parent)
    , m_settings("AtemRemoteOsc", "AtemRemoteOsc")
{
}

AtemRemoteOscApp::~AtemRemoteOscApp() {
    saveSettings();
    for (auto *s : m_switchers) {
        s->userDisconnected = true;
        if (s->backend) s->backend->disconnectFromSwitcher();
        delete s->reconnectTimer;
        delete s->backend;
        delete s->client;
        delete s;
    }
    m_switchers.clear();
}

bool AtemRemoteOscApp::initialize() {
    connect(this, &AtemRemoteOscApp::logMessage, this, [this](const QString &msg) {
        m_logHistory.append({QDateTime::currentDateTime(), msg});
        if (m_logHistory.size() > 500) m_logHistory.remove(0, m_logHistory.size() - 500);
    });

    m_registry = new Osc::AddressRegistry(this);
    m_dispatcher = new Osc::Dispatcher(m_registry, this);
    m_queryTree = std::make_unique<Osc::QueryTree>(m_registry, m_dispatcher);
    m_service = std::make_unique<pxs::core::net::OscService>(m_loop, *m_queryTree->tree(), "AtemRemoteOsc");
    m_pump = std::make_unique<pxs::LoopPump>(m_loop);
    m_service->log = [this](const std::string &text) { emit logMessage(pxs::convert::fromUtf8(text)); };
    m_service->setBeforeAnswer([this] { m_queryTree->refresh(); });
    // What arrives over UDP or a WebSocket is dispatched; the service does not say from where
    m_service->received = [this](const pxs::core::osc::Message &wire, int) {
        Osc::Message message;
        if (Osc::Packet::fromCore(wire, message)) m_dispatcher->dispatchMessage(message);
    };
    m_queryRefresh = new QTimer(this);
    m_queryRefresh->setInterval(1500);
    connect(m_queryRefresh, &QTimer::timeout, this, [this] { m_queryTree->refresh(); });
    // What the switcher says goes to the WebSocket clients that listen to that address. Not from inside the dispatch:
    // it may run while the service is reading one of those clients
    m_changedFlush = new QTimer(this);
    m_changedFlush->setSingleShot(true);
    m_changedFlush->setInterval(0);
    connect(m_changedFlush, &QTimer::timeout, this, &AtemRemoteOscApp::sendToListeners);
    connect(m_dispatcher, &Osc::Dispatcher::feedbackSent, this, [this](const QString &address) {
        if (!m_service->webSocketCount()) return;
        m_changed.insert(address);
        if (!m_changedFlush->isActive()) m_changedFlush->start();
    });

    connect(m_dispatcher, &Osc::Dispatcher::logMessage, this, [this](const QString &msg) {
        if (m_logDebugOsc || !msg.startsWith(QLatin1String("Received OSC"))) {
            emit logMessage(msg);
        }
    });

    m_oscSocket.received = [this](const std::uint8_t *data, std::size_t size, const pxs::core::net::Address &from) {
        QList<Osc::Message> messages;
        if (!Osc::Packet::decode(QByteArray(reinterpret_cast<const char *>(data), qsizetype(size)), messages)) return;
        const QString sender = pxs::convert::fromUtf8(from.text());
        for (const auto &message : messages) m_dispatcher->dispatchMessage(message, sender);
    };

    loadSettings();

    // Start listening on configured port
    setIncomingPort(m_incomingPort);

    // No switcher is preset: the list starts empty and the user adds one with its own address.
    // Switchers saved from a previous session are reconnected on launch.
    for (int i = 0; i < m_switchers.size(); ++i) {
        if (m_switchers[i]->config.autoReconnect && !m_switchers[i]->config.ip.isEmpty()) connectSwitcher(i);
    }

    return true;
}

bool AtemRemoteOscApp::setIncomingPort(quint16 port) {
    m_incomingPort = port;
    restartNetwork();
    return isOscServerListening();
}

bool AtemRemoteOscApp::isOscQueryRunning() const {
    return m_service && m_service->running();
}

void AtemRemoteOscApp::setOscQuery(bool enabled, quint16 port) {
    m_oscQueryEnabled = enabled;
    m_oscQueryPort = port;
    restartNetwork();
}

void AtemRemoteOscApp::sendToListeners() {
    const auto changed = std::exchange(m_changed, {});
    for (const QString &address : changed) m_queryTree->tree()->changed(pxs::convert::toUtf8(address));
}

void AtemRemoteOscApp::restartNetwork() {
    m_queryRefresh->stop();
    m_service->stop();
    m_oscSocket.close();
    m_queryTree->refresh();
    if (m_oscQueryEnabled) {
        pxs::core::net::ServiceOptions options;
        options.oscPort = m_incomingPort;
        options.httpPort = m_oscQueryPort;
        options.learnSenders = false; // feedback goes to each switcher's own target
        if (m_service->start(options)) m_queryRefresh->start();
    }
    if (!m_service->running()) {
        pxs::core::net::UdpSocket::Options options;
        options.port = m_incomingPort;
        std::string error;
        if (!m_oscSocket.open(options, &error)) emit logMessage(QStringLiteral("OSC Server Error: ") + pxs::convert::fromUtf8(error));
    }
    m_pump->resync();

    emit logMessage(isOscServerListening()
                        ? QStringLiteral("OSC Server listening on UDP port %1").arg(m_incomingPort)
                        : QStringLiteral("Failed to bind OSC Server to UDP port %1").arg(m_incomingPort));
    emit oscServerStateChanged(isOscServerListening(), m_incomingPort);
    emit oscQueryStateChanged(isOscQueryRunning(), isOscQueryRunning() ? m_service->httpPort() : m_oscQueryPort);
}

bool AtemRemoteOscApp::isOscServerListening() const {
    // The service takes another port when the asked one is in use: that is not listening on it
    if (isOscQueryRunning()) return m_service->oscPort() == m_incomingPort;
    return m_oscSocket.isOpen();
}

SwitcherInstance* AtemRemoteOscApp::addSwitcher(const SwitcherConfig &config) {
    auto *inst = new SwitcherInstance;
    inst->config = config;
    if (inst->config.id.isEmpty()) {
        inst->config.id = QUuid::createUuid().toString();
    }

    inst->backend = Atem::BackendFactory::createBackend(this);
    inst->client = new Osc::Client(m_loop, this);
    connect(inst->client, &Osc::Client::errorOccurred, this, [this, inst](const QString &error) {
        emit logMessage(QStringLiteral("Feedback to %1:%2 is not sent: %3").arg(inst->config.outgoingIp).arg(inst->config.outgoingPort).arg(error));
    });
    setFeedbackTarget(inst);

    inst->reconnectTimer = new QTimer(this);
    inst->reconnectTimer->setSingleShot(true);
    inst->reconnectTimer->setInterval(5000);
    connect(inst->reconnectTimer, &QTimer::timeout, this, [this, inst]() {
        const auto state = inst->backend->connectionState();
        if (!inst->userDisconnected && (state == Atem::ConnectionState::Failed || state == Atem::ConnectionState::Disconnected)) {
            inst->backend->connectTo(inst->config.ip);
        }
    });

    wireBackend(inst);

    m_dispatcher->addSwitcher(inst->config.nickname, inst->backend, inst->client, inst->config.invertTBar);
    m_switchers.append(inst);

    emit switcherListChanged();
    return inst;
}

void AtemRemoteOscApp::setFeedbackTarget(SwitcherInstance *inst) {
    const auto &config = inst->config;
    if (!inst->client->setTarget(config.outgoingIp, config.outgoingPort) && !config.outgoingIp.trimmed().isEmpty())
        emit logMessage(QStringLiteral("Feedback is not sent: \"%1\" port %2 is not an IP address and a port").arg(config.outgoingIp).arg(config.outgoingPort));
}

void AtemRemoteOscApp::wireBackend(SwitcherInstance *inst) {
    connect(inst->backend, &Atem::IAtemBackend::logMessage, this, &AtemRemoteOscApp::logMessage);
    connect(inst->backend, &Atem::IAtemBackend::connectionStateChanged, this, [this, inst](Atem::ConnectionState state) {
        int idx = m_switchers.indexOf(inst);
        if (idx >= 0) emit switcherUpdated(idx);

        // Keep the link alive unless the user disconnected on purpose
        if (state == Atem::ConnectionState::Connected) {
            inst->reconnectTimer->stop();
            inst->keepTrying = true;
        } else if (state == Atem::ConnectionState::Connecting) {
            inst->reconnectTimer->stop(); // an attempt (with its own retries) is running
        } else if (inst->keepTrying && !inst->userDisconnected && inst->config.autoReconnect
                   && !inst->backend->permanentFailure()) {
            // Only a connection that was established and then lost is retried by itself; a switcher that never
            // answered is not hammered forever (the user presses Connect again)
            inst->reconnectTimer->start();
        }
    });
    connect(inst->backend, &Atem::IAtemBackend::switcherNameChanged, this, [this, inst]() {
        int idx = m_switchers.indexOf(inst);
        if (idx >= 0) emit switcherUpdated(idx);
    });
}

void AtemRemoteOscApp::removeSwitcher(int index) {
    if (index >= 0 && index < m_switchers.size()) {
        auto *inst = m_switchers.takeAt(index);
        inst->userDisconnected = true;
        m_dispatcher->removeSwitcher(inst->backend);
        inst->backend->disconnectFromSwitcher();
        delete inst->reconnectTimer;
        delete inst->backend;
        delete inst->client;
        delete inst;
        emit switcherListChanged();
    }
}

void AtemRemoteOscApp::updateSwitcherConfig(int index, const SwitcherConfig &config) {
    if (index >= 0 && index < m_switchers.size()) {
        auto *inst = m_switchers[index];
        const bool moved = inst->config.outgoingIp != config.outgoingIp || inst->config.outgoingPort != config.outgoingPort;
        inst->config = config;
        if (moved) setFeedbackTarget(inst);
        m_dispatcher->setInvertTBar(inst->backend, config.invertTBar);
        m_dispatcher->setNickname(inst->backend, config.nickname);

        emit switcherUpdated(index);
    }
}

void AtemRemoteOscApp::connectSwitcher(int index) {
    if (index >= 0 && index < m_switchers.size()) {
        auto *inst = m_switchers[index];
        if (inst->config.ip.trimmed().isEmpty()) {
            emit logMessage(QStringLiteral("Enter the IP address of the switcher before connecting."));
            return;
        }
        inst->userDisconnected = false;
        inst->keepTrying = false;
        inst->backend->connectTo(inst->config.ip);
    }
}

void AtemRemoteOscApp::disconnectSwitcher(int index) {
    if (index >= 0 && index < m_switchers.size()) {
        auto *inst = m_switchers[index];
        inst->userDisconnected = true;
        inst->keepTrying = false;
        inst->reconnectTimer->stop();
        inst->backend->disconnectFromSwitcher();
    }
}

void AtemRemoteOscApp::loadSettings() {
    m_incomingPort = static_cast<quint16>(m_settings.value("incomingPort", 3333).toUInt());
    m_logDebugOsc = m_settings.value("logDebugOsc", false).toBool();
    m_oscQueryEnabled = m_settings.value("oscQueryEnabled", true).toBool();
    m_oscQueryPort = static_cast<quint16>(m_settings.value("oscQueryPort", 3334).toUInt());

    int size = m_settings.beginReadArray("switchers");
    for (int i = 0; i < size; ++i) {
        m_settings.setArrayIndex(i);
        SwitcherConfig cfg;
        cfg.id = m_settings.value("id").toString();
        cfg.ip = m_settings.value("ip").toString();
        cfg.nickname = m_settings.value("nickname").toString();
        cfg.outgoingIp = m_settings.value("outgoingIp", "127.0.0.1").toString();
        cfg.outgoingPort = static_cast<quint16>(m_settings.value("outgoingPort", 53000).toUInt());
        cfg.invertTBar = m_settings.value("invertTBar", false).toBool();
        cfg.autoReconnect = m_settings.value("autoReconnect", true).toBool();
        addSwitcher(cfg);
    }
    m_settings.endArray();
}

void AtemRemoteOscApp::saveSettings() {
    m_settings.setValue("incomingPort", m_incomingPort);
    m_settings.setValue("logDebugOsc", m_logDebugOsc);
    m_settings.setValue("oscQueryEnabled", m_oscQueryEnabled);
    m_settings.setValue("oscQueryPort", m_oscQueryPort);

    m_settings.beginWriteArray("switchers", m_switchers.size());
    for (int i = 0; i < m_switchers.size(); ++i) {
        m_settings.setArrayIndex(i);
        const auto &cfg = m_switchers[i]->config;
        m_settings.setValue("id", cfg.id);
        m_settings.setValue("ip", cfg.ip);
        m_settings.setValue("nickname", cfg.nickname);
        m_settings.setValue("outgoingIp", cfg.outgoingIp);
        m_settings.setValue("outgoingPort", cfg.outgoingPort);
        m_settings.setValue("invertTBar", cfg.invertTBar);
        m_settings.setValue("autoReconnect", cfg.autoReconnect);
    }
    m_settings.endArray();
}
