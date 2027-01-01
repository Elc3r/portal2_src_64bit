#pragma once

#include "datamodel.h"

namespace peti
{
// Handle cells and their EndHandle flags are the persisted positions.
// Apply the editable level properties to both handles as a single operation.
bool SetPistonExtents( Chamber &chamber, int index );
bool PistonOccupancy( const Chamber &chamber, int index, std::vector<OccupiedVoxel> &local );
bool PistonExport( const Chamber &chamber, int index, Fields &values );

struct PistonGrip
{
	bool end;
	float offset; // Distance from the mounting face along the normal, in cells.
	bool descending; // Shift both grips toward the forward/right corner and flip the arrow.
};

bool PistonGrips( const Chamber &chamber, int index, std::vector<PistonGrip> &grips );
// Delta is measured in whole cells from the original grip along the mounting normal.
bool DragPistonGrip( Chamber &chamber, const Catalog &catalog, int index, bool end, int delta );

struct PistonModel
{
	int index;    // SubType / Model index in editoritems.txt.
	float offset; // Distance from the base along the mounting normal in cells.
};

bool PistonModels( const Chamber &chamber, int index, std::vector<PistonModel> &models );
}
