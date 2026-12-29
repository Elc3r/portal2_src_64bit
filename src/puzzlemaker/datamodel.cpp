#include "datamodel.h"
#include <utility>

namespace peti
{
bool Grid::Contains( Cell p ) const
{
	return p.x >= 0 && p.y >= 0 && p.z >= 0 && p.x < size.x && p.y < size.y && p.z < size.z;
}

bool Grid::Resize( Cell next )
{
	for ( int i = 0; i < 3; ++i )
		if ( next.Axis(i) < 1 || next.Axis(i) > MaxSize )
			return false;
	if ( size == next )
		return true;

	std::vector<Voxel> resized( size_t(next.x+1)*(next.y+1)*(next.z+1) );
	for ( int z = 0; z <= next.z && z <= size.z; ++z )
		for ( int y = 0; y <= next.y && y <= size.y; ++y )
			for ( int x = 0; x <= next.x && x <= size.x && !cells.empty(); ++x )
			{
				Cell p(x,y,z);
				Voxel &v = resized[(size_t(z)*(next.y+1)+y)*(next.x+1)+x];
				v = At(p);
				if ( x == next.x || y == next.y || z == next.z )
					v.solid = true;
			}
	size = next;
	cells.swap(resized);
	return true;
}

Cell Grid::Normal( int face )
{
	static const Cell directions[] = { {-1,0,0}, {0,-1,0}, {0,0,-1}, {1,0,0}, {0,1,0}, {0,0,1} };
	return directions[face];
}

bool &Grid::Portal( Cell p, int face )
{
	return At( face < 3 ? p : p + Normal(face) ).portal[face%3];
}

void Chamber::Initialize()
{
	*this = Chamber();
	for ( int x = 0; x < 8; ++x )
		for ( int y = 0; y < 6; ++y )
		{
			for ( int z = 0; z < 4; ++z )
			{
				Voxel &v = grid.At( Cell(x,y,z) );
				v.solid = false;
				if ( (x < 3 && y < 3 && z < 3) || (x >= 5 && y >= 4 && z < 2) )
					for ( bool &portal : v.portal )
						portal = false;
			}
			grid.Portal( Cell(x,y,3), 5 ) = false;
		}
	auto fixed = [this]( const char *type, Cell pos, Cell angles ) {
		Item item;
		item.type = type;
		item.pos = pos;
		item.angles = angles;
		item.deletable = false;
		items.push_back(item);
	};
	fixed( "ITEM_ENTRY_DOOR", {1,0,0}, {-90,-90,0} );
	fixed( "ITEM_EXIT_DOOR", {6,5,0}, {-90,90,0} );
	fixed( "ITEM_OBSERVATION_ROOM", {7,2,3}, {-90,0,0} );
}

void History::Reset()
{
	undo.clear();
	redo.clear();
}

void History::Record( const Chamber &before )
{
	if ( undo.size() == 64 )
		undo.erase(undo.begin());
	undo.push_back(before);
	redo.clear();
}

static bool Restore( Chamber &current, std::vector<Chamber> &from, std::vector<Chamber> &to )
{
	if ( from.empty() )
		return false;
	to.push_back( std::move(current) );
	current = std::move(from.back());
	from.pop_back();
	return true;
}

bool History::Undo( Chamber &current ) { return Restore( current, undo, redo ); }
bool History::Redo( Chamber &current ) { return Restore( current, redo, undo ); }
}
