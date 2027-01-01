#pragma once
#include "datamodel.h"
#include <functional>

struct PuzzleFilesInfo_t;

namespace peti
{
// The optional writer receives each old version in order, then the current
// version. A failed conversion or write leaves the caller's tree unchanged.
using PuzzleVersionWriter = std::function<bool(KeyValues &)>;
bool Upgrade( KeyValues &root, const PuzzleVersionWriter &write = {} );
bool ReadPuzzle( KeyValues &root, Chamber &chamber, PuzzleFilesInfo_t &info, bool &previewDirty,
                 const Catalog &catalog = {} );
void WritePuzzle( KeyValues &root, const Chamber &chamber, const PuzzleFilesInfo_t &info, bool previewDirty );
}
