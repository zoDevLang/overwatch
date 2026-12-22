#include "controller.hpp"

#include <QCryptographicHash>
#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkDatagram>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSslCertificate>
#include <QSslError>
#include <QSslSocket>
#include <QUrl>

namespace {
QString q(const std::string& s) { return QString::fromStdString(s); }

constexpr quint16 kDiscoveryPort = 8441;

QString normalise(QString fp) {
    fp.remove(QLatin1Char(':')).remove(QLatin1Char(' ')).remove(QLatin1Char('\n'));
    return fp.toLower();
}

bool isHex64(const QString& s) {
    if (s.size() != 64) return false;
    for (QChar c : s)
        if (!((c >= QLatin1Char('0') && c <= QLatin1Char('9')) || (c >= QLatin1Char('a') && c <= QLatin1Char('f')))) return false;
    return true;
}
}  // namespace

Controller::Controller(bool demo, QObject* parent) : QAbstractListModel(parent) {
    m_poll.setInterval(5000);
    connect(&m_poll, &QTimer::timeout, this, &Controller::fetchDevices);
    qInfo() << "TLS supported:" << QSslSocket::supportsSsl();
    if (demo) useDemo();
    else refresh();
}

void Controller::loadDemoData() {
    const std::string t = "demo timestamp";
    m_devices = {
        {"demo-0001", "[DEMO] Computer Lab PC 01", "Desktop", "School", "Lab", "Windows 11", t, t, true, {}},
        {"demo-0002", "[DEMO] Computer Lab PC 02", "Desktop", "School", "Lab", "Windows 11", t, t, true,
         {{"c1", "Hardware", "Installed RAM", "16 GB", "8 GB", t}}},
        {"demo-0003", "[DEMO] Principal Office PC", "Desktop", "School", "Admin", "Windows 11", t, t, false, {}},
        {"demo-0004", "[DEMO] Home Desktop", "Desktop", "Home", "Family", "Ubuntu 24.04", t, t, false, {}},
    };
}

void Controller::setError(const QString& message) {
    if (m_error == message) return;
    m_error = message;
    emit errorChanged();
}

void Controller::useDemo() {
    m_poll.stop();
    m_url.clear();
    m_token.clear();
    m_mode = QStringLiteral("demo");
    loadDemoData();
    m_filter.workspace = "School";
    m_filter.group.clear();
    setError({});
    emit modeChanged();
    refresh();
}

void Controller::disconnectServer() {
    m_poll.stop();
    m_url.clear();
    m_token.clear();
    m_devices.clear();
    m_mode = QStringLiteral("disconnected");
    m_filter.workspace.clear();
    m_filter.group.clear();
    setError({});
    emit modeChanged();
    refresh();
}

// ---- refresh -------------------------------------------------------------

void Controller::refresh() {
    std::vector<std::size_t> next;
    std::vector<std::string> nextIds;
    for (std::size_t i = 0; i < m_devices.size(); ++i)
        if (m_filter.matches(m_devices[i])) {
            next.push_back(i);
            nextIds.push_back(m_devices[i].id);
        }
    if (nextIds == m_visibleIds) {
        // Same rows: update in place so scrolling and focus survive polling.
        m_visible = next;
        if (!m_visible.empty()) emit dataChanged(index(0), index(rowCount() - 1));
    } else {
        beginResetModel();
        m_visible = next;
        m_visibleIds = nextIds;
        endResetModel();
    }
    emit changed();
}

int Controller::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_visible.size());
}

QVariant Controller::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= rowCount()) return {};
    const auto& d = m_devices[m_visible[static_cast<std::size_t>(index.row())]];
    switch (role) {
        case IdRole: return q(d.id);
        case NameRole: return q(d.name);
        case TypeRole: return q(d.type);
        case StatusRole: return static_cast<int>(d.status());
        case ConnectedRole: return d.connected;
        case LastSeenRole: return q(d.lastSeen);
        case PendingRole: return d.pendingChanges();
        default: return {};
    }
}

QHash<int, QByteArray> Controller::roleNames() const {
    return {{IdRole, "deviceId"}, {NameRole, "name"}, {TypeRole, "type"}, {StatusRole, "status"},
            {ConnectedRole, "connected"}, {LastSeenRole, "lastSeen"}, {PendingRole, "pendingCount"}};
}

QStringList Controller::workspaces() const {
    QStringList out;
    for (const auto& d : m_devices)
        if (!out.contains(q(d.workspace))) out << q(d.workspace);
    return out;
}

QStringList Controller::groups() const {
    QStringList out{QStringLiteral("All groups")};
    for (const auto& d : m_devices)
        if (d.workspace == m_filter.workspace && !out.contains(q(d.group))) out << q(d.group);
    return out;
}

QVariantMap Controller::counts() const {
    int total = 0, online = 0, offline = 0, changedCount = 0;
    for (const auto& d : m_devices) {
        if (d.workspace != m_filter.workspace) continue;
        ++total;
        switch (d.status()) {
            case ow::Status::Online: ++online; break;
            case ow::Status::Offline: ++offline; break;
            case ow::Status::Changed: ++changedCount; break;
        }
    }
    return {{"total", total}, {"online", online}, {"offline", offline}, {"changed", changedCount}};
}

QVariantList Controller::pending() const {
    QVariantList out;
    for (const auto& d : m_devices) {
        if (d.workspace != m_filter.workspace) continue;
        for (const auto& c : d.changes)
            if (!c.acknowledged)
                out << QVariantMap{{"deviceId", q(d.id)}, {"name", q(d.name)}, {"changeId", q(c.id)},
                                   {"category", q(c.category)}, {"property", q(c.property)},
                                   {"previous", q(c.previous)}, {"current", q(c.current)}, {"at", q(c.detectedAt)}};
    }
    return out;
}

void Controller::setWorkspace(const QString& workspace) {
    m_filter.workspace = workspace.toStdString();
    m_filter.group.clear();
    refresh();
}

void Controller::setGroup(const QString& group) {
    m_filter.group = group == QStringLiteral("All groups") ? std::string{} : group.toStdString();
    refresh();
}

void Controller::setQuery(const QString& query) {
    m_filter.query = query.toStdString();
    refresh();
}

void Controller::setStatusFilter(int status) {
    m_filter.status = status;
    refresh();
}

QVariantMap Controller::device(const QString& id) const {
    for (const auto& d : m_devices) {
        if (q(d.id) != id) continue;
        QVariantList history;
        for (const auto& c : d.changes)
            history << QVariantMap{{"changeId", q(c.id)}, {"property", q(c.property)}, {"previous", q(c.previous)},
                                   {"current", q(c.current)}, {"acknowledged", c.acknowledged}};
        return {{"deviceId", q(d.id)}, {"name", q(d.name)}, {"type", q(d.type)}, {"os", q(d.os)},
                {"connected", d.connected}, {"lastSeen", q(d.lastSeen)}, {"registered", q(d.registered)},
                {"changes", history}};
    }
    return {};
}

// ---- actions -------------------------------------------------------------

void Controller::acknowledge(const QString& deviceId, const QString& changeId) {
    if (live()) {
        auto* reply = request("POST", QStringLiteral("/v1/devices/%1/changes/%2/ack")
                                          .arg(QString::fromUtf8(QUrl::toPercentEncoding(deviceId)),
                                               QString::fromUtf8(QUrl::toPercentEncoding(changeId))));
        connect(reply, &QNetworkReply::finished, this, [this, reply] {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) setError(tr("Could not acknowledge: %1").arg(describe(reply)));
            fetchDevices();
        });
        return;
    }
    for (auto& d : m_devices)
        if (q(d.id) == deviceId && d.acknowledge(changeId.toStdString())) {
            refresh();
            return;
        }
}

void Controller::rename(const QString& deviceId, const QString& name) {
    if (live()) {
        setError(tr("Renaming is not implemented on the server yet."));
        return;
    }
    const QString clean = name.trimmed();
    if (clean.isEmpty() || clean.size() > 100) return;
    for (auto& d : m_devices)
        if (q(d.id) == deviceId) {
            d.name = clean.toStdString();
            refresh();
            return;
        }
}

void Controller::newPairingCode() {
    if (!live()) {
        setError(tr("Connect to a server first."));
        return;
    }
    auto* reply = request("POST", QStringLiteral("/v1/pairing-codes"));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            setError(tr("Could not create a pairing code: %1").arg(describe(reply)));
            return;
        }
        const QString code = QJsonDocument::fromJson(reply->readAll()).object().value(QStringLiteral("code")).toString();
        if (code.isEmpty()) setError(tr("The server sent an unexpected answer."));
        else emit pairingCode(code);
    });
}

// ---- server connection ---------------------------------------------------

QNetworkReply* Controller::request(const QByteArray& method, const QString& path) {
    QNetworkRequest req(QUrl(m_url + path));
    req.setRawHeader("Authorization", "Bearer " + m_token.toUtf8());
    req.setTransferTimeout(8000);
    QNetworkReply* reply = nullptr;
    if (method == "GET") reply = m_net.get(req);
    else if (method == "DELETE") reply = m_net.deleteResource(req);
    else reply = m_net.post(req, QByteArray());
    // The server uses a self-signed certificate. Accept it only if it is exactly the pinned one.
    connect(reply, &QNetworkReply::sslErrors, this, [this, reply](const QList<QSslError>& errors) {
        const QByteArray digest = QCryptographicHash::hash(reply->sslConfiguration().peerCertificate().toDer(), QCryptographicHash::Sha256);
        if (!digest.isEmpty() && QString::fromLatin1(digest.toHex()) == m_fingerprint) reply->ignoreSslErrors(errors);
    });
    return reply;
}

QString Controller::describe(QNetworkReply* reply) const {
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 401) return tr("wrong admin token");
    if (reply->error() == QNetworkReply::SslHandshakeFailedError)
        return tr("the server's certificate does not match the fingerprint you entered");
    return reply->errorString();
}

void Controller::connectToServer(const QString& urlText, const QString& fingerprint, const QString& token) {
    const QUrl url(urlText.trimmed());
    const QString fp = normalise(fingerprint);
    if (url.scheme() != QLatin1String("https") || url.host().isEmpty()) {
        setError(tr("Enter the server address as https://host:port"));
        return;
    }
    if (!isHex64(fp)) {
        setError(tr("The fingerprint must be 64 hex characters, as printed by the server."));
        return;
    }
    if (token.isEmpty()) {
        setError(tr("Enter the admin token."));
        return;
    }
    m_poll.stop();
    m_url = url.toString(QUrl::RemoveUserInfo | QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment | QUrl::StripTrailingSlash);
    m_fingerprint = fp;
    m_token = token;
    setError(tr("Connecting..."));
    fetchDevices();
}

void Controller::fetchDevices() {
    if (m_url.isEmpty()) return;
    auto* reply = request("GET", QStringLiteral("/v1/devices"));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        handleDevices(reply);
    });
}

void Controller::handleDevices(QNetworkReply* reply) {
    if (m_url.isEmpty()) return;  // disconnected while the request was in flight
    if (reply->error() != QNetworkReply::NoError) {
        const QString why = describe(reply);
        if (!live()) {
            m_url.clear();
            m_token.clear();
            setError(tr("Could not connect: %1").arg(why));
        } else {
            setError(tr("Connection problem, retrying: %1").arg(why));
        }
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
    if (!doc.isArray()) {
        setError(tr("The server sent an unexpected answer."));
        return;
    }
    std::vector<ow::Device> list;
    for (const QJsonValue& v : doc.array()) {
        const QJsonObject o = v.toObject();
        ow::Device d;
        d.id = o.value(QStringLiteral("id")).toString().toStdString();
        d.name = o.value(QStringLiteral("name")).toString().toStdString();
        d.type = "Device";
        d.workspace = "Default";
        d.group = "General";
        d.os = "Not collected yet";
        d.registered = o.value(QStringLiteral("registered_at")).toString().toStdString();
        const QString seen = o.value(QStringLiteral("last_seen_at")).toString();
        d.lastSeen = (seen.isEmpty() || seen.startsWith(QLatin1String("0001"))) ? "Never" : seen.toStdString();
        d.connected = o.value(QStringLiteral("online")).toBool();
        for (const QJsonValue& cv : o.value(QStringLiteral("changes")).toArray()) {
            const QJsonObject c = cv.toObject();
            ow::Change ch;
            ch.id = QString::number(c.value(QStringLiteral("id")).toInt()).toStdString();
            ch.category = "Configuration";
            ch.property = c.value(QStringLiteral("property")).toString().toStdString();
            ch.previous = c.value(QStringLiteral("previous")).toString().toStdString();
            ch.current = c.value(QStringLiteral("current")).toString().toStdString();
            ch.detectedAt = c.value(QStringLiteral("detected_at")).toString().toStdString();
            ch.acknowledged = c.value(QStringLiteral("acknowledged")).toBool();
            d.changes.push_back(std::move(ch));
        }
        list.push_back(std::move(d));
    }
    m_devices = std::move(list);
    setError({});
    if (!live()) {
        m_mode = QStringLiteral("live");
        m_filter.workspace = "Default";
        m_filter.group.clear();
        m_poll.start();
        emit modeChanged();
    }
    refresh();
}

// ---- LAN discovery -------------------------------------------------------

void Controller::discover() {
    m_servers.clear();
    emit serversChanged();
    if (!m_udp) {
        m_udp = new QUdpSocket(this);
        if (!m_udp->bind(QHostAddress::AnyIPv4, 0)) {
            setError(tr("Could not search the network: %1").arg(m_udp->errorString()));
            return;
        }
        connect(m_udp, &QUdpSocket::readyRead, this, &Controller::readDiscovery);
    }
    const QByteArray probe("OVERWATCH_DISCOVER_V1");
    m_udp->writeDatagram(probe, QHostAddress::Broadcast, kDiscoveryPort);
    m_udp->writeDatagram(probe, QHostAddress::LocalHost, kDiscoveryPort);
}

void Controller::readDiscovery() {
    while (m_udp->hasPendingDatagrams()) {
        const QNetworkDatagram dg = m_udp->receiveDatagram();
        const QJsonObject o = QJsonDocument::fromJson(dg.data()).object();
        const int port = o.value(QStringLiteral("port")).toInt();
        const QString fp = normalise(o.value(QStringLiteral("fp")).toString());
        bool ok = false;
        const QHostAddress sender(dg.senderAddress().toIPv4Address(&ok));
        if (!ok || o.value(QStringLiteral("v")).toInt() != 1 || port < 1 || port > 65535 || !isHex64(fp)) continue;
        // A reply from this same device can show up as 0.0.0.0; use loopback so it is connectable.
        const QString host = (sender.isNull() || sender == QHostAddress::AnyIPv4) ? QStringLiteral("127.0.0.1") : sender.toString();
        bool known = false;
        for (const QVariant& s : std::as_const(m_servers)) {
            const QVariantMap m = s.toMap();
            if (m.value(QStringLiteral("host")) == host && m.value(QStringLiteral("port")) == port) known = true;
        }
        if (known) continue;
        m_servers << QVariantMap{{"host", host}, {"port", port}, {"fingerprint", fp},
                                 {"name", o.value(QStringLiteral("name")).toString().left(60)}};
        emit serversChanged();
    }
}
