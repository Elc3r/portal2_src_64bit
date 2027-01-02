#include "datamodel.h"
#include "vstdlib/random.h"
#include <utility>
#include <algorithm>

namespace peti
{
// CEditorItemBase::SetValidPos (ELF 0x7aa80, Mach-O 0x2da70).
// A new item starts with +X forward and +Z up (Mach-O 0x2b9ad).
void Item::OrientOnFace( const Definition &def, int face )
{
	if ( face < 0 || face >= 6 ) return;
	const Cell up = Grid::Normal((face+3)%6);
	const Basis old(angles);
	if ( old.z == up ) return;

	// If forward runs into the new face, turn it 90 degrees about
	// old.z cross up. A tangent forward vector stays in world space.
	Cell forward = old.x;
	const int dot = forward.x*up.x + forward.y*up.y + forward.z*up.z;
	if ( dot ) forward = {-dot*old.z.x,-dot*old.z.y,-dot*old.z.z};
	if ( !up.z && old.z.z )
	{
		if ( def.desiredFacing == "DESIRES_UP" ) forward = {0,0,1};
		else if ( def.desiredFacing == "DESIRES_DOWN" ) forward = {0,0,-1};
		else if ( def.desiredFacing == "DESIRES_HORIZONTAL" && forward.z )
			forward = {up.y*forward.z,-up.x*forward.z,0};
	}
	angles = Basis::Angles(forward,up);
}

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
				if ( !Contains(p) || x == next.x || y == next.y || z == next.z )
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
	// Retail v14 also clears the Solid bits on the positive boundary layer.
	// Grid::Solid continues to block travel outside the playable volume.
	const Cell size = grid.Size();
	for ( int x = 0; x <= size.x; ++x )
		for ( int y = 0; y <= size.y; ++y )
			for ( int z = 0; z <= size.z; ++z )
			{
				Voxel &v = grid.At({x,y,z});
				v.solid = false;
				if ( x < 3 && y < 3 && z < 3 )
					for ( bool &portal : v.portal )
						portal = false;
				if ( x < size.x && y < size.y && z == size.z ) v.portal[2] = false;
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

void Item::InitializeDoor( const Definition &def, bool enabled )
{
	const size_t count = def.DoorInstanceCount();
	if ( !count ) return;
	// CItemBaseDoor::OnCreated (ELF 0xd9170) runs before LoadExtraData.
	// An absent or -1 selector retains this choice across later exports.
	properties["DoorInstanceID"] = std::to_string(RandomInt(0,int(count-1)));
	properties["Enabled"] = enabled ? "1" : "0";
}

void Chamber::Initialize( const Catalog &catalog )
{
	Initialize();
	// Each door creates its inactive partner immediately. Their item indices
	// are also used in connection endpoints and VMF target names.
	Item entry = items[0], exit = items[1];
	entry.type = "ITEM_COOP_ENTRY_DOOR";
	exit.type = "ITEM_COOP_EXIT_DOOR";
	items.insert(items.begin()+1,std::move(entry));
	items.insert(items.begin()+3,std::move(exit));
	connections.push_back({0,1,"CONNECTION_BARRIER_ANCHOR_TO_EXTENT"});
	connections.push_back({2,3,"CONNECTION_BARRIER_ANCHOR_TO_EXTENT"});

	for ( Item &item : items )
	{
		auto found = catalog.find(item.type);
		if ( found == catalog.end() ) continue;
		const Definition &def = found->second;
		item.properties = def.defaults;
		item.properties["Facing"] = "0 0 0";
		item.InitializeDoor(def,item.type != "ITEM_COOP_ENTRY_DOOR" && item.type != "ITEM_COOP_EXIT_DOOR");
	}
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
