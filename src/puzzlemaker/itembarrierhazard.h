#pragma once
#include "datamodel.h"

namespace peti
{
// Coordinates in the anchor frame. Each emitter pair has independent
// endpoints along local Z, even for adjacent rows of the same field.
struct HazardLine
{
	int y, first, last;
	int Length() const { return last-first+1; }
	Cell Position( const Item &anchor, int z ) const
	{
		return anchor.pos+Basis(anchor.angles).Apply({0,y,z});
	}
};

int HazardType( const Fields &properties );
bool HazardLines( const Chamber &room, int index, std::vector<HazardLine> &lines );
bool HazardFootprint( const Chamber &room, int index, std::vector<OccupiedVoxel> &volume );
}
