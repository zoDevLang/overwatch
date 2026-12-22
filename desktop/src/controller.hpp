#pragma once

#include <QAbstractListModel>
#include <QNetworkAccessManager>
#include <QStringList>
#include <QTimer>
#include <QUdpSocket>
#include <QVariant>
#include <vector>

#include "device.hpp"

class QNetworkReply;
class QSslError;

// List model of the devices matching the current filter, plus dashboard state.
// Modes: "disconnected" (nothing shown), "demo" (fake sample data) and
// "live" (devices polled from an OVERWATCH Core over pinned HTTPS).
class Controller : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString mode READ mode NOTIFY modeChanged)
    Q_PROPERTY(bool demo READ demo NOTIFY modeChanged)
    Q_PROPERTY(bool live READ live NOTIFY modeChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QVariantList servers READ servers NOTIFY serversChanged)
    Q_PROPERTY(QStringList workspaces READ workspaces NOTIFY changed)
    Q_PROPERTY(QStringList groups READ groups NOTIFY changed)
    Q_PROPERTY(QVariantMap counts READ counts NOTIFY changed)
    Q_PROPERTY(QVariantList pending READ pending NOTIFY changed)

public:
    explicit Controller(bool demo, QObject* parent = nullptr);

    enum Role { IdRole = Qt::UserRole + 1, NameRole, TypeRole, StatusRole, ConnectedRole, LastSeenRole, PendingRole };

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString mode() const { return m_mode; }
    bool demo() const { return m_mode == QLatin1String("demo"); }
    bool live() const { return m_mode == QLatin1String("live"); }
    QString error() const { return m_error; }
    QVariantList servers() const { return m_servers; }
    QStringList workspaces() const;
    QStringList groups() const;
    QVariantMap counts() const;
    QVariantList pending() const;

    Q_INVOKABLE void useDemo();
    Q_INVOKABLE void discover();
    Q_INVOKABLE void connectToServer(const QString& url, const QString& fingerprint, const QString& token);
    Q_INVOKABLE void disconnectServer();
    Q_INVOKABLE void newPairingCode();
    Q_INVOKABLE void setWorkspace(const QString& workspace);
    Q_INVOKABLE void setGroup(const QString& group);
    Q_INVOKABLE void setQuery(const QString& query);
    Q_INVOKABLE void setStatusFilter(int status);
    Q_INVOKABLE QVariantMap device(const QString& id) const;
    Q_INVOKABLE void acknowledge(const QString& deviceId, const QString& changeId);
    Q_INVOKABLE void rename(const QString& deviceId, const QString& name);

signals:
    void changed();
    void modeChanged();
    void errorChanged();
    void serversChanged();
    void pairingCode(const QString& code);

private:
    void loadDemoData();
    void refresh();
    void setError(const QString& message);
    QNetworkReply* request(const QByteArray& method, const QString& path);
    void fetchDevices();
    void handleDevices(QNetworkReply* reply);
    QString describe(QNetworkReply* reply) const;
    void readDiscovery();

    QString m_mode = QStringLiteral("disconnected");
    QString m_error;
    std::vector<ow::Device> m_devices;
    std::vector<std::size_t> m_visible;
    std::vector<std::string> m_visibleIds;
    ow::Filter m_filter;

    QNetworkAccessManager m_net;
    QTimer m_poll;
    QString m_url, m_fingerprint, m_token;
    QUdpSocket* m_udp = nullptr;
    QVariantList m_servers;
};
