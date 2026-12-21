#include "controller.hpp"

namespace {
QString q(const std::string& s) { return QString::fromStdString(s); }
}

Controller::Controller(bool demo, QObject* parent) : QAbstractListModel(parent), m_demo(demo) {
    if (demo) loadDemoData();
    m_filter.workspace = demo ? "School" : "";
    refresh();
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

void Controller::refresh() {
    beginResetModel();
    m_visible.clear();
    for (std::size_t i = 0; i < m_devices.size(); ++i)
        if (m_filter.matches(m_devices[i])) m_visible.push_back(i);
    endResetModel();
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

void Controller::acknowledge(const QString& deviceId, const QString& changeId) {
    for (auto& d : m_devices)
        if (q(d.id) == deviceId && d.acknowledge(changeId.toStdString())) {
            refresh();
            return;
        }
}

void Controller::rename(const QString& deviceId, const QString& name) {
    const QString clean = name.trimmed();
    if (clean.isEmpty() || clean.size() > 100) return;
    for (auto& d : m_devices)
        if (q(d.id) == deviceId) {
            d.name = clean.toStdString();
            refresh();
            return;
        }
}
