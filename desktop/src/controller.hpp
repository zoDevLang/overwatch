#pragma once

#include <QAbstractListModel>
#include <QStringList>
#include <QVariant>
#include <vector>

#include "device.hpp"

// List model of the devices matching the current filter, plus dashboard state.
// Data is held in memory until the Core API exists (Phase 3).
class Controller : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(bool demo READ demo CONSTANT)
    Q_PROPERTY(QStringList workspaces READ workspaces CONSTANT)
    Q_PROPERTY(QStringList groups READ groups NOTIFY changed)
    Q_PROPERTY(QVariantMap counts READ counts NOTIFY changed)
    Q_PROPERTY(QVariantList pending READ pending NOTIFY changed)

public:
    explicit Controller(bool demo, QObject* parent = nullptr);

    enum Role { IdRole = Qt::UserRole + 1, NameRole, TypeRole, StatusRole, ConnectedRole, LastSeenRole, PendingRole };

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool demo() const { return m_demo; }
    QStringList workspaces() const;
    QStringList groups() const;
    QVariantMap counts() const;
    QVariantList pending() const;

    Q_INVOKABLE void setWorkspace(const QString& workspace);
    Q_INVOKABLE void setGroup(const QString& group);
    Q_INVOKABLE void setQuery(const QString& query);
    Q_INVOKABLE void setStatusFilter(int status);
    Q_INVOKABLE QVariantMap device(const QString& id) const;
    Q_INVOKABLE void acknowledge(const QString& deviceId, const QString& changeId);
    Q_INVOKABLE void rename(const QString& deviceId, const QString& name);

signals:
    void changed();

private:
    void loadDemoData();
    void refresh();

    bool m_demo;
    std::vector<ow::Device> m_devices;
    std::vector<std::size_t> m_visible;
    ow::Filter m_filter;
};
