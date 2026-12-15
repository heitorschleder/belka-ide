#include "herdr/herdrclient.h"

namespace belka::herdr {

struct HerdrClient::Private {
    Snapshot snapshot;
};

HerdrClient::HerdrClient(QObject* parent) : QObject(parent), d(std::make_unique<Private>()) {}
HerdrClient::~HerdrClient() = default;

QString HerdrClient::defaultSocketPath() { return {}; }
void HerdrClient::start(const QString&) {}
void HerdrClient::stop() {}
bool HerdrClient::isConnected() const { return false; }
const Snapshot& HerdrClient::snapshot() const { return d->snapshot; }

}
