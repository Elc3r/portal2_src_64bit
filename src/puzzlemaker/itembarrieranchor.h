#pragma once
#include "datamodel.h"
#include <array>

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
	// Both handles and frame instances use the edge direction as
	// local X and the pane normal as local Z.
	static Cell EdgeAngles( Cell forward, Cell up );
};
bool ResizeBarrier( Chamber &room, const Catalog &catalog, int index, const Barrier &span );

// Index oriented pane faces once for a render or export. A single cell
// can contain several perpendicular panes with different owners.
class BarrierLayout
{
public:
	struct Pane
	{
		Cell normal;
		bool grate;
		std::vector<Cell> tiles;
	};
	BarrierLayout( const Chamber &room, const Catalog &catalog );
	const Pane *Get( size_t index ) const;
	const Pane *At( Cell p, Cell normal ) const;
	bool Continues( const Pane &pane, Cell neighbor ) const;
	bool NeedsBorder( const Pane &pane, Cell p, Cell direction ) const;
private:
	std::map<size_t,Pane> panes;
	std::map<std::array<int32_t,6>,size_t> faces;
};

struct BarrierGrip
{
	int id; // 0 left (+Y), 1 height (+Z), 2 right (-Y). Fields omit height.
	Cell pos, direction;
	float outward, normal, midpoint; // Model offsets along direction, anchor X and anchor Z.
};
bool BarrierGrips( const Chamber &room, int index, std::vector<BarrierGrip> &grips );
bool DragBarrierGrip( Chamber &room, const Catalog &catalog, int index, int id, int delta );
}
