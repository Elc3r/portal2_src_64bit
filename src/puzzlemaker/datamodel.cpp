#include "datamodel.h"
#include <array>
#include <functional>
#include <queue>
#include <set>
#include <utility>
#include <algorithm>

namespace peti
{
// CreateConnectionsFlyOut (Mach-O 0x73510) and the corresponding heart
// callbacks enumerate inputs if present, otherwise outputs, in storage order.
std::vector<size_t> Chamber::MenuConnections( int item ) const
{
	std::vector<size_t> inputs, outputs;
	if ( size_t(item) >= items.size() ) return {};
	for ( size_t i = 0; i < connections.size(); ++i )
	{
		const Connection &link = connections[i];
		if ( link.UserLink(item) )
			(link.receiver == item ? inputs : outputs).push_back(i);
	}
	if ( !inputs.empty() ) return inputs;
	return outputs;
}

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

bool Grid::Exposed( Cell p, int face ) const
{
	return face >= 0 && face < 6 && !Solid(p) && Solid(p+Normal(face));
}

std::vector<Cell> Grid::SelectFaces( Cell start, Cell end, int face, bool flood ) const
{
	if ( !Exposed(start,face) || !Exposed(end,face) || start.Axis(face%3) != end.Axis(face%3) )
		return {};
	// FloodFillSurfaceSelection (Mach-O 0x27690) follows the plane.
	// A mouse drag instead bounds the selection by two opposite corners.
	if ( flood )
	{
		std::vector<Cell> result = { start };
		std::vector<bool> visited(cells.size());
		visited[Index(start)] = true;
		for ( size_t i = 0; i < result.size(); ++i )
			for ( int dir = 0; dir < 6; ++dir )
			{
				if ( dir%3 == face%3 ) continue;
				Cell p = result[i]+Normal(dir);
				if ( !Exposed(p,face) || visited[Index(p)] ) continue;
				visited[Index(p)] = true;
				result.push_back(p);
			}
		return result;
	}
	std::vector<Cell> result;
	for ( int z = std::min(start.z,end.z); z <= std::max(start.z,end.z); ++z )
		for ( int y = std::min(start.y,end.y); y <= std::max(start.y,end.y); ++y )
			for ( int x = std::min(start.x,end.x); x <= std::max(start.x,end.x); ++x )
			{
				Cell p(x,y,z);
				if ( Exposed(p,face) ) result.push_back(p);
			}
	return result;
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
				if ( x < 3 && y < 3 && z < 3 )
					for ( bool &portal : v.portal )
						portal = false;
			}
			grid.Portal( Cell(x,y,3), 5 ) = false;
		}
	// The exit also paints the shared positive X and Y boundary faces.
	for ( int x = 5; x <= 8; ++x )
		for ( int y = 5; y <= 6; ++y )
			for ( int z = 0; z < 2; ++z )
				for ( bool &portal : grid.At(Cell(x,y,z)).portal )
					portal = false;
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
	// FloodMap (ELF 0x89df0..0x89e38, Mach-O 0x3a0ef..0x3a148)
	// charges one per step and nine extra for a turn. Our face centers
	// are eight GetAntLineNode steps apart (Mach-O 0x2059f..0x205af).
	struct Node { Face face; Cell edge; int parent, firstDir, cost; };
	std::vector<Node> nodes = { { first,{},-1,-1,0 } };
	// Until item-specific connector points are available, preserve the
	// previous first-step preference for equal-cost paths at the destination.
	using Entry = std::pair<int,int>; // Cost, then stable discovery order.
	std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> queue;
	std::vector<int> best(6*size.x*size.y*size.z,-1);
	best[key(first)] = 0;
	queue.emplace(0,0);
	while ( !queue.empty() )
	{
		const int cost = queue.top().first, i = queue.top().second;
		queue.pop();
		const Face cur = nodes[i].face;
		if ( i != best[key(cur)] ) continue;
		if ( key(cur) == key(last) )
		{
			std::vector<LineSegment> result;
			for ( int j = i; j > 0; j = nodes[j].parent )
			{
				const Node &n = nodes[j];
				const Face &prev = nodes[n.parent].face;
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
			// Compare against the incoming edge on this face so folding
			// from a floor onto a wall preserves the straight heading.
			const Cell edge = cur.Center()+step;
			if ( i && edge == nodes[i].edge ) continue;
			const bool turn = i && !(nodes[i].edge+step == cur.Center());
			const int nextCost = cost+8+(turn ? 9 : 0);
			Cell p = cur.cell+step;
			Cell corner = p+Grid::Normal(cur.side);
			Face next = {p,cur.side};
			if ( grid.Solid(p) ) next = {cur.cell,dir};
			else if ( !grid.Solid(corner) ) next = {corner,(dir+3)%6};
			const int firstDir = i ? nodes[i].firstDir : dir;
			const int endpoint = key(next);
			int &previous = best[endpoint];
			if ( previous >= 0 )
			{
				const Node &prior = nodes[previous];
				if ( prior.cost < nextCost ) continue;
				if ( prior.cost == nextCost && (endpoint != key(last) || prior.firstDir <= firstDir) ) continue;
			}
			previous = int(nodes.size());
			queue.emplace(nextCost,previous);
			nodes.push_back({next,edge,i,firstDir,nextCost});
		}
	}
	return {};
}

// GetXYonPlane (Mach-O 0x10f730): canonical in-plane X axis per surface orientation.
static Cell PlaneX( int face )
{
	static const Cell axes[] = { {0,1,0}, {-1,0,0}, {1,0,0}, {0,-1,0}, {1,0,0}, {1,0,0} };
	return axes[face];
}

ConnectionSigns LayoutConnectionSigns( const Chamber &chamber, const Catalog &catalog )
{
	// CAntLineTextureManager (Mach-O 0x7894, 0x88d3, 0x96d0).
	static const struct Shape { const char *texture, *material; } shapes[] = {
		{ "signage_shape_box.png", "signage/shape05" },
		{ "signage_shape_cross.png", "signage/shape04" },
		{ "signage_shape_dot.png", "signage/shape01" },
		{ "signage_shape_moon.png", "signage/shape02" },
		{ "signage_shape_slash.png", "signage/signage_shape_slash" },
		{ "signage_shape_triangle.png", "signage/shape03" },
		{ "signage_shape_sine.png", "signage/signage_shape_sine" },
		{ "signage_shape_star.png", "signage/signage_shape_star" },
		{ "signage_shape_circle.png", "signage/signage_shape_circle" },
		{ "signage_shape_wavy.png", "signage/signage_shape_wavy" }
	};
	ConnectionSigns result;
	size_t next = 0;
	std::set<std::array<int,4>> used;
	for ( size_t i = 0; i < chamber.connections.size(); ++i )
	{
		const Connection &link = chamber.connections[i];
		if ( link.type != "CONNECTION_STANDARD" && link.type != "CONNECTION_TBEAM_POLARITY" ) continue;
		if ( size_t(link.sender) >= chamber.items.size() || size_t(link.receiver) >= chamber.items.size() ) continue;
		const Item &a = chamber.items[link.sender], &b = chamber.items[link.receiver];
		if ( !a.Active() || !b.Active() || LinkVisibility(a,b) != ConnectionVisibility::Signage ) continue;
		const Shape &shape = shapes[next++ % (sizeof(shapes)/sizeof(shapes[0]))];
		for ( const Item *item : { &a, &b } )
		{
			auto def = catalog.find(item->type);
			if ( def == catalog.end() ) continue;
			Basis basis(item->angles);
			int face = 0;
			while ( face < 6 && !(Grid::Normal(face) == basis.Apply({0,0,-1})) ) ++face;
			if ( face == 6 ) continue;
			// RecomputeConnectionPoints (0x32727) uses eighths centered
			// on 3.5. Try lower-priority points if the sign would float.
			const Cell p = item->pos;
			const Cell origin(p.x*128+64,p.y*128+64,p.z*128+64);
			ConnectionSign sign = {};
			int priority = 0;
			for ( const ConnectionPoint &point : def->second.points )
			{
				if ( sign.texture && point.priority >= priority ) continue;
				const Cell offset = point.signageOffset;
				const Cell center = origin + basis.Apply({offset.x*16-56,offset.y*16-56,-64});
				Cell cell = p;
				if ( center.x < 0 || center.y < 0 || center.z < 0 ) continue;
				if ( face%3 != 0 ) cell.x = center.x/128;
				if ( face%3 != 1 ) cell.y = center.y/128;
				if ( face%3 != 2 ) cell.z = center.z/128;
				if ( !chamber.grid.Exposed(cell,face) || used.count({{center.x,center.y,center.z,face}}) ) continue;
				priority = point.priority;
				sign = {cell,center,PlaneX(face),face,shape.texture,shape.material};
			}
			if ( sign.texture )
			{
				used.insert({{sign.center.x,sign.center.y,sign.center.z,face}});
				result[i].push_back(sign);
			}
		}
	}
	return result;
}

std::vector<IndicatorStrip> LayoutIndicators( const std::vector<std::vector<LineSegment>> &routes )
{
	auto scale = [](Cell p, int n) { return Cell(p.x*n,p.y*n,p.z*n); };
	using Point = std::array<int32_t,3>;
	using CornerKey = std::array<int32_t,7>;
	using SegmentKey = std::array<int32_t,10>;
	auto cornerKey = [](Cell cell, int face, Cell pt) -> CornerKey {
		return {{cell.x,cell.y,cell.z,face,pt.x,pt.y,pt.z}};
	};
	auto segmentKey = [](const LineSegment &seg) -> SegmentKey {
		Point a = {{seg.from.x,seg.from.y,seg.from.z}};
		Point b = {{seg.to.x,seg.to.y,seg.to.z}};
		if ( b < a ) std::swap(a,b);
		return {{seg.cell.x,seg.cell.y,seg.cell.z,seg.face,a[0],a[1],a[2],b[0],b[1],b[2]}};
	};

	// Collect coplanar 90-degree turns per route before emitting straight
	// overlays so shared or branching paths trim cleanly without duplicates
	// (Mach-O 0x3a7f3, 0x3b890, 0x3c0b0; ELF 0x878a0, 0xefc10).
	std::set<CornerKey> cornerSet;
	std::vector<IndicatorStrip> corners;
	std::set<SegmentKey> segmentSet;
	std::vector<std::pair<LineSegment,std::size_t>> segments;
	for ( std::size_t path = 0; path < routes.size(); ++path )
	{
		const auto &route = routes[path];
		for ( size_t i = 0; i < route.size(); ++i )
		{
			const LineSegment &seg = route[i];
			if ( segmentSet.insert(segmentKey(seg)).second )
				segments.emplace_back(seg,path);
			if ( i == 0 ) continue;
			const LineSegment &prev = route[i-1];
			if ( prev.face != seg.face || !(prev.cell == seg.cell) || !(prev.to == seg.from) )
				continue;
			Cell d0 = prev.to+scale(prev.from,-1);
			Cell d1 = seg.to+scale(seg.from,-1);
			if ( d0.x*d1.x + d0.y*d1.y + d0.z*d1.z != 0 )
				continue;
			if ( cornerSet.insert(cornerKey(seg.cell,seg.face,seg.from)).second )
				corners.push_back({seg.cell,seg.face,scale(seg.from,64),PlaneX(seg.face),1,true,path});
		}
	}

	std::vector<IndicatorStrip> strips;
	strips.reserve(segments.size()+corners.size());
	for ( const auto &entry : segments )
	{
		const LineSegment &seg = entry.first;
		Cell axis = seg.to+scale(seg.from,-1);
		// Each half-cell holds four dots. Leave one dot clear at either
		// end that meets a ring, including on shared branches.
		int first = cornerSet.count(cornerKey(seg.cell,seg.face,seg.from)) ? 1 : 0;
		int end = cornerSet.count(cornerKey(seg.cell,seg.face,seg.to)) ? 3 : 4;
		Cell center = scale(seg.from,64)+scale(axis,(first+end)*8);
		strips.push_back({seg.cell,seg.face,center,axis,end-first,false,entry.second});
	}
	strips.insert(strips.end(),corners.begin(),corners.end());
	return strips;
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
