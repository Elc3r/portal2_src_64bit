#include "itemrailplatform.h"
#include "tier1/strtools.h"
#include <algorithm>
#include <array>

namespace peti
{
namespace
{
bool Handles( const Chamber &room, int index, std::array<int,4> &handles )
{
	if ( size_t(index) >= room.items.size() || room.items[index].type != "ITEM_RAIL_PLATFORM" )
		return false;
	size_t n = 0;
	for ( const Connection &link : room.connections )
	{
		if ( link.sender != index || link.type != "CONNECTION_BARRIER_ANCHOR_TO_EXTENT" ) continue;
		if ( n == handles.size() || size_t(link.receiver) >= room.items.size() ||
		     room.items[link.receiver].type != "ITEM_RAIL_PLATFORM_EXTENT" ||
		     !room.grid.Contains(room.items[link.receiver].pos) )
			return false;
		handles[n++] = link.receiver;
	}
	return n == handles.size() && room.grid.Contains(room.items[index].pos);
}

int Dot( Cell a, Cell b ) { return a.x*b.x+a.y*b.y+a.z*b.z; }
Cell Scale( Cell p, int n ) { return {p.x*n,p.y*n,p.z*n}; }

Cell Orientation( Cell forward, Cell up )
{
	for ( int pitch : {0,-90,90} )
		for ( int yaw : {0,90,180,-90} )
			for ( int roll : {0,90,180,-90} )
			{
				Cell angles(pitch,yaw,roll);
				const Basis b(angles);
				if ( b.x == forward && b.z == up ) return angles;
			}
	return {};
}
}

Cell Rail::Step( const Item &item ) const
{
	const Basis b(item.angles);
	return axis ? b.y : b.x;
}

Cell Rail::Position( const Item &item, int i ) const
{
	return item.pos + Scale(Step(item),i-behind);
}

Cell Rail::TrackAngles( const Item &item ) const
{
	if ( !Length() ) return item.angles;
	Cell step = Step(item);
	if ( step.x+step.y+step.z < 0 ) step = Scale(step,-1);
	return Orientation(step,Basis(item.angles).z);
}

// CItemRailPlatform::GetMinsMaxs (ELF 0xe7cc0). Derive travel from
// the handles, not stale replacement strings in the save file.
bool Rail::Read( const Chamber &room, int index )
{
	std::array<int,4> handles;
	if ( !Handles(room,index,handles) ) return false;
	const Item &item = room.items[index];
	const Basis b(item.angles);
	Rail span;
	// With the track collapsed the first handle retains the chosen axis.
	span.axis = Basis(room.items[handles[0]].angles).x == b.y ? 1 : 0;
	for ( int h : handles )
	{
		Cell offset = room.items[h].pos + Scale(item.pos,-1);
		if ( offset == Cell() ) continue;
		int x = Dot(offset,b.x), y = Dot(offset,b.y);
		if ( Dot(offset,b.z) || (x && y) || (span.Length() && span.axis != int(y != 0)) )
			return false;
		span.axis = y != 0;
		const int distance = x+y;
		int &end = distance < 0 ? span.behind : span.ahead;
		if ( end ) return false;
		end = std::abs(distance);
	}
	for ( int i = 0; i <= span.Length(); ++i )
		if ( room.grid.Solid(span.Position(item,i)) ) return false;
	*this = span;
	return true;
}

// ELF 0xe7da0. Counting begins at the lower world coordinate. At
// exactly halfway the platform starts in the negative world direction.
void Rail::Export( const Item &item, Fields &values ) const
{
	const Cell step = Step(item);
	const bool positive = step.x+step.y+step.z > 0;
	int start = positive ? behind : ahead;
	float fraction = Length() ? float(start)/Length() : 0;
	const bool reverse = fraction >= 0.5f;
	if ( reverse ) fraction = 1.0f-fraction;
	char text[32];
	V_snprintf(text,sizeof(text),"%g",double(fraction));
	values["ITEM_PROPERTY_RAIL_STARTING_POSITION"] = text;
	values["ITEM_PROPERTY_RAIL_TRAVEL_DISTANCE"] = std::to_string(128*Length());
	const bool backwards = positive == reverse;
	values["ITEM_PROPERTY_RAIL_TRAVEL_DIRECTION"] = !Length() ? "0" :
		axis ? (backwards ? "0 270 0" : "0 90 0") : (backwards ? "0 180 0" : "0 0 0");
}

bool Rail::Write( Chamber &room, int index ) const
{
	std::array<int,4> handles;
	if ( (axis != 0 && axis != 1) || behind < 0 || ahead < 0 ||
	     behind >= Grid::MaxSize || ahead >= Grid::MaxSize || !Handles(room,index,handles) )
		return false;
	Item &item = room.items[index];
	if ( !room.grid.Contains(Position(item,0)) || !room.grid.Contains(Position(item,Length())) ) return false;
	const Basis b(item.angles);
	for ( int i = 0; i < 4; ++i )
	{
		Item &handle = room.items[handles[i]];
		const int direction = (i+axis)%4;
		const Cell dir = Scale(direction%2 ? b.y : b.x,direction >= 2 ? -1 : 1);
		handle.angles = Orientation(dir,b.z);
		handle.pos = item.pos + Scale(dir,i%2 == 0 ? (i >= 2 ? behind : ahead) : 0);
	}
	Export(item,item.properties);
	return true;
}

bool ResizeRail( Chamber &room, const Catalog &catalog, int index, const Rail &rail )
{
	Chamber next = room;
	if ( !rail.Write(next,index) || !next.Valid(catalog) ) return false;
	room = std::move(next);
	return true;
}
}
