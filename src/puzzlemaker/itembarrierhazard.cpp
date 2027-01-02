#include "itembarrierhazard.h"
#include "itembarrieranchor.h"
#include "tier1/strtools.h"
#include <utility>

namespace peti
{
int HazardType( const Fields &properties )
{
	// LoadExtraData and OnPropertyChanged (ELF 0xcd800, 0xc7420) use
	// V_atoi on property 5 without rewriting the saved property string.
	auto it = properties.find("ITEM_PROPERTY_BARRIER_HAZARD_TYPE");
	return it == properties.end() ? 0 : V_atoi(it->second.c_str());
}

bool HazardLines( const Chamber &room, int index, std::vector<HazardLine> &lines )
{
	// GetAllExtents (ELF 0xcb1d0), GetExtentsInLine (0xc9450) and
	// GetPosInAdjacentLine (Mach-O 0x10fe70). Walk across the field
	// through connected air so a solid step can shorten the next row.
	Barrier span;
	if ( !span.Read(room,index) || room.items[index].type != "ITEM_BARRIER_HAZARD" ) return false;
	const Item &item = room.items[index];
	const Basis b(item.angles);
	auto solid = [&](int y, int z) { return room.grid.Solid(item.pos+b.Apply({0,y,z})); };
	if ( solid(0,0) || !solid(0,-1) ) return false;
	lines.resize(span.right+span.left+1);
	HazardLine &anchor = lines[span.right];
	anchor = {0,0,0};
	while ( !solid(0,anchor.last+1) ) ++anchor.last;
	for ( int dir : {-1,1} )
	{
		int seed = 0;
		for ( int y = dir; y >= -span.right && y <= span.left; y += dir )
		{
			const HazardLine &prev = lines[span.right+y-dir];
			if ( solid(y,seed) )
			{
				int d = 1;
				for ( ; d < prev.Length(); ++d )
				{
					if ( seed+d <= prev.last && !solid(y,seed+d) ) { seed += d; break; }
					if ( seed-d >= prev.first && !solid(y,seed-d) ) { seed -= d; break; }
				}
				if ( d == prev.Length() ) return false;
			}
			HazardLine &line = lines[span.right+y];
			line = {y,seed,seed};
			while ( !solid(y,line.first-1) ) --line.first;
			while ( !solid(y,line.last+1) ) ++line.last;
		}
	}
	return true;
}

bool HazardFootprint( const Chamber &room, int index, std::vector<OccupiedVoxel> &volume )
{
	std::vector<HazardLine> lines;
	if ( !HazardLines(room,index,lines) ) return false;
	// RecomputeCollisionVoxels (ELF 0xcc990, Mach-O 0x9efa0).
	// A solid emitter occupies the middle half of each mounting face.
	// The field between them collides with solids and glass (0x21).
	for ( const HazardLine &line : lines )
		for ( int z = line.first; z <= line.last; ++z )
		{
			const Cell p(0,line.y,z);
			OccupiedVoxel field = {p,8,0x21,{}};
			for ( int face = 0; face < 6; ++face )
			{
				Cell n = Grid::Normal(face);
				if ( n.x ) continue;
				bool mount = (n.z == 1 && z == line.first) || (n.z == -1 && z == line.last);
				OccupiedVoxel emitter = {p,1,UINT32_MAX,{}};
				for ( int x = 1; x <= 2; ++x )
					for ( int i = 0; i < 4; ++i )
					{
						int edge = face < 3 ? 3 : 0;
						Surface s = {n,n.y ? Cell(x,edge,i) : Cell(x,i,edge)};
						if ( mount ) emitter.surfaces.push_back(s);
						else field.surfaces.push_back(s);
					}
				if ( mount ) volume.push_back(std::move(emitter));
			}
			volume.push_back(std::move(field));
		}
	return true;
}
}
