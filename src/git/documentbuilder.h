#pragma once

#include "diff/diffdocument.h"
#include "git/gittypes.h"

namespace belka::git {

diff::DiffDocument toDocument(const FileDiff& fileDiff);

}
