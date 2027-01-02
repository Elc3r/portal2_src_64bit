#include "itemgoo.h"
#include "itemexitdoor.h"
#include "itemcatapult.h"
#include "itembarrieranchor.h"
#include "itembarrierhazard.h"
#include "itemrailplatform.h"
#include "itempistonplatform.h"
#include "itemangledpanel.h"
#include "datamodel.h"
#include "vmf.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <tuple>

namespace peti
{
namespace
{
const char Standard[] = "CONNECTION_STANDARD";
const char Polarity[] = "CONNECTION_TBEAM_POLARITY";
const char Extent[] = "CONNECTION_BARRIER_ANCHOR_TO_EXTENT";
const char CubeDropper[] = "CONNECTION_BOX_DROPPER";
const char PaintDropper[] = "CONNECTION_PAINT_DROPPER";
const char Target[] = "CONNECTION_CATAPULT_TARGET";
const char Count[] = "ITEM_PROPERTY_CONNECTION_COUNT";
const char CountPolarity[] = "ITEM_PROPERTY_CONNECTION_COUNT_POLARITY";

bool InRange( const Chamber &chamber, int index )
{
	return index >= 0 && size_t(index) < chamber.items.size();
}

const char DropperSwitch[] = "ITEM_PROPERTY_DROPPER_ENABLED";

bool IsDropper( const Item &item )
{
	return item.type == "ITEM_DROPPER_CUBE" || item.type == "ITEM_DROPPER_PAINT";
}

bool DropperEnabled( const Item &item )
{
	auto it = item.properties.find(DropperSwitch);
	return it == item.properties.end() || it->second != "0";
}

int ExtentCount( const std::string &type )
{
	// IsFullyFormed tests each corresponding child pointer on Linux at
	// 0xbe2f0, 0xc7400, 0xe3300 and 0xe70a0 respectively.
	if ( type == "ITEM_BARRIER" ) return 3;
	if ( type == "ITEM_BARRIER_HAZARD" || type == "ITEM_PISTON_PLATFORM" ) return 2;
	if ( type == "ITEM_RAIL_PLATFORM" ) return 4;
	return 0;
}

Cell FindSupport( const Grid &grid, Cell p, int dz )
{
	while ( !grid.Solid(p + Cell(0,0,dz)) )
		p.z += dz;
	return p;
}

// ELF 0xe0870 and 0xe1250 compare the two mounting faces. Use half
// voxels so an exact one-voxel separation stays outside the valid range.
bool WallDropperInRange( const Item &dropper, const Item &splat )
{
	const Cell n = Basis(dropper.angles).z, s = Basis(splat.angles).z;
	if ( n.z ) return false;
	const int dx = 2*(splat.pos.x-dropper.pos.x) + n.x-s.x;
	const int dy = 2*(splat.pos.y-dropper.pos.y) + n.y-s.y;
	const int dz = 2*(splat.pos.z-dropper.pos.z) - s.z;
	return dz < 0 && n.x*dx+n.y*dy > 2 && n.x*dy == n.y*dx;
}

bool IsPartner( const Connection &link )
{
	return link.type == Target || link.type == CubeDropper || link.type == PaintDropper;
}

bool CanLink( const Chamber &chamber, const Catalog &catalog, const Connection &link )
{
	if ( !InRange(chamber,link.sender) || !InRange(chamber,link.receiver) || link.sender == link.receiver )
		return false;
	const Item &from = chamber.items[link.sender], &to = chamber.items[link.receiver];
	auto sender = catalog.find(from.type), receiver = catalog.find(to.type);
	if ( sender == catalog.end() || receiver == catalog.end() )
		return false;
	if ( link.type == Extent )
		return to.type == from.type + "_EXTENT" ||
		       (from.type == "ITEM_ENTRY_DOOR" && to.type == "ITEM_COOP_ENTRY_DOOR") ||
		       (from.type == "ITEM_EXIT_DOOR" && to.type == "ITEM_COOP_EXIT_DOOR");
	if ( link.type == CubeDropper )
		return from.type == "ITEM_CUBE" && to.type == "ITEM_DROPPER_CUBE";
	if ( link.type == PaintDropper )
		return from.type == "ITEM_PAINT_SPLAT" && to.type == "ITEM_DROPPER_PAINT";
	if ( link.type == Target )
		return from.type == "ITEM_CATAPULT" && to.type == "ITEM_CATAPULT_TARGET";
	return (link.type == Standard || link.type == Polarity) &&
	       sender->second.outputs.count(Standard) && receiver->second.inputs.count(link.type);
}

// The first standard input turns a device off at spawn. The last removal
// restores it. Fields only override RemoveInput (ELF 0xcd550).
void SetInputDefault( Chamber &chamber, int index, bool connected )
{
	Item &item = chamber.items[index];
	const char *value = connected ? "0" : "1";
	// Both exit variants query the live standard input count after
	// AddInput / RemoveInput (ELF 0xd81f0, 0xd8290, 0xd8330, 0xd83d0).
	if ( IsExitDoor(item) )
	{
		if ( item.Active() ) SetExitOpen(chamber,index,!connected);
		return;
	}
	// Stairs use StartDeployed (0xebdd0 / 0xebe70).
	if ( item.type == "ITEM_PANEL_STAIRS" )
	{
		item.properties["ITEM_PROPERTY_START_DEPLOYED"] = value;
		return;
	}
	// Laser, bridge and funnel (0xdbe20, 0xdd480, 0xed370).
	const char *enabled = "ITEM_PROPERTY_START_ENABLED";
	if ( item.type == "ITEM_LASER_EMITTER_CENTER" || item.type == "ITEM_LASER_EMITTER_OFFSET" ||
	     item.type == "ITEM_LIGHT_BRIDGE" || item.type == "ITEM_TBEAM" ||
	     (item.type == "ITEM_BARRIER_HAZARD" && !connected) )
		item.properties[enabled] = value;
	// Paint dropper (0xde400 / 0xde540). OnPropertyChanged mirrors
	// property 0xb on the splat (ELF 0xde820, Mach-O 0xc1810).
	if ( item.type == "ITEM_DROPPER_PAINT" )
	{
		item.properties[enabled] = value;
		for ( const Connection &link : chamber.connections )
			if ( link.type == PaintDropper && link.receiver == index && InRange(chamber,link.sender) )
				chamber.items[link.sender].properties[enabled] = value;
	}
}

void CountInputs( Chamber &chamber, int added = -1, const std::set<int> &removed = {} )
{
	std::vector<int> standard(chamber.items.size()), polarity(chamber.items.size());
	for ( const Connection &link : chamber.connections )
	{
		if ( !InRange(chamber,link.receiver) )
			continue;
		if ( link.type == Standard ) ++standard[link.receiver];
		if ( link.type == Polarity ) ++polarity[link.receiver];
	}
	for ( size_t i = 0; i < chamber.items.size(); ++i )
	{
		Item &item = chamber.items[i];
		// Track the live wire edit independently of cached P2C counts.
		// Polarity changes and unrelated edits preserve manual overrides.
		if ( int(i) == added && standard[i] == 1 ) SetInputDefault(chamber,int(i),true);
		if ( standard[i] == 0 && removed.count(int(i)) ) SetInputDefault(chamber,int(i),false);
		if ( IsAngledPanel(item) ) PanelInputsChanged(item,standard[i]);
		if ( standard[i] || item.properties.count(Count) )
			item.properties[Count] = std::to_string(standard[i]);
		if ( polarity[i] || item.properties.count(CountPolarity) )
			item.properties[CountPolarity] = std::to_string(polarity[i]);
	}
}

int Index( Cell p )
{
	return p.x + Grid::MaxSize*(p.y + Grid::MaxSize*p.z);
}

// Source stores positions on a four-part grid. Rotate around its centre,
// not the corner, so e.g. subcell (0,0,0) becomes (3,0,0) at yaw 90.
Surface Transform( Surface s, const Basis &basis )
{
	Cell relative( 2*s.pos.x - 3, 2*s.pos.y - 3, 2*s.pos.z - 3 );
	Cell p = basis.Apply(relative) + Cell(3,3,3);
	return { basis.Apply(s.normal), Cell(p.x/2,p.y/2,p.z/2) };
}

bool Intersects( const OccupiedVoxel &a, const OccupiedVoxel &b )
{
	// OccupiedVoxel::Intersects, Mach-O 0x34bb0. Either mask can
	// request a collision. Missing surface lists span the whole voxel.
	if ( !(a.type & b.against) && !(b.type & a.against) )
		return false;
	if ( a.surfaces.empty() || b.surfaces.empty() )
		return true;
	for ( const Surface &s : a.surfaces )
		for ( const Surface &t : b.surfaces )
			if ( s.normal == t.normal && s.pos == t.pos )
				return true;
	return false;
}

struct Footprint
{
	int owner;
	OccupiedVoxel voxel;
};

// Use the same item-local footprint for placement tests and antline routing.
// The caller owns scratch storage for items whose extents determine their shape.
const std::vector<OccupiedVoxel> *LocalOccupancy( const Chamber &chamber, int index,
	const Definition &def, std::vector<OccupiedVoxel> &generated )
{
	const Item &item = chamber.items[index];
	if ( item.type == "ITEM_CUBE" )
	{
		// OnPropertyChanged / RecomputeCollisionVoxels (ELF 0xd4120 /
		// 0xd5ec0). Only a loose cube reserves COLLIDE_PHYSICS.
		const uint32_t mask = DropperEnabled(item) ? 0u : 2u;
		generated = def.occupied;
		for ( OccupiedVoxel &voxel : generated )
			voxel.type = voxel.against = mask;
		return &generated;
	}
	if ( item.type == "ITEM_BARRIER_HAZARD" )
		return HazardFootprint(chamber,index,generated) ? &generated : nullptr;
	if ( item.type == "ITEM_PISTON_PLATFORM" )
		return PistonOccupancy(chamber,index,generated) ? &generated : nullptr;
	if ( item.type == "ITEM_BARRIER" )
	{
		Barrier span;
		if ( !span.Read(chamber,index) ) return nullptr;
		const auto prop = item.properties.find("ITEM_PROPERTY_BARRIER_TYPE");
		const uint32_t mask = prop != item.properties.end() && prop->second == "1" ? 64 : 32;
		const Basis basis(item.angles);
		for ( int y = -span.right; y <= span.left; ++y )
			for ( int z = 0; z <= span.height; ++z )
			{
				// RecomputeCollisionVoxels (ELF 0xc0b48) clips the
				// rectangular span against solid chamber geometry.
				if ( chamber.grid.Solid(item.pos + basis.Apply({0,y,z})) ) continue;
				OccupiedVoxel pane = {{0,y,z},mask,1,{}};
				for ( int u = 0; u < 4; ++u )
					for ( int v = 0; v < 4; ++v )
						pane.surfaces.push_back({{1,0,0},{0,u,v}});
				generated.push_back(std::move(pane));
			}
		return &generated;
	}
	if ( item.type == "ITEM_RAIL_PLATFORM" )
	{
		Rail rail;
		if ( !rail.Read(chamber,index) ) return nullptr;
		for ( int k = -rail.behind; k <= rail.ahead; ++k )
		{
			Cell offset = rail.axis ? Cell(0,k,0) : Cell(k,0,0);
			// The track clears COLLIDE_ANTLINES (ELF 0xe8b50).
			generated.push_back({offset,~4u,~4u,{}});
		}
		return &generated;
	}
	return &def.occupied;
}

bool CheckPlacement( const Chamber &chamber, const Catalog &catalog, std::vector<uint32_t> *issues = nullptr,
                     Chamber::Validation mode = Chamber::Validation::Edit )
{
	bool valid = true;
	auto mark = [&]( size_t index, ItemIssue issue ) {
		if ( issues ) (*issues)[index] |= issue;
		valid = false;
	};
	std::map<int,std::vector<Footprint>> occupied;
	const GooVolume goo(chamber);
	std::map<std::tuple<int,int,int,int>,size_t> panes;
	std::set<int> supports;
	for ( size_t i = 0; i < chamber.items.size(); ++i )
	{
		const Item &item = chamber.items[i];
		if ( item.type != "ITEM_BARRIER" || !item.Active() ) continue;
		Barrier span;
		if ( !span.Read(chamber,int(i)) ) { mark(i,InvalidPosition); continue; }
		const Cell normal = Basis(item.angles).x;
		for ( Cell p : span.Tiles(item) )
		{
			if ( chamber.grid.Solid(p) ) continue;
			const Cell center = p+p+Cell(1-normal.x,1-normal.y,1-normal.z);
			const int axis = normal.x ? 0 : normal.y ? 1 : 2;
			auto pane = panes.emplace(std::make_tuple(center.x,center.y,center.z,axis),i);
			if ( !pane.second )
			{
				mark(pane.first->second,InvalidPosition);
				mark(i,InvalidPosition);
			}
			if ( normal.z ) supports.insert(Index(normal.z > 0 ? p : p+Cell(0,0,1)));
		}
	}

	for ( size_t i = 0; i < chamber.items.size(); ++i )
	{
		const Item &item = chamber.items[i];
		auto found = catalog.find(item.type);
		if ( found == catalog.end() || !chamber.grid.Contains(item.pos) )
		{
			mark(i,InvalidPosition);
			continue;
		}
		const Definition &def = found->second;
		for ( float coordinate : item.local )
			if ( !std::isfinite(coordinate) || std::fabs(coordinate) > Grid::MaxSize )
				mark(i,InvalidPosition);
		if ( !item.Active() || def.pseudoHandle )
			continue;
		const Basis basis(item.angles);
		const Cell back = basis.Apply( Cell(0,0,-1) );
		if ( chamber.grid.Solid(item.pos) )
			mark(i,InvalidPosition);
		// Validate (ELF 0x7da30). Raised wall handles clear the surface
		// when their local height exceeds a quarter voxel.
		const bool raised = (def.movementHandle == "HANDLE_6_POSITIONS" ||
		                     def.movementHandle == "HANDLE_8_POSITIONS") &&
		                    item.local[2] > 0.25f && !goo.Contains(item.pos+Cell(0,0,1));
		const bool checkGoo = (issues || mode == Chamber::Validation::Export) &&
			item.type != "ITEM_GOO" && item.type != "ITEM_CATAPULT_TARGET" && !def.anchorOnGoo && !raised;
		// Angled panel hinges (0xbe280) and downward-facing panes
		// (0xc5c70) can touch the surface but not the liquid below it.
		const bool platform = item.type == "ITEM_PISTON_PLATFORM" || item.type == "ITEM_RAIL_PLATFORM";
		const bool downwardPane = item.type == "ITEM_BARRIER" && basis.x.z == -1;
		const bool hinge = IsAngledPanel(item);
		auto wet = [&](Cell p) {
			return goo.Contains(p) && !((hinge || downwardPane) && goo.Surface(p));
		};
		if ( checkGoo && !platform && wet(item.pos) ) mark(i,Submerged);
		const char *surface = back.z == 0 ? "WALL" : back.z > 0 ? "CEILING" : "FLOOR";
		if ( def.invalidSurface.find(surface) != std::string::npos )
			mark(i,InvalidPosition);
		if ( def.occupies && !chamber.grid.Solid(item.pos + back) )
		{
			const bool onBarrier = def.anchorOnBarriers && supports.count(Index(item.pos));
			const bool onGoo = def.anchorOnGoo && goo.Surface(item.pos + back);
			if ( back.z != -1 || (!onBarrier && !onGoo) )
				mark(i,InvalidPosition);
		}
		if ( !def.subTypeProperty.empty() )
		{
			auto it = item.properties.find(def.subTypeProperty);
			if ( it != item.properties.end() )
			{
				const std::string &value = it->second;
				if ( value.size() != 1 || value[0] < '0' || size_t(value[0]-'0') >= def.subtypes.size() )
					mark(i,InvalidPosition);
			}
		}

		std::vector<OccupiedVoxel> generated;
		const auto *volume = LocalOccupancy(chamber,int(i),def,generated);
		if ( !volume ) { mark(i,InvalidPosition); continue; }
		const int panel = IsAngledPanel(item) ? AngledPanelModel(item) : 0;
		if ( panel < 0 ) { mark(i,InvalidPosition); continue; }
		// Piston (0xe50f0) and rail (0xea000) platforms are submerged
		// only if every cell one step beyond the footprint is wet.
		const Cell probe = item.type == "ITEM_PISTON_PLATFORM" ? basis.z : Cell(0,0,1);
		bool allWet = checkGoo && platform;
		for ( const OccupiedVoxel &local : *volume )
		{
			OccupiedVoxel v = local;
			if ( panel >= 8 ) v.against &= ~uint32_t(2);
			v.pos = item.pos + basis.Apply(local.pos);
			if ( item.type == "ITEM_RAIL_PLATFORM" && !chamber.grid.Solid(v.pos + back) )
				mark(i,InvalidPosition);
			if ( allWet && !goo.Contains(v.pos + probe) ) allWet = false;
			if ( chamber.grid.Solid(v.pos) )
			{
				mark(i,InvalidPosition);
				continue;
			}
			if ( checkGoo && !platform && !hinge && item.type != "ITEM_LIGHT_BRIDGE" && wet(v.pos) )
				mark(i,Submerged);
			for ( Surface &s : v.surfaces )
				s = Transform(s,basis);
			auto &previous = occupied[Index(v.pos)];
			for ( const Footprint &other : previous )
				if ( other.owner != int(i) && Intersects(v,other.voxel) )
				{
					mark(other.owner,InvalidPosition);
					mark(i,InvalidPosition);
				}
			previous.push_back( { int(i), std::move(v) } );
		}
		if ( allWet ) mark(i,Submerged);
		// Classes that generate collision volumes procedurally can have
		// multiple handles but never two identical anchor placements.
		if ( def.occupied.empty() || item.type == "ITEM_GOO" )
			for ( size_t j = 0; j < i; ++j )
			{
				const Item &other = chamber.items[j];
				if ( item.type == other.type && item.pos == other.pos && item.angles == other.angles &&
				     std::equal(item.local,item.local+3,other.local) )
				{
					mark(j,InvalidPosition);
					mark(i,InvalidPosition);
				}
			}
	}
	for ( const Connection &link : chamber.connections )
	{
		if ( link.type != PaintDropper ) continue;
		if ( !InRange(chamber,link.sender) || !InRange(chamber,link.receiver) ) return false;
		const Item &dropper = chamber.items[link.receiver], &splat = chamber.items[link.sender];
		if ( !dropper.Active() ) continue;
		if ( Basis(dropper.angles).z.z ? !Basis(splat.angles).z.z : !WallDropperInRange(dropper,splat) )
		{
			mark(link.sender,Misaligned);
			mark(link.receiver,Misaligned);
		}
	}
	return valid;
}

// The plate and target may be moved independently. Validate their alignment
// for export without preventing the user from moving either end again.
bool CheckCatapults( const Chamber &room, std::vector<uint32_t> *issues = nullptr )
{
	bool valid = true;
	for ( const Connection &link : room.connections )
	{
		if ( link.type != Target ) continue;
		if ( !InRange(room,link.sender) || !InRange(room,link.receiver) ) return false;
		const Item &plate = room.items[link.sender], &target = room.items[link.receiver];
		const Cell n = Basis(plate.angles).z, t = Basis(target.angles).z;
		// CItemCatapult::Validate / CItemCatapultTarget::Validate (ELF 0xd3140 / 0xd3cc0).
		if ( n.z < 0 )
		{
			if ( OppositeTarget(plate,target) )
				continue;
		}
		else if ( n.z || !(n == t) ) continue;
		valid = false;
		if ( issues )
		{
			const ItemIssue issue = n.z ? Misaligned : InvalidPosition;
			(*issues)[link.sender] |= issue;
			(*issues)[link.receiver] |= issue;
		}
	}
	return valid;
}

void ApplyDefaults( Item &item, const Definition &def )
{
	item.deletable = item.deletable && def.deletable;
	item.properties.insert( def.defaults.begin(), def.defaults.end() );
}

bool AddChildren( Chamber &chamber, const Catalog &catalog, int parent )
{
	const Item item = chamber.items[parent];
	auto append = [&](const std::string &type, const char *link, Cell pos, Cell angles) {
		auto it = catalog.find(type);
		if ( it == catalog.end() )
			return false;
		Item child;
		child.type = type;
		child.pos = pos;
		child.angles = angles;
		ApplyDefaults(child,it->second);
		for ( auto &kv : child.properties )
		{
			auto value = item.properties.find(kv.first);
			if ( value != item.properties.end() )
				kv.second = value->second;
		}
		chamber.connections.push_back( { parent, int32_t(chamber.items.size()), link } );
		chamber.items.push_back( std::move(child) );
		return true;
	};

	if ( item.type == "ITEM_CUBE" || item.type == "ITEM_PAINT_SPLAT" )
	{
		// IsFullyFormed tests the partner even when the dropper is off
		// (ELF 0xd3ef0 and 0xe0b10). Keep its index and links in P2C.
		Cell p = FindSupport(chamber.grid,item.pos,1);
		bool cube = item.type == "ITEM_CUBE";
		return append( cube ? "ITEM_DROPPER_CUBE" : "ITEM_DROPPER_PAINT",
		               cube ? CubeDropper : PaintDropper, p, Cell(0,180,180) );
	}
	if ( item.type == "ITEM_CATAPULT" )
	{
		// CopyItemData (ELF 0xd2d10) starts a nonvertical target on
		// the plate's mounting face, including wall-mounted plates.
		if ( !append("ITEM_CATAPULT_TARGET",Target,item.pos,item.angles) ) return false;
		const int up = Basis(item.angles).z.z;
		SetVerticalLaunch(chamber.grid,chamber.items[parent],chamber.items.back(),
		                  up < 0 || (up > 0 && VerticalLaunch(item)));
		return true;
	}

	// ELF 0xbe3d0, 0xc7db0, 0xe43f0, 0xe7470. The anchor holds
	// three drag extents for glass, two for fields/lifts, four for rails.
	int count = ExtentCount(item.type);
	for ( int i = 0; i < count; ++i )
		if ( !append( item.type + "_EXTENT", Extent, item.pos, Cell() ) )
			return false;
	if ( IsBarrier(item) ) return Barrier().Write(chamber,parent);
	if ( item.type == "ITEM_PISTON_PLATFORM" ) return SetPistonExtents(chamber,parent);
	if ( item.type == "ITEM_RAIL_PLATFORM" ) return Rail().Write(chamber,parent);
	return true;
}

void RemoveItems( Chamber &chamber, std::set<int> removed )
{
	bool expanded = true;
	while ( expanded )
	{
		expanded = false;
		for ( const Connection &link : chamber.connections )
		{
			if ( removed.count(link.sender) && (IsPartner(link) || link.type == Extent) &&
			     InRange(chamber,link.receiver) )
				expanded |= removed.insert(link.receiver).second;
			if ( removed.count(link.receiver) && IsPartner(link) &&
			     InRange(chamber,link.sender) && chamber.items[link.sender].deletable )
				expanded |= removed.insert(link.sender).second;
		}
	}
	std::vector<int32_t> remap(chamber.items.size(),-1);
	int32_t next = 0;
	for ( size_t i = 0; i < chamber.items.size(); ++i )
	{
		if ( removed.count(int(i)) )
			continue;
		if ( size_t(next) != i )
			chamber.items[next] = std::move(chamber.items[i]);
		remap[i] = next++;
	}
	std::set<int> disconnected;
	auto discard = [&](const Connection &link) {
		if ( !InRange(chamber,link.receiver) || remap[link.receiver] < 0 ) return true;
		if ( InRange(chamber,link.sender) && remap[link.sender] >= 0 ) return false;
		if ( link.type == Standard ) disconnected.insert(remap[link.receiver]);
		return true;
	};
	chamber.connections.erase(
		std::remove_if(chamber.connections.begin(),chamber.connections.end(),discard),
		chamber.connections.end() );
	for ( Connection &link : chamber.connections )
	{
		link.sender = remap[link.sender];
		link.receiver = remap[link.receiver];
	}
	chamber.items.resize(next);
	CountInputs(chamber,-1,disconnected);
}
}

// ELF 0x683e0, Mach-O 0x21470. The grid indexes faces towards the
// supporting solid, whereas collision surfaces point back into the room.
std::vector<uint64_t> AntLineObstructions( const Chamber &chamber, const Catalog &catalog,
                                          std::vector<bool> &colliding )
{
	const Cell size = chamber.grid.Size();
	std::vector<uint64_t> masks(6 * size_t(size.x) * size.y * size.z);
	std::map<int,std::vector<Footprint>> occupied;
	std::set<std::pair<int,int>> collisions;
	auto faces = [&](Cell p) { return &masks[6 * (p.x + size.x * (p.y + size.y * p.z))]; };
	const GooVolume goo(chamber);
	if ( !goo.surfaces.empty() )
		for ( int z = 0; z < size.z; ++z )
			for ( int y = 0; y < size.y; ++y )
				for ( int x = 0; x < size.x; ++x )
					if ( goo.Contains({x,y,z}) ) std::fill_n(faces({x,y,z}),6,UINT64_MAX);
	for ( size_t index = 0; index < chamber.items.size(); ++index )
	{
		const Item &item = chamber.items[index];
		if ( !chamber.grid.Contains(item.pos) || item.type == "ITEM_GOO" ) continue;
		const auto found = catalog.find(item.type);
		if ( found == catalog.end() || found->second.pseudoHandle || !item.Active() ) continue;
		std::vector<OccupiedVoxel> generated;
		const auto *volume = LocalOccupancy(chamber,int(index),found->second,generated);
		if ( !volume ) continue;
		const Basis basis(item.angles);
		const bool raised = IsAngledPanel(item) && AngledPanelModel(item) >= 8;
		for ( const OccupiedVoxel &local : *volume )
		{
			const Cell p = item.pos + basis.Apply(local.pos);
			if ( !chamber.grid.Contains(p) ) continue;
			// IsCollidingWith (Mach-O 0x31ce0) suppresses both dots and
			// signs only for the two endpoints that actually intersect.
			auto &previous = occupied[Index(p)];
			OccupiedVoxel world = local;
			world.pos = p;
			if ( raised ) world.against &= ~uint32_t(2);
			for ( Surface &s : world.surfaces ) s = Transform(s,basis);
			for ( const Footprint &other : previous )
				if ( other.owner != int(index) && Intersects(world,other.voxel) )
					collisions.emplace(other.owner,int(index));
			previous.push_back({int(index),std::move(world)});
			const OccupiedVoxel &voxel = previous.back().voxel;
			if ( !(voxel.against & 4) ) continue;
			uint64_t *mask = faces(p);
			if ( voxel.surfaces.empty() )
			{
				std::fill_n(mask,6,UINT64_MAX);
				continue;
			}
			for ( const Surface &s : voxel.surfaces )
			{
				if ( !s.pos.Inside(Cell(),Cell(3,3,3)) ) continue;
				for ( int face = 0; face < 6; ++face )
				{
					const int axis = face % 3;
					if ( !(s.normal == Grid::Normal((face+3)%6)) || s.pos.Axis(axis) != (face < 3 ? 0 : 3) )
						continue;
					// Each occupied quarter covers 2x2 eighths. Bits use ascending
					// world axes on both sides of the room, without mirroring.
					const int u = axis == 0 ? s.pos.y : s.pos.x;
					const int v = axis == 2 ? s.pos.y : s.pos.z;
					mask[face] |= uint64_t(0x303) << (2*u + 16*v);
					break;
				}
			}
		}
	}
	colliding.assign(chamber.connections.size(),false);
	for ( size_t i = 0; i < chamber.connections.size(); ++i )
	{
		const Connection &link = chamber.connections[i];
		colliding[i] = collisions.count(std::minmax(link.sender,link.receiver)) != 0;
	}
	return masks;
}

// IsBoundIntersectingWithAnchorPoint (Mach-O 0x2e270). Procedurally
// generated tracks, panes and pistons use the base item as their anchor.
bool Item::AnchorIn( const Definition &def, Cell lo, Cell hi ) const
{
	if ( def.occupied.empty() ) return pos.Inside(lo,hi);
	const Basis basis(angles);
	for ( Cell local : def.anchors )
		if ( (pos + basis.Apply(local)).Inside(lo,hi) ) return true;
	return false;
}

const SubType *Item::Variant( const Definition &def ) const
{
	if ( def.subtypes.empty() ) return nullptr;
	auto it = properties.find(def.subTypeProperty);
	size_t n = it != properties.end() && it->second.size() == 1 ? size_t(it->second[0]-'0') : 0;
	return &def.subtypes[n < def.subtypes.size() ? n : 0];
}

bool Item::Active() const
{
	auto it = properties.find("Enabled");
	return (it == properties.end() || it->second != "0") && (!IsDropper(*this) || DropperEnabled(*this));
}

// Turn around the local attachment normal. Source Euler roll alone
// tilts an item onto another surface instead.
bool RotateOnSurface( Item &item )
{
	const Basis before(item.angles);
	for ( int pitch : { 0, -90, 90, 180 } )
		for ( int yaw : { 0, 90, 180, -90 } )
			for ( int roll : { 0, 90, 180, -90 } )
			{
				const Cell angles(pitch,yaw,roll);
				const Basis after(angles);
				if ( after.z == before.z && after.x == before.y )
				{
					item.angles = angles;
					return true;
				}
			}
	return false;
}

// CEditorItemBase::SetConfig (ELF 0x793c0, Mach-O 0x2c4e0). The offset
// lives in the instance and footprint, not LocalPos. Transmute in place
// so the wire endpoints, item properties and mounting point stay intact.
bool Chamber::SetLaserConfig( const Catalog &catalog, int index, int config )
{
	if ( !InRange(*this,index) || (config != 11 && (config < 0 || config > 27 || config % 9)) )
		return false;
	Item &item = items[index];
	auto source = catalog.find(item.type);
	if ( source == catalog.end() || source->second.movementHandle != "HANDLE_5_POSITIONS" ) return false;
	static const struct { const char *center, *offset; } lasers[] = {
		{ "ITEM_LASER_EMITTER_CENTER", "ITEM_LASER_EMITTER_OFFSET" },
		{ "ITEM_LASER_CATCHER_CENTER", "ITEM_LASER_CATCHER_OFFSET" },
		{ "ITEM_LASER_RELAY_CENTER", "ITEM_LASER_RELAY_OFFSET" }
	};
	for ( const auto &laser : lasers )
	{
		if ( item.type != laser.center && item.type != laser.offset ) continue;
		const char *type = config == 11 ? laser.center : laser.offset;
		auto target = catalog.find(type);
		if ( target == catalog.end() || target->second.movementHandle != "HANDLE_5_POSITIONS" ) return false;
		if ( item.type == type && (config == 11 || config == 0) ) return false;
		Item next = item;
		next.type = type;
		// Rotate (ELF 0x792a0) negates config * 10 around local up,
		// then calls the same axial VectorAngles as the barrier handles.
		if ( config != 11 )
		{
			static const Cell directions[] = { {1,0,0}, {0,-1,0}, {-1,0,0}, {0,1,0} };
			const Basis basis(item.angles);
			next.angles = Basis::Angles(basis.Apply(directions[config/9]),basis.z);
		}
		std::swap(item,next);
		if ( CheckPlacement(*this,catalog) ) return true;
		std::swap(item,next);
		return false;
	}
	return false;
}

bool Chamber::Place( const Catalog &catalog, Item item, int moving )
{
	auto def = catalog.find(item.type);
	if ( def == catalog.end() || !grid.Contains(item.pos) || moving < -1 )
		return false;
	ApplyDefaults(item,def->second);
	if ( IsAngledPanel(item) && !SetupAngledPanel(item,grid) ) return false;
	if ( moving == -1 )
	{
		if ( def->second.pseudoHandle || IsDropper(item) || item.type == "ITEM_CATAPULT_TARGET" ||
		     items.size() > size_t(INT32_MAX)-5 )
			return false;
		if ( !def->second.copyable )
			for ( const Item &other : items )
				if ( other.type == item.type )
					return false;
		size_t count = items.size(), links = connections.size();
		items.push_back( std::move(item) );
		if ( AddChildren(*this,catalog,int(count)) && CheckPlacement(*this,catalog) )
			return true;
		items.resize(count);
		connections.resize(links);
		return false;
	}
	if ( !InRange(*this,moving) || items[moving].type != item.type || !grid.Contains(items[moving].pos) )
		return false;
	if ( item.type == "ITEM_CATAPULT" || item.type == "ITEM_CATAPULT_TARGET" )
	{
		for ( const Connection &link : connections )
		{
			if ( link.type != Target || (link.sender != moving && link.receiver != moving) ) continue;
			if ( !InRange(*this,link.sender) || !InRange(*this,link.receiver) ) return false;
			Chamber next = *this;
			next.items[moving] = item;
			Item &plate = next.items[link.sender], &target = next.items[link.receiver];
			if ( moving == link.sender && VerticalLaunch(plate) )
				MoveCatapultTarget(grid,plate,target);
			FinishCatapultMove(grid,plate,target);
			if ( !CheckPlacement(next,catalog) ) return false;
			*this = std::move(next);
			return true;
		}
		return false;
	}
	if ( item.type == "ITEM_RAIL_PLATFORM" || item.type == "ITEM_PISTON_PLATFORM" || IsBarrier(item) )
	{
		Chamber next = *this;
		next.items[moving] = item;
		if ( item.type == "ITEM_RAIL_PLATFORM" )
		{
			Rail rail;
			if ( !rail.Read(*this,moving) || !rail.Write(next,moving) ) return false;
		}
		else if ( IsBarrier(item) )
		{
			Barrier span;
			if ( !span.Read(*this,moving) || !span.Write(next,moving) ) return false;
		}
		// OnMoved (ELF 0xe4ff0) measures both handles along the old
		// normal before projecting those distances onto the new one.
		else if ( !PistonExport(*this,moving,next.items[moving].properties) ||
		          !SetPistonExtents(next,moving) ) return false;
		if ( !CheckPlacement(next,catalog) ) return false;
		*this = std::move(next);
		return true;
	}
	// A move is one edit. If any attached item would collide, restore all
	// positions, including the dropper across the chamber (ELF 0xd5070).
	struct TransformSnapshot { Cell pos, angles; };
	std::map<int,TransformSnapshot> original;
	for ( const Connection &link : connections )
	{
		// The cube dropper passes true to PieceAcrossFrom (ELF 0xd6535,
		// 0x6e606). Paint passes false and reaches the floor under goo.
		if ( link.receiver == moving && InRange(*this,link.sender) &&
		     (link.type == CubeDropper || (link.type == PaintDropper && Basis(item.angles).z.z == -1)) )
		{
			Item &parent = items[link.sender];
			if ( link.type == CubeDropper || Basis(parent.angles).z.z == 1 )
			{
				original.emplace(link.sender,TransformSnapshot{parent.pos,parent.angles});
				if ( link.type == CubeDropper )
				{
					const GooVolume goo(*this);
					parent.pos = item.pos;
					const Cell down(0,0,-1);
					while ( !grid.Solid(parent.pos + down) && !goo.Contains(parent.pos + down) )
						--parent.pos.z;
				}
				else parent.pos = FindSupport(grid,item.pos,-1);
			}
		}
		if ( link.sender != moving || !InRange(*this,link.receiver) || moving == link.receiver )
			continue;
		Item &child = items[link.receiver];
		if ( !grid.Contains(child.pos) )
			continue;
		if ( link.type == CubeDropper || link.type == PaintDropper )
		{
			// GetPredictedDropperPosition (Mach-O 0xc78a0) keeps a wall
			// dispenser in range, otherwise looks across from the splat.
			if ( link.type == PaintDropper &&
			     (WallDropperInRange(child,item) || !Basis(item.angles).z.z) ) continue;
			original.emplace(link.receiver,TransformSnapshot{child.pos,child.angles});
			if ( link.type == PaintDropper && Basis(child.angles).z.z == 0 )
				child.angles = Cell(0,180,180);
			child.pos = FindSupport(grid,item.pos,1);
		}
		else if ( link.type == Extent && ExtentCount(item.type) > 0 )
		{
			original.emplace(link.receiver,TransformSnapshot{child.pos,child.angles});
			const Cell p = items[moving].pos;
			child.pos = child.pos + Cell(item.pos.x-p.x,item.pos.y-p.y,item.pos.z-p.z);
		}
	}
	std::swap(items[moving],item);
	if ( CheckPlacement(*this,catalog) )
		return true;
	for ( const auto &entry : original )
	{
		items[entry.first].pos = entry.second.pos;
		items[entry.first].angles = entry.second.angles;
	}
	std::swap(items[moving],item);
	return false;
}

bool Chamber::Copy( const Catalog &catalog, int index, Cell destination, const Cell *angles )
{
	if ( !InRange(*this,index) )
		return false;
	Item item = items[index];
	auto it = catalog.find(item.type);
	if ( it == catalog.end() || !it->second.copyable )
		return false;
	item.pos = destination;
	if ( angles ) item.angles = *angles;
	item.properties.erase(Count);
	item.properties.erase(CountPolarity);
	if ( IsDropper(item) )
	{
		// CubeDropper / PaintDropper::Copy (ELF 0xd6410 / 0xddf80)
		// also copies the linked cube or splat. Move the new pair using
		// the same support and collision rules as a dragged dispenser.
		if ( items.size() > size_t(INT32_MAX)-2 ) return false;
		for ( const Connection &link : connections )
		{
			if ( link.receiver != index || (link.type != CubeDropper && link.type != PaintDropper) ) continue;
			if ( !CanLink(*this,catalog,link) ) return false;
			Chamber next = *this;
			const int32_t dropper = int32_t(items.size());
			next.items.push_back(items[index]);
			next.items.push_back(items[link.sender]);
			next.connections.push_back({dropper+1,dropper,link.type});
			if ( !next.Place(catalog,std::move(item),dropper) ) return false;
			*this = std::move(next);
			return true;
		}
		return false;
	}
	if ( item.type == "ITEM_CATAPULT_TARGET" )
	{
		// CItemCatapultTarget::CopyItemData (ELF 0xd3a10) creates a
		// fresh plate on the target face and inherits only its height.
		auto def = catalog.find("ITEM_CATAPULT");
		if ( def == catalog.end() || !grid.Contains(destination) || items.size() > size_t(INT32_MAX)-2 )
			return false;
		Item plate;
		plate.type = def->first;
		plate.pos = item.pos;
		plate.angles = item.angles;
		ApplyDefaults(plate,def->second);
		for ( const Connection &link : connections )
			if ( link.type == Target && link.receiver == index )
			{
				if ( !InRange(*this,link.sender) || items[link.sender].type != plate.type ) return false;
				plate.catapultHeight = items[link.sender].catapultHeight;
				break;
			}
		SetVerticalLaunch(grid,plate,item,false);
		Chamber next = *this;
		const int32_t target = int32_t(items.size());
		next.items.push_back(std::move(item));
		next.items.push_back(std::move(plate));
		next.connections.push_back({target+1,target,Target});
		if ( !CheckPlacement(next,catalog) ) return false;
		*this = std::move(next);
		return true;
	}
	// CopyItemData (ELF 0xe4dc0) also uses the source handle positions.
	if ( item.type == "ITEM_PISTON_PLATFORM" && !PistonExport(*this,index,item.properties) ) return false;
	if ( item.type != "ITEM_RAIL_PLATFORM" && !IsBarrier(item) ) return Place(catalog,std::move(item));
	Chamber next = *this;
	if ( !next.Place(catalog,std::move(item)) ) return false;
	const int copy = int(items.size());
	if ( items[index].type == "ITEM_RAIL_PLATFORM" )
	{
		Rail rail;
		if ( !rail.Read(*this,index) || !rail.Write(next,copy) ) return false;
	}
	else
	{
		Barrier span;
		if ( !span.Read(*this,index) || !span.Write(next,copy) ) return false;
	}
	if ( !CheckPlacement(next,catalog) ) return false;
	*this = std::move(next);
	return true;
}

// A retail autosave can contain a copy on top of its source. Both have
// the same picking mesh and even the same saved connection count. Use
// the actual links so moving or deleting the copy keeps the circuit.
int Chamber::PreferUnwiredDuplicate( int hit ) const
{
	if ( !InRange(*this,hit) ) return hit;
	const Item &source = items[hit];
	auto wired = [&]( int index ) {
		for ( const Connection &link : connections )
			if ( link.UserLink(index) ) return true;
		return false;
	};
	if ( !wired(hit) ) return hit;
	for ( size_t i = items.size(); i-- > 0; )
	{
		const Item &other = items[i];
		if ( i != size_t(hit) && other.deletable && other.Active() &&
		     other.pos == source.pos && other.angles == source.angles && other.type == source.type &&
		     std::equal(source.local,source.local+3,other.local) && !wired(int(i)) )
			return int(i);
	}
	return hit;
}

bool Chamber::Remove( int index )
{
	if ( !InRange(*this,index) || !items[index].deletable )
		return false;
	RemoveItems(*this,{ index });
	return true;
}

bool Chamber::SetVolume( const Catalog &catalog, Cell lo, Cell hi, bool solid )
{
	if ( !lo.Inside(Cell(),hi) || !grid.Contains(hi) ) return false;
	// SelectionSolid (Mach-O 0x12e1b7) refuses to fill the whole chamber.
	if ( solid && lo == Cell() && hi + Cell(1,1,1) == grid.Size() )
		return false;
	Chamber next = *this;
	std::set<int> removed;
	for ( size_t i = 0; i < next.items.size(); ++i )
	{
		const Item &item = next.items[i];
		auto def = catalog.find(item.type);
		if ( def == catalog.end() )
			return false;
		if ( item.deletable && def->second.deletable && item.Active() &&
		     !def->second.pseudoHandle && item.AnchorIn(def->second,lo,hi) )
			removed.insert(int(i));
	}
	bool changed = !removed.empty();
	if ( !removed.empty() )
		RemoveItems(next,std::move(removed));
	for ( int z = lo.z; z <= hi.z; ++z )
		for ( int y = lo.y; y <= hi.y; ++y )
			for ( int x = lo.x; x <= hi.x; ++x )
			{
				Voxel &voxel = next.grid.At(Cell(x,y,z));
				if ( voxel.solid != solid )
				{
					voxel.solid = solid;
					changed = true;
				}
			}
	RefreshCatapultTargets(next);
	if ( !changed || !next.Valid(catalog,Chamber::Validation::Edit) )
		return false;
	*this = std::move(next);
	return true;
}

bool Chamber::Connect( const Catalog &catalog, int sender, int receiver, const std::string &type )
{
	Connection link = { sender, receiver, type };
	if ( !CanLink(*this,catalog,link) || !items[sender].Active() || !items[receiver].Active() )
		return false;
	for ( const Connection &existing : connections )
		if ( existing.sender == sender && existing.receiver == receiver && existing.type == type )
			return false;
	connections.push_back(link);
	CountInputs(*this,link.type == Standard ? receiver : -1);
	return true;
}

bool Chamber::Disconnect( int sender, int receiver, const std::string &type )
{
	if ( type != Standard && type != Polarity ) return false;
	for ( auto it = connections.begin(); it != connections.end(); ++it )
		if ( it->sender == sender && it->receiver == receiver && it->type == type )
		{
			const bool standard = it->type == Standard;
			connections.erase(it);
			if ( standard ) CountInputs(*this,-1,{receiver});
			else CountInputs(*this);
			return true;
		}
	return false;
}

bool Chamber::SetProperty( const Catalog &catalog, int index, const std::string &key, const std::string &value )
{
	if ( !InRange(*this,index) || key == Count || key == CountPolarity ) return false;
	auto def = catalog.find(items[index].type);
	if ( def == catalog.end() || !def->second.defaults.count(key) ) return false;
	if ( key == "ITEM_PROPERTY_DOOR_IS_COOP" )
		return (value == "0" || value == "1") && SwitchDoors(*this,catalog,value == "1");
	if ( (key == DropperSwitch || IsExitDoor(items[index])) && value != "0" && value != "1" ) return false;
	Chamber next = *this;
	// Use the measured stroke as the baseline for changing a single level.
	if ( items[index].type == "ITEM_PISTON_PLATFORM" &&
	     !PistonExport(*this,index,next.items[index].properties) ) return false;
	next.items[index].properties[key] = value;
	// CItemRailPlatform::OnPropertyChanged (ELF 0xe7c20). Turning
	// oscillation off retracts all four extents before revalidation.
	if ( key == "ITEM_PROPERTY_RAIL_OSCILLATE" && value == "0" )
	{
		auto old = items[index].properties.find(key);
		if ( old != items[index].properties.end() && old->second == "1" &&
		     !Rail().Write(next,index) ) return false;
	}
	if ( IsExitDoor(next.items[index]) ) SetExitOpen(next,index,ExitOpen(next.items[index]));
	for ( const Connection &link : connections )
	{
		if ( link.type == Target && key == "ITEM_PROPERTY_VERTICAL_ALIGNMENT" &&
		     (index == link.sender || index == link.receiver) )
		{
			if ( !InRange(next,link.sender) || !InRange(next,link.receiver) || (value != "0" && value != "1") )
				return false;
			Item &plate = next.items[link.sender];
			if ( value == "1" && !Basis(plate.angles).z.z ) return false;
			SetVerticalLaunch(grid,plate,next.items[link.receiver],value == "1");
			continue;
		}
		if ( link.type != CubeDropper && link.type != PaintDropper ) continue;
		int other = index == link.sender ? link.receiver : index == link.receiver ? link.sender : -1;
		if ( !InRange(next,other) ) continue;
		auto partner = catalog.find(next.items[other].type);
		if ( partner != catalog.end() && partner->second.defaults.count(key) )
			next.items[other].properties[key] = value;
	}
	if ( items[index].type == "ITEM_PISTON_PLATFORM" && !SetPistonExtents(next,index) ) return false;
	if ( IsAngledPanel(next.items[index]) && !UpdateAngledPanel(next.items[index].properties) ) return false;
	if ( !next.Valid(catalog,Chamber::Validation::Edit) ) return false;
	*this = std::move(next);
	return true;
}

static bool SelectionValid( const Grid &grid, const std::vector<Cell> &selection, int face )
{
	std::set<int> seen;
	for ( Cell p : selection )
		if ( !grid.Exposed(p,face) || p.Axis(face%3) != selection.front().Axis(face%3) ||
		     !seen.insert(Index(p)).second ) return false;
	return !selection.empty();
}

bool Chamber::EditPortalability( const std::vector<Cell> &selection, int face, PortalEdit edit )
{
	if ( !SelectionValid(grid,selection,face) ) return false;
	// CItemAngledPanel overrides CanSurfaceChangePortalability (ELF
	// 0xbc8a0). Leave its mounting tile unchanged.
	std::set<int> locked;
	for ( const Item &item : items )
		if ( IsAngledPanel(item) && item.Active() &&
		     Basis(item.angles).z == Grid::Normal((face+3)%6) )
			locked.insert(Index(item.pos));
	// SetSelectionPortalableToggle (Mach-O 0x12e2e0) enables the whole
	// selection only when the current portalable fraction is zero.
	bool enable = edit == PortalEdit::Enable;
	if ( edit == PortalEdit::Toggle )
		enable = std::none_of(selection.begin(),selection.end(),[&](Cell p){ return grid.Portal(p,face); });
	bool changed = false;
	for ( Cell p : selection )
	{
		if ( locked.count(Index(p)) ) continue;
		bool &white = grid.Portal(p,face);
		if ( edit != PortalEdit::Invert && white == enable ) continue;
		white = edit == PortalEdit::Invert ? !white : enable;
		changed = true;
	}
	return changed;
}

// SetSelectionVolumePortalable and Invert (Mach-O 0x27250, 0x27520).
// All six faces count, even hidden ones. Adjacent cells share a stored
// bit, so visit each plane once to avoid inverting interior bits twice.
template <typename Apply>
static void VisitVolumeFaces( Grid &grid, Cell lo, Cell hi, Apply apply )
{
	for ( int axis = 0; axis < 3; ++axis )
	{
		Cell end = hi + Grid::Normal(axis+3);
		for ( int z = lo.z; z <= end.z; ++z )
			for ( int y = lo.y; y <= end.y; ++y )
				for ( int x = lo.x; x <= end.x; ++x )
					apply(grid.At({x,y,z}).portal[axis]);
	}
}

bool Chamber::EditVolumePortalability( Cell lo, Cell hi, PortalEdit edit )
{
	if ( !lo.Inside(Cell(),hi) || !grid.Contains(hi) ) return false;
	bool enable = edit != PortalEdit::Disable;
	if ( edit == PortalEdit::Toggle )
		VisitVolumeFaces(grid,lo,hi,[&](bool bit){ if ( bit ) enable = false; });
	bool changed = false;
	VisitVolumeFaces(grid,lo,hi,[&](bool &bit){
		bool value = edit == PortalEdit::Invert ? !bit : enable;
		changed |= bit != value;
		bit = value;
	});
	return changed;
}

bool Chamber::EditFaces( const Catalog &catalog, std::vector<Cell> &selection, int face, bool expand )
{
	if ( !SelectionValid(grid,selection,face) ) return false;
	Chamber next = *this;
	const Cell outward = Grid::Normal(face);
	const Cell delta = expand ? outward : Grid::Normal((face+3)%6);
	Cell shift;
	// Resize once for the whole plane. Negative faces shift the old
	// boundary bits and item positions by one cell in the opposite direction.
	if ( expand && !grid.Contains(selection.front()+outward) )
	{
		const Cell size = grid.Size();
		if ( !next.grid.Resize(size+Grid::Normal(face%3+3)) ) return false;
		if ( face < 3 )
		{
			shift = Grid::Normal(face+3);
			for ( int z = 0; z <= size.z; ++z )
				for ( int y = 0; y <= size.y; ++y )
					for ( int x = 0; x <= size.x; ++x )
					{
						Cell src(x,y,z);
						next.grid.At(src+shift) = grid.At(src);
						if ( !src.Axis(face) ) next.grid.At(src).solid = true;
					}
		}
	}
	std::set<int> moved;
	for ( Cell p : selection )
	{
		const Cell dest = p+shift+delta;
		if ( !expand && grid.Solid(dest) ) return false;
		next.grid.At(expand ? dest : p+shift).solid = !expand;
		next.grid.Portal(dest,face) = grid.Portal(p,face);
		moved.insert(Index(p));
	}
	// Move anchors with their mounting face. Validate the entire edit at
	// the end so adjacent items do not collide with intermediate states.
	std::set<int> anchors;
	for ( size_t i = 0; i < next.items.size(); ++i )
	{
		Item &item = next.items[i];
		const auto def = catalog.find(item.type);
		if ( def == catalog.end() || !grid.Contains(item.pos) ) return false;
		if ( item.Active() && !def->second.pseudoHandle && moved.count(Index(item.pos)) &&
		     Basis(item.angles).Apply({0,0,-1}) == outward )
		{
			item.pos = item.pos+delta;
			anchors.insert(int(i));
		}
		item.pos = item.pos+shift;
	}
	for ( const Connection &link : next.connections )
		if ( link.type == Extent && anchors.count(link.sender) && InRange(next,link.receiver) &&
		     ExtentCount(next.items[link.sender].type) )
			next.items[link.receiver].pos = next.items[link.receiver].pos+delta;
	// Follow an edited ceiling before validating the pair. A sideways
	// paint dispenser has an independent trajectory and stays on its wall.
	for ( const Connection &link : next.connections )
	{
		if ( link.type != CubeDropper && link.type != PaintDropper ) continue;
		if ( !InRange(next,link.sender) || !InRange(next,link.receiver) ) return false;
		Item &dropper = next.items[link.receiver];
		const Item &parent = next.items[link.sender];
		if ( Basis(dropper.angles).z.z == -1 && Basis(parent.angles).z.z == 1 &&
		     dropper.pos.x == parent.pos.x && dropper.pos.y == parent.pos.y )
			dropper.pos = FindSupport(next.grid,parent.pos,1);
	}
	RefreshCatapultTargets(next);
	if ( !next.Valid(catalog,Chamber::Validation::Edit) ) return false;
	*this = std::move(next);
	for ( Cell &p : selection ) p = p+shift+delta;
	return true;
}

std::vector<uint32_t> Chamber::ItemIssues( const Catalog &catalog ) const
{
	std::vector<uint32_t> issues(items.size());
	CheckPlacement(*this,catalog,&issues);
	CheckCatapults(*this,&issues);

	// CheckValidStartingState (Mach-O 0x31520 and cube dropper override 0xb56a0).
	std::vector<size_t> inputs(items.size());
	std::vector<bool> wired(items.size());
	for ( const Connection &link : connections )
	{
		if ( !InRange(*this,link.receiver) ) continue;
		++inputs[link.receiver];
		if ( link.type == Standard ) wired[link.receiver] = true;
	}
	for ( size_t i = 0; i < items.size(); ++i )
	{
		const Item &item = items[i];
		if ( !item.Active() || wired[i] ) continue;
		auto equals = [&]( const char *key, const char *value ) {
			auto property = item.properties.find(key);
			return property != item.properties.end() && property->second == value;
		};
		// CItemRailPlatform::Validate (ELF 0xea000) checks Oscillate
		// and StartActive independently of the generic starting state.
		if ( item.type == "ITEM_RAIL_PLATFORM" &&
		     (equals("ITEM_PROPERTY_RAIL_OSCILLATE","0") || equals("ITEM_PROPERTY_RAIL_START_ACTIVE","0")) )
			issues[i] |= NoConnections;
		if ( item.type == "ITEM_DROPPER_CUBE" )
		{
			if ( !equals("ITEM_PROPERTY_AUTO_RESPAWN_CUBE","1") || !equals("ITEM_PROPERTY_AUTO_DROP_CUBE","1") )
				issues[i] |= NoConnections;
			continue;
		}
		auto def = catalog.find(item.type);
		if ( def == catalog.end() || inputs[i] == 8 || inputs[i] == def->second.points.size() ) continue;
		auto channel = def->second.inputs.find(Standard);
		if ( channel == def->second.inputs.end() ) continue;
		auto activate = channel->second.find("Activate");
		if ( activate == channel->second.end() || activate->second.empty() ) continue;
		if ( equals("ITEM_PROPERTY_START_ENABLED","0") || equals("ITEM_PROPERTY_START_DEPLOYED","0") ||
		     equals("ITEM_PROPERTY_START_OPEN","0") )
			issues[i] |= NoConnections;
	}
	return issues;
}

bool Chamber::Valid( const Catalog &catalog, Validation mode ) const
{
	if ( !CheckPlacement(*this,catalog,nullptr,mode) || !CheckCatapults(*this) )
		return false;
	int entrances = 0, exits = 0, observations = 0;
	bool pairedDoors = false;
	for ( const Item &item : items )
	{
		if ( item.type == "ITEM_COOP_ENTRY_DOOR" || item.type == "ITEM_COOP_EXIT_DOOR" ) pairedDoors = true;
		if ( !item.Active() )
			continue;
		if ( item.type == "ITEM_ENTRY_DOOR" || item.type == "ITEM_COOP_ENTRY_DOOR" ) ++entrances;
		if ( item.type == "ITEM_EXIT_DOOR" || item.type == "ITEM_COOP_EXIT_DOOR" ) ++exits;
		if ( item.type == "ITEM_OBSERVATION_ROOM" ) ++observations;
	}
	if ( entrances != 1 || exits != 1 || observations != 1 )
		return false;
	std::set<std::tuple<int,int,std::string>> seen;
	std::vector<int> children(items.size()), parents(items.size());
	for ( const Connection &link : connections )
	{
		if ( !CanLink(*this,catalog,link) || !seen.emplace(link.sender,link.receiver,link.type).second )
			return false;
		if ( IsPartner(link) || link.type == Extent )
		{
			++children[link.sender];
			if ( ++parents[link.receiver] > 1 )
				return false;
		}
	}
	for ( size_t i = 0; i < items.size(); ++i )
	{
		const Item &item = items[i];
		int required = ExtentCount(item.type);
		// IsFullyFormed (ELF 0xd7760) checks the partner pointer on
		// both ends. Legacy solo chambers have no alternate doors.
		if ( pairedDoors )
		{
			if ( (item.type == "ITEM_ENTRY_DOOR" || item.type == "ITEM_EXIT_DOOR") && children[i] != 1 )
				return false;
			if ( (item.type == "ITEM_COOP_ENTRY_DOOR" || item.type == "ITEM_COOP_EXIT_DOOR") && parents[i] != 1 )
				return false;
		}
		if ( required && children[i] != required )
			return false;
		if ( (item.type == "ITEM_CATAPULT" || item.type == "ITEM_CUBE" || item.type == "ITEM_PAINT_SPLAT")
		     && children[i] != 1 )
			return false;
		if ( (catalog.at(item.type).pseudoHandle || item.type == "ITEM_CATAPULT_TARGET" ||
		      item.type == "ITEM_DROPPER_CUBE" || item.type == "ITEM_DROPPER_PAINT") && parents[i] != 1 )
			return false;
	}
	return true;
}

void MapBudget::Calculate( int64_t entities, int64_t brushes, int64_t sides, int64_t overlays )
{
	// CEditorUIBudgetBar::FrameUpdate (ELF 0xa4c70, Mach-O 0x609a0).
	fractions[0] = entities/1750.0f;
	fractions[1] = brushes/8192.0f;
	fractions[2] = sides/65536.0f;
	fractions[3] = overlays/512.0f;
	peak = *std::max_element(fractions,fractions+4);
	mean = ((fractions[0]+fractions[1])+(fractions[2]+fractions[3]))*0.25f;
	progress = peak > 1.0f ? peak : peak*peak + (1.0f-peak)*mean;
}

MapBudget Chamber::MeasureBudget( const Catalog &catalog ) const
{
	int64_t entities = 0, brushes = 0, sides = 0, overlays = 0;
	// Use precisely the same geometry, variant and helper instance selection
	// as export. An incomplete chamber reports validation errors separately.
	MapBudget usage;
	if ( CountVMF(*this,catalog,Cooperative(),entities,brushes,sides,overlays) )
		usage.Calculate(entities,brushes,sides,overlays);
	else
		usage.progress = 0;
	return usage;
}

bool Chamber::OverLimits( const Catalog &catalog ) const
{
	return Budget(catalog) > 1.0f;
}
}
