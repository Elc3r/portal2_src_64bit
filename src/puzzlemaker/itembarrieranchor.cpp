#include "itembarrieranchor.h"
#include <array>
#include <utility>

namespace peti
{
namespace
{
bool Handles( const Chamber &room, int index, std::array<int,3> &indices )
{
	if ( size_t(index) >= room.items.size() || !IsBarrier(room.items[index]) ||
	     !room.grid.Contains(room.items[index].pos) ) return false;
	const Item &item = room.items[index];
	const bool field = item.type == "ITEM_BARRIER_HAZARD";
	const size_t expected = field ? 2 : 3;
	size_t n = 0;
	for ( const Connection &link : room.connections )
	{
		if ( link.sender != index || link.type != "CONNECTION_BARRIER_ANCHOR_TO_EXTENT" ) continue;
		if ( n >= expected || size_t(link.receiver) >= room.items.size() ||
		     room.items[link.receiver].type != item.type+"_EXTENT" ) return false;
		for ( size_t j = 0; j < n; ++j ) if ( indices[j] == link.receiver ) return false;
		indices[n++] = link.receiver;
	}
	if ( n != expected ) return false;
	if ( field )
	{
		// The hazard has only the two lateral grips. The first is on
		// the negative world side (Mach-O 0x9bcb0).
		const Cell y = Basis(item.angles).y;
		indices[2] = indices[1];
		indices[1] = -1;
		if ( y.x+y.y+y.z > 0 ) std::swap(indices[0],indices[2]);
	}
	return true;
}

int Dot( Cell p, Cell dir ) { return p.x*dir.x + p.y*dir.y + p.z*dir.z; }
}

// The anchor owns three extents (ELF 0xbe2f0 and 0xbe3d0). Recover
// distances from the positions even if the connections were reordered.
bool Barrier::Read( const Chamber &room, int index )
{
	std::array<int,3> handles;
	if ( !Handles(room,index,handles) ) return false;
	const Item &item = room.items[index];
	const Basis b(item.angles);
	Barrier result;
	for ( int i : handles )
	{
		if ( i < 0 ) continue;
		const Cell p = room.items[i].pos;
		if ( !room.grid.Contains(p) ) return false;
		if ( p == item.pos ) continue;
		Cell offset(p.x-item.pos.x,p.y-item.pos.y,p.z-item.pos.z);
		const int y = Dot(offset,b.y), z = Dot(offset,b.z);
		if ( Dot(offset,b.x) || z < 0 || (z && (y || handles[1] < 0)) ) return false;
		int &distance = z ? result.height : y > 0 ? result.left : result.right;
		if ( distance ) return false;
		distance = z ? z : y > 0 ? y : -y;
	}
	*this = result;
	return true;
}

bool Barrier::Write( Chamber &room, int index ) const
{
	std::array<int,3> handles;
	if ( !Handles(room,index,handles) || left < 0 || right < 0 || height < 0 ||
	     left >= Grid::MaxSize || right >= Grid::MaxSize || height >= Grid::MaxSize ) return false;
	if ( handles[1] < 0 && height ) return false;
	const Item &anchor = room.items[index];
	const Basis b(anchor.angles);
	const Cell offsets[] = {{0,left,0},{0,0,height},{0,-right,0}};
	for ( Cell p : offsets )
		if ( !room.grid.Contains(anchor.pos+b.Apply(p)) ) return false;
	// Each grip points along the barrier normal and away from the anchor.
	for ( int i = 0; i < 3; ++i )
	{
		if ( handles[i] < 0 ) continue;
		Item &handle = room.items[handles[i]];
		handle.pos = anchor.pos+b.Apply(offsets[i]);
		handle.angles = anchor.angles;
		handle.angles.z = (anchor.angles.z%360 + (i-1)*90)%360;
	}
	return true;
}

std::vector<Cell> Barrier::Tiles( const Item &item ) const
{
	std::vector<Cell> cells;
	const Basis b(item.angles);
	for ( int y = -right; y <= left; ++y )
		for ( int z = 0; z <= height; ++z )
			cells.push_back(item.pos+b.Apply({0,y,z}));
	return cells;
}

bool ResizeBarrier( Chamber &room, const Catalog &catalog, int index, const Barrier &span )
{
	Chamber next = room;
	if ( !span.Write(next,index) || !next.Valid(catalog) ) return false;
	room = std::move(next);
	return true;
}
}
