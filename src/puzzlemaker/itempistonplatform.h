#pragma once

#include "datamodel.h"

namespace peti
{
// Handle cells and their EndHandle flags are the persisted positions.
// Apply the editable level properties to both handles as a single operation.
bool SetPistonExtents( Chamber &chamber, int index );
bool PistonOccupancy( const Chamber &chamber, int index, std::vector<OccupiedVoxel> &local );
bool PistonExport( const Chamber &chamber, int index, Fields &values );

struct PistonModel
{
	int index;    // SubType / Model index in editoritems.txt.
	float offset; // Distance from the base along the mounting normal in cells.
};

bool PistonModels( const Chamber &chamber, int index, std::vector<PistonModel> &models );
}
