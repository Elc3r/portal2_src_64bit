#include "itemgoo.h"
#include <cmath>

namespace peti
{
namespace
{
bool ValidSeed( const Grid &grid, const Item &item )
{
	if ( item.type != "ITEM_GOO" || !item.Active() || grid.Solid(item.pos) ) return false;
	for ( float f : item.local )
		if ( !std::isfinite(f) || std::fabs(f) > Grid::MaxSize ) return false;

	// CItemGoo::Validate (ELF 0xdb650) clears the submerged flag but
	// keeps the base attachment check (Mach-O 0x2e5d2). The goo item
	// has a single COLLIDE_NOTHING voxel and can mount on any solid.
	return grid.Solid(item.pos + Basis(item.angles).Apply({0,0,-1}));
}
}

GooVolume::GooVolume( const Chamber &room ) : size(room.grid.Size())
{
	std::vector<Cell> pending;
	for ( const Item &item : room.items )
	{
		if ( !ValidSeed(room.grid,item) ) continue;
		if ( cells.empty() ) cells.resize(size_t(size.x)*size.y*size.z,Dry);
		const int level = item.pos.z;
		// FloodFillGoo / ValidFloodPos (ELF 0x74770 / 0x6abf0).
		// A higher source can submerge an existing surface and continue
		// through it. Mark cells when queued to avoid duplicate visits.
		auto visit = [&](Cell p) {
			if ( p.z > level || room.grid.Solid(p) ) return;
			State &state = cells[Index(p)];
			if ( state != Dry && !(state == Top && p.z < level) ) return;
			state = p.z == level ? Top : Submerged;
			pending.push_back(p);
		};
		visit(item.pos);
		while ( !pending.empty() )
		{
			Cell p = pending.back();
			pending.pop_back();
			for ( int i = 0; i < 6; ++i ) visit(p + Grid::Normal(i));
		}
	}

	if ( cells.empty() ) return;
	// VMFWorld (Mach-O 0x15310) compares only the sources that are
	// still on the surface after all higher floods have run.
	int height = -1;
	for ( const Item &item : room.items )
	{
		if ( !ValidSeed(room.grid,item) || !Surface(item.pos) ) continue;
		if ( height >= 0 && height != item.pos.z )
		{
			cheap = true;
			break;
		}
		height = item.pos.z;
	}

	for ( int x = 0; x < size.x; ++x )
		for ( int y = 0; y < size.y; ++y )
			for ( int z = 0; z < size.z; ++z )
			{
				Cell p(x,y,z);
				if ( cells[Index(p)] == Top ) surfaces.push_back(p);
			}
}

GooVolume::State GooVolume::At( Cell p ) const
{
	if ( cells.empty() || !p.Inside({},size+Cell(-1,-1,-1)) ) return Dry;
	return cells[Index(p)];
}

bool GooVolume::Contains( Cell p ) const { return At(p) != Dry; }
bool GooVolume::Surface( Cell p ) const { return At(p) == Top; }

Cell GooVolume::Bottom( Cell top ) const
{
	while ( top.z > 0 && Contains(top+Cell(0,0,-1)) ) --top.z;
	return top;
}
}
