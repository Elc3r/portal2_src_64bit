#pragma once
#include "datamodel.h"

struct PuzzleFilesInfo_t;

namespace peti
{
bool Upgrade( KeyValues &root );
bool ReadPuzzle( KeyValues &root, Chamber &chamber, PuzzleFilesInfo_t &info, bool &previewDirty );
void WritePuzzle( KeyValues &root, const Chamber &chamber, const PuzzleFilesInfo_t &info, bool previewDirty );
}
