#include "git/repository.h"

namespace belka::git {

struct Repository::Private {};

Repository::Repository() : d(std::make_unique<Private>()) {}
Repository::Repository(Repository&&) noexcept = default;
Repository& Repository::operator=(Repository&&) noexcept = default;
Repository::~Repository() = default;

std::optional<Repository> Repository::open(const QString&, QString*) { return std::nullopt; }
QString Repository::workdir() const { return {}; }
QString Repository::currentBranch() const { return {}; }
std::optional<QString> Repository::mergeBase(const QString&) const { return std::nullopt; }
QList<FileChange> Repository::changes(const QString&, QString*) const { return {}; }
std::optional<FileDiff> Repository::fileDiff(const QString&, const QString&, QString*) const { return std::nullopt; }

}
