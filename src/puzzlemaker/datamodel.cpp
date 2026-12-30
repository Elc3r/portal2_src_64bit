#include "datamodel.h"
#include <utility>
#include <algorithm>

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

// Walk exposed voxel faces. Adjacent faces either share a plane, meet in
// an inside corner, or wrap around the outside of a solid block.
std::vector<LineSegment> RouteConnection( const Grid &grid, const Item &sender, const Item &receiver )
{
	struct Face
	{
		Cell cell;
		int side;
		Cell Center() const
		{
			return cell+cell+Cell(1,1,1)+Grid::Normal(side);
		}
	};
	auto attached = [&](const Item &item) {
		Cell back = Basis(item.angles).Apply({0,0,-1});
		int side = 0;
		while ( side < 6 && !(Grid::Normal(side) == back) ) ++side;
		return Face{ item.pos,side };
	};
	const Face first = attached(sender), last = attached(receiver);
	if ( first.side == 6 || last.side == 6 || grid.Solid(first.cell) || grid.Solid(last.cell) ||
	     !grid.Solid(first.cell+Grid::Normal(first.side)) || !grid.Solid(last.cell+Grid::Normal(last.side)) )
		return {};
	const Cell size = grid.Size();
	auto key = [size](Face face) {
		Cell p = face.cell;
		return 6*(p.x+size.x*(p.y+size.y*p.z))+face.side;
	};
	struct Node { Face face; Cell edge; int parent; };
	std::vector<Node> queue = { { first,{},-1 } };
	std::vector<bool> visited(6*size.x*size.y*size.z);
	visited[key(first)] = true;
	for ( size_t i = 0; i < queue.size(); ++i )
	{
		const Face cur = queue[i].face;
		if ( key(cur) == key(last) )
		{
			std::vector<LineSegment> result;
			for ( int j = int(i); queue[j].parent >= 0; j = queue[j].parent )
			{
				const Node &n = queue[j];
				const Face &prev = queue[n.parent].face;
				result.push_back({ n.face.cell,n.face.side,n.edge,n.face.Center() });
				result.push_back({ prev.cell,prev.side,prev.Center(),n.edge });
			}
			std::reverse(result.begin(),result.end());
			return result;
		}
		for ( int dir = 0; dir < 6; ++dir )
		{
			if ( dir%3 == cur.side%3 ) continue;
			Cell step = Grid::Normal(dir);
			Cell p = cur.cell+step;
			Cell corner = p+Grid::Normal(cur.side);
			Face next = {p,cur.side};
			if ( grid.Solid(p) ) next = {cur.cell,dir};
			else if ( !grid.Solid(corner) ) next = {corner,(dir+3)%6};
			if ( visited[key(next)] ) continue;
			visited[key(next)] = true;
			queue.push_back({next,cur.Center()+step,int(i)});
		}
	}
	return {};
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
