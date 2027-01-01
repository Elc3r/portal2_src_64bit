#include "itempistonplatform.h"
#include <utility>

namespace peti
{
namespace
{
const char Bottom[] = "ITEM_PROPERTY_PISTON_LIFT_BOTTOM_LEVEL";
const char Top[] = "ITEM_PROPERTY_PISTON_LIFT_TOP_LEVEL";
const char StartUp[] = "ITEM_PROPERTY_PISTON_LIFT_START_UP";
const char AutoTrigger[] = "ITEM_PROPERTY_PISTON_ALLOW_AUTO_TRIGGER";

struct Stroke
{
	int handles[2];
	int start, end;

	bool Descends() const { return start > end; }
	int Low() const { return Descends() ? end : start; }
	int High() const { return Descends() ? start : end+1; }
};

int Digit( const Fields &fields, const char *key, int fallback )
{
	auto it = fields.find(key);
	if ( it == fields.end() ) return fallback;
	const std::string &v = it->second;
	return v.size() == 1 && v[0] >= '0' && v[0] <= '9' ? v[0]-'0' : -1;
}

Cell AtLevel( const Item &base, int level )
{
	return base.pos + Basis(base.angles).Apply({0,0,level});
}

// CItemPistonPlatform::AddOutput, CItemPistonPlatformExtent::SaveExtraData
// (ELF 0xe4ee0, 0xe7010). New handles have no flag until first placed.
bool FindHandles( const Chamber &chamber, int index, Stroke &stroke )
{
	if ( size_t(index) >= chamber.items.size() || chamber.items[index].type != "ITEM_PISTON_PLATFORM" ||
	     !chamber.grid.Contains(chamber.items[index].pos) )
		return false;
	int count = 0;
	for ( const Connection &link : chamber.connections )
	{
		if ( link.sender != index || link.type != "CONNECTION_BARRIER_ANCHOR_TO_EXTENT" ) continue;
		if ( count == 2 || size_t(link.receiver) >= chamber.items.size() ||
		     chamber.items[link.receiver].type != "ITEM_PISTON_PLATFORM_EXTENT" ) return false;
		stroke.handles[count++] = link.receiver;
	}
	if ( count != 2 || stroke.handles[0] == stroke.handles[1] ) return false;
	int first = Digit(chamber.items[stroke.handles[0]].properties,"EndHandle",0);
	int second = Digit(chamber.items[stroke.handles[1]].properties,"EndHandle",1);
	if ( first == 1 && second == 0 ) std::swap(stroke.handles[0],stroke.handles[1]);
	else if ( first != 0 || second != 1 ) return false;
	return true;
}

// The destination handle occupies the cell *below* its target plane
// when ascending. The downward stroke ends at the near side of its cell.
// GetMinAndMaxHeight 0xe4760, IsEndBelowStart 0xe38f0, limit test 0xe6ad0.
bool ClearStroke( const Grid &grid, const Item &base, const Stroke &stroke )
{
	if ( stroke.Low() < 0 || stroke.High() > 4 ) return false;
	for ( int i = 0; i <= stroke.High(); ++i )
		if ( grid.Solid(AtLevel(base,i)) ) return false;
	return true;
}

bool ReadStroke( const Chamber &chamber, int index, Stroke &stroke )
{
	if ( !FindHandles(chamber,index,stroke) ) return false;
	const Item &base = chamber.items[index];
	auto distance = [&](int handle) {
		const Cell p = chamber.items[handle].pos;
		for ( int i = 0; i <= 4; ++i )
			if ( AtLevel(base,i) == p ) return i;
		return -1;
	};
	stroke.start = distance(stroke.handles[0]);
	stroke.end = distance(stroke.handles[1]);
	return ClearStroke(chamber.grid,base,stroke);
}

void SetLevels( Fields &values, const Item &base, const Stroke &stroke )
{
	// OnPreExport, ELF 0xe4860. Only a floor-mounted lift auto-triggers.
	values[Bottom] = std::to_string(stroke.Low());
	values[Top] = std::to_string(stroke.High());
	values[StartUp] = stroke.Descends() ? "1" : "0";
	values[AutoTrigger] = Basis(base.angles).z == Cell(0,0,1) ? "1" : "0";
}
}

bool SetPistonExtents( Chamber &chamber, int index )
{
	Stroke stroke;
	if ( !FindHandles(chamber,index,stroke) ) return false;
	Item &base = chamber.items[index];
	int low = Digit(base.properties,Bottom,0);
	int high = Digit(base.properties,Top,1);
	int up = Digit(base.properties,StartUp,0);
	if ( low < 0 || low >= high || high > 4 || up < 0 || up > 1 ) return false;
	stroke.start = up ? high : low;
	stroke.end = up ? low : high-1;
	if ( !ClearStroke(chamber.grid,base,stroke) ) return false;
	for ( int i = 0; i < 2; ++i )
	{
		Item &handle = chamber.items[stroke.handles[i]];
		handle.pos = AtLevel(base,i ? stroke.end : stroke.start);
		handle.angles = base.angles;
		handle.properties["EndHandle"] = i ? "1" : "0";
	}
	SetLevels(base.properties,base,stroke);
	return true;
}

bool PistonExport( const Chamber &chamber, int index, Fields &values )
{
	Stroke stroke;
	if ( !ReadStroke(chamber,index,stroke) ) return false;
	SetLevels(values,chamber.items[index],stroke);
	return true;
}

bool PistonGrips( const Chamber &chamber, int index, std::vector<PistonGrip> &grips )
{
	grips.clear();
	Stroke stroke;
	if ( !ReadStroke(chamber,index,stroke) || !chamber.items[index].Active() ) return false;
	// RenderModel (ELF 0xe65b0, Mach-O 0xcf560) offsets the sphere
	// and arrow from their voxel centers by -0.2 and +/-0.75 cells.
	const bool down = stroke.Descends();
	grips.push_back({false,stroke.start+0.3f,down});
	grips.push_back({true,stroke.end+(down ? -0.25f : 1.25f),down});
	return true;
}

bool DragPistonGrip( Chamber &chamber, const Catalog &catalog, int index, bool end, int delta )
{
	Stroke stroke;
	if ( !delta || !ReadStroke(chamber,index,stroke) || !chamber.items[index].Active() ) return false;
	const Item &base = chamber.items[index];
	// SetValidPos (ELF 0xe6ba0, Mach-O 0xcf180) walks from the base
	// to the requested cell. The arrow needs one more cell of clearance.
	// The handles may cross, reversing the travel without swapping IDs.
	int &level = end ? stroke.end : stroke.start;
	const int initial = level;
	const int limit = end ? 3 : 4;
	while ( delta > 0 && level < limit )
	{
		if ( chamber.grid.Solid(AtLevel(base,level+(end ? 2 : 1))) ) break;
		++level;
		--delta;
	}
	if ( delta < 0 ) level = delta < -level ? 0 : level+delta;
	if ( initial == level ) return false;

	Chamber next = chamber;
	SetLevels(next.items[index].properties,base,stroke);
	if ( !SetPistonExtents(next,index) || !next.Valid(catalog,Chamber::Validation::Edit) ) return false;
	chamber = std::move(next);
	return true;
}

bool PistonOccupancy( const Chamber &chamber, int index, std::vector<OccupiedVoxel> &local )
{
	Stroke stroke;
	if ( !ReadStroke(chamber,index,stroke) ) return false;
	// RecomputeCollisionVoxels 0xe4a20. The fixed shaft also collides
	// with physics objects. Antlines are blocked only on the mounting face.
	const uint32_t solid = 1, physics = 2, antlines = 4, glass = 32, grating = 64;
	const uint32_t mask = solid | glass | grating;
	local.clear();
	local.push_back({Cell(),solid,mask,{}});
	OccupiedVoxel face = {Cell(),0,antlines,{}};
	for ( int x = 0; x < 4; ++x )
		for ( int y = 0; y < 4; ++y )
			face.surfaces.push_back({{0,0,1},{x,y,0}});
	local.push_back(std::move(face));
	for ( int i = 0; i < stroke.High(); ++i )
		local.push_back({{0,0,i},solid,i < stroke.Low() ? mask | physics : mask,{}});
	return true;
}

bool PistonModels( const Chamber &chamber, int index, std::vector<PistonModel> &models )
{
	Stroke stroke;
	if ( !ReadStroke(chamber,index,stroke) ) return false;
	// RenderOpaque 0xe5240. The overlapping sections use separate
	// meshes. The top and its tube sit 0.22 cells below a raised handle.
	models.clear();
	models.push_back({0,0});
	const float platform = stroke.start ? stroke.start-0.22f : 0.0f;
	if ( stroke.start > 1 ) models.push_back({6,platform});
	models.push_back({4,platform});
	for ( int i = 0; i < stroke.start && i < 3; ++i )
	{
		float offset = i+1.3f - i*0.05f;
		if ( i == stroke.start-1 ) offset -= i*0.25f;
		models.push_back({i+1,offset});
	}
	models.push_back({5,float(stroke.Descends() ? stroke.Low() : stroke.High())});
	return true;
}
}
