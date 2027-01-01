#pragma once
#include "datamodel.h"

namespace peti
{
// In the local frame X is the normal to the pane, Z is the extrusion
// direction and the two lateral handles move along opposite Y axes.
inline bool IsBarrier( const Item &item )
{
	return item.type == "ITEM_BARRIER" || item.type == "ITEM_BARRIER_HAZARD";
}

struct Barrier
{
	int left = 0, right = 0, height = 0;
	bool Read( const Chamber &room, int index );
	bool Write( Chamber &room, int index ) const;
	std::vector<Cell> Tiles( const Item &item ) const;
};
bool ResizeBarrier( Chamber &room, const Catalog &catalog, int index, const Barrier &span );

struct BarrierGrip
{
	int id; // 0 left (+Y), 1 height (+Z), 2 right (-Y). Fields omit height.
	Cell pos, direction;
	float outward, normal, midpoint; // Model offsets along direction, anchor X and anchor Z.
};
bool BarrierGrips( const Chamber &room, int index, std::vector<BarrierGrip> &grips );
bool DragBarrierGrip( Chamber &room, const Catalog &catalog, int index, int id, int delta );
}
