#include "herdr/herdrtypes.h"

namespace belka::herdr {

AgentStatus agentStatusFromString(QStringView) { return AgentStatus::Unknown; }
QString agentStatusToString(AgentStatus) { return {}; }

QList<Agent> Snapshot::agentsIn(const QString&) const { return {}; }
Agent* Snapshot::findAgent(const QString&) { return nullptr; }
const Agent* Snapshot::findAgent(const QString&) const { return nullptr; }
QStringList Snapshot::agentPaneIds() const { return {}; }

std::optional<Snapshot> parseSnapshotResponse(const QJsonObject&, QString*) { return std::nullopt; }

QString normalizeEventName(const QString& rawName) { return rawName; }
Event parseEvent(const QJsonObject&) { return {}; }

QByteArray encodeRequest(const QString&, const QString&, const QJsonObject&) { return {}; }
QJsonObject makeSubscribeParams(const QStringList&) { return {}; }

}
