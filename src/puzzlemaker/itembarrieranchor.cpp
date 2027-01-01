#include "itembarrieranchor.h"
#include "itembarrierhazard.h"
#include <algorithm>
#include <array>
#include <tuple>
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
	else
	{
		// Rotate(90), Rotate(180), Rotate(270) around the pane's
		// normal from -Z give -Y, +Z, +Y (Mach-O 0x9219c..0x92255).
		std::swap(indices[0],indices[2]);
	}
	return true;
}

int Dot( Cell p, Cell dir ) { return p.x*dir.x + p.y*dir.y + p.z*dir.z; }

Cell Direction( const Basis &basis, int id )
{
	return id == 1 ? basis.z : basis.Apply({0,1-id,0});
}

}

// VectorAngles for the 24 axial orientations (ELF 0x115360).
Cell Barrier::EdgeAngles( Cell forward, Cell up )
{
	auto yaw = []( Cell v ) { return v.y ? v.y*90 : v.x < 0 ? 180 : 0; };
	if ( forward.z )
		return {-90*forward.z,yaw({-forward.z*up.x,-forward.z*up.y,0}),0};
	const int roll = up.z ? (up.z < 0 ? 180 : 0) : 90*(forward.y*up.x-forward.x*up.y);
	return {0,yaw(forward),roll};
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
	for ( int i = 0; i < 3; ++i )
	{
		if ( handles[i] < 0 ) continue;
		Item &handle = room.items[handles[i]];
		handle.pos = anchor.pos+b.Apply(offsets[i]);
		handle.angles = EdgeAngles(Direction(b,i),b.x);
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

BarrierLayout::BarrierLayout( const Chamber &room, const Catalog &catalog )
{
	const auto def = catalog.find("ITEM_BARRIER");
	if ( def == catalog.end() ) return;
	const char *key = "ITEM_PROPERTY_BARRIER_TYPE";
	const auto fallback = def->second.defaults.find(key);
	for ( size_t i = 0; i < room.items.size(); ++i )
	{
		const Item &item = room.items[i];
		if ( item.type != "ITEM_BARRIER" || !item.Active() ) continue;
		Barrier span;
		if ( !span.Read(room,int(i)) ) continue;
		const auto property = item.properties.find(key);
		Pane &pane = panes[i];
		pane.grate = property != item.properties.end() ? property->second == "1" :
			fallback != def->second.defaults.end() && fallback->second == "1";
		const Cell n = Basis(item.angles).x;
		pane.normal = n;
		pane.tiles = span.Tiles(item);
		std::sort(pane.tiles.begin(),pane.tiles.end(),[](Cell a, Cell b) {
			return std::tie(a.x,a.y,a.z) < std::tie(b.x,b.y,b.z);
		});
		// Insertion in factory order preserves the lowest ID on overlap.
		for ( Cell p : pane.tiles )
			if ( !room.grid.Solid(p) )
				faces.emplace(std::array<int32_t,6>{{p.x,p.y,p.z,n.x,n.y,n.z}},i);
	}
}

const BarrierLayout::Pane *BarrierLayout::Get( size_t index ) const
{
	const auto found = panes.find(index);
	return found == panes.end() ? nullptr : &found->second;
}

const BarrierLayout::Pane *BarrierLayout::At( Cell p, Cell n ) const
{
	const auto found = faces.find({{p.x,p.y,p.z,n.x,n.y,n.z}});
	return found == faces.end() ? nullptr : Get(found->second);
}

bool BarrierLayout::Continues( const Pane &pane, Cell neighbor ) const
{
	const Pane *other = At(neighbor,pane.normal);
	return other && other->grate == pane.grate;
}

bool BarrierLayout::NeedsBorder( const Pane &pane, Cell p, Cell direction ) const
{
	// ExportFrame (0xc1a34) retains seams at perpendicular joins
	// and when switching between glass and grating.
	return At(p,{-direction.x,-direction.y,-direction.z}) || !Continues(pane,p+direction);
}

bool ResizeBarrier( Chamber &room, const Catalog &catalog, int index, const Barrier &span )
{
	Chamber next = room;
	if ( !span.Write(next,index) || !next.Valid(catalog,Chamber::Validation::Edit) ) return false;
	room = std::move(next);
	return true;
}

bool BarrierGrips( const Chamber &room, int index, std::vector<BarrierGrip> &grips )
{
	grips.clear();
	Barrier span;
	if ( !span.Read(room,index) ) return false;
	const Item &item = room.items[index];
	const Basis basis(item.angles);
	const bool field = item.type == "ITEM_BARRIER_HAZARD";
	float midpoint = 0;
	if ( field )
	{
		// UpdateRenderPos (Mach-O 0xa5b10) uses the center of the
		// anchor line, even when adjacent lines meet a stepped wall.
		std::vector<HazardLine> lines;
		if ( !HazardLines(room,index,lines) ) return false;
		const HazardLine &anchor = lines[span.right];
		midpoint = 0.5f*(anchor.first+anchor.last);
	}
	// RenderModel (ELF 0xc70d0 and 0xcedb0). The triangle mesh
	// already includes an outward offset along its negative X axis.
	const Cell offsets[] = {{0,span.left,0},{0,0,span.height},{0,-span.right,0}};
	for ( int id = 0; id < 3; ++id )
	{
		if ( field && id == 1 ) continue;
		const Cell dir = Direction(basis,id);
		auto local = [&]( Cell axis ) {
			return field ? item.local[0]*axis.x+item.local[1]*axis.y+item.local[2]*axis.z : 0.0f;
		};
		grips.push_back({id,item.pos+basis.Apply(offsets[id]),dir,
		                 (field ? -0.5f : -0.25f)+local(dir),
		                 (field ? 0.16f : -0.25f)+local(basis.x),midpoint+local(basis.z)});
	}
	return true;
}

bool DragBarrierGrip( Chamber &room, const Catalog &catalog, int index, int id, int delta )
{
	Barrier span;
	if ( !delta || id < 0 || id >= 3 || !span.Read(room,index) ) return false;
	const bool field = room.items[index].type == "ITEM_BARRIER_HAZARD";
	if ( field && id == 1 ) return false;
	// SetValidPos (ELF 0xc62b0) rejects crossing the anchor.
	int &distance = id == 0 ? span.left : id == 1 ? span.height : span.right;
	const int start = distance;
	if ( delta < -start ) return false;
	distance += std::min(delta,Grid::MaxSize-1-start);
	if ( field && distance > start )
	{
		// Hazard extents follow adjacent open lines (ELF 0xcea90,
		// 0xceb4d). A blocked row stops the grip at the last reachable line.
		Chamber probe = room;
		std::vector<HazardLine> lines;
		while ( distance > start && (!span.Write(probe,index) || !HazardLines(probe,index,lines)) )
			--distance;
	}
	return start != distance && ResizeBarrier(room,catalog,index,span);
}
}
