#pragma once

#include <QObject>
#include <QDateTime>
#include <QPair>
#include <QSet>
#include <QSettings>
#include <QTimer>
#include <QVector>
#include "../osc/OscClient.h"
#include "../osc/OscAddressRegistry.h"
#include "../osc/OscDispatcher.h"
#include "../osc/OscQueryTree.h"
#include <pxs/LoopPump.h>
#include <pxs/core/net/server.h>
#include <pxs/core/net/udp.h>
#include <memory>
#include "../backend/IAtemBackend.h"
#include "../backend/AtemBackendFactory.h"

struct SwitcherConfig {
    QString id;
    QString ip;
    QString nickname;
    QString outgoingIp = "127.0.0.1";
    quint16 outgoingPort = 53000;
    bool invertTBar = false;
    bool autoReconnect = true;
};

struct SwitcherInstance {
    SwitcherConfig config;
    Atem::IAtemBackend *backend = nullptr;
    Osc::Client *client = nullptr;
    QTimer *reconnectTimer = nullptr;
    bool keepTrying = false;      // a connection was established: if it is lost, reconnect until it works again
    bool userDisconnected = true; // false once the user asked for a connection that should be kept alive
};

class AtemRemoteOscApp : public QObject {
    Q_OBJECT
public:
    explicit AtemRemoteOscApp(QObject *parent = nullptr);
    ~AtemRemoteOscApp() override;

    bool initialize();
    void saveSettings();
    void loadSettings();

    quint16 incomingPort() const { return m_incomingPort; }
    bool setIncomingPort(quint16 port);
    bool isOscServerListening() const;

    const QVector<SwitcherInstance*>& switchers() const { return m_switchers; }
    SwitcherInstance* addSwitcher(const SwitcherConfig &config = SwitcherConfig());
    void removeSwitcher(int index);
    void updateSwitcherConfig(int index, const SwitcherConfig &config);
    void connectSwitcher(int index);
    void disconnectSwitcher(int index);

    Osc::AddressRegistry* addressRegistry() const { return m_registry; }
    Osc::Dispatcher* dispatcher() const { return m_dispatcher; }

    // Messages logged before the log console exists (start-up connection attempts)
    const QVector<QPair<QDateTime, QString>>& logHistory() const { return m_logHistory; }

    // OSCQuery: the address space and its values over HTTP, announced on the network
    bool oscQueryEnabled() const { return m_oscQueryEnabled; }
    quint16 oscQueryPort() const { return m_oscQueryPort; }
    bool isOscQueryRunning() const;
    void setOscQuery(bool enabled, quint16 port);

    bool logDebugOsc() const { return m_logDebugOsc; }
    void setLogDebugOsc(bool enable) { m_logDebugOsc = enable; }

signals:
    void switcherListChanged();
    void switcherUpdated(int index);
    void logMessage(const QString &text);
    void oscServerStateChanged(bool listening, quint16 port);
    void oscQueryStateChanged(bool running, quint16 port);

private:
    void wireBackend(SwitcherInstance *inst);
    // OSCQuery on: pxs-core's OscService has both the OSC port and the HTTP one. Off: m_oscSocket has the OSC port.
    void restartNetwork();
    void sendToListeners();
    void setFeedbackTarget(SwitcherInstance *inst);

    quint16 m_incomingPort = 3333;
    bool m_logDebugOsc = false;
    bool m_oscQueryEnabled = true;
    quint16 m_oscQueryPort = 3334;
    pxs::core::net::Loop m_loop; // the network of pxs-core, run by Qt's loop
    pxs::core::net::UdpSocket m_oscSocket{m_loop}; // the OSC port, when OSCQuery is off
    std::unique_ptr<Osc::QueryTree> m_queryTree;
    std::unique_ptr<pxs::core::net::OscService> m_service; // after the tree it serves, destroyed before it
    std::unique_ptr<pxs::LoopPump> m_pump;
    QTimer *m_queryRefresh = nullptr; // the namespace follows the switchers
    QSet<QString> m_changed;          // feedback the WebSocket clients have not been told yet
    QTimer *m_changedFlush = nullptr;
    QVector<QPair<QDateTime, QString>> m_logHistory;
    QSettings m_settings;

    Osc::AddressRegistry *m_registry = nullptr;
    Osc::Dispatcher *m_dispatcher = nullptr;
    QVector<SwitcherInstance*> m_switchers;
};
