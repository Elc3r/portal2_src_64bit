#include "itemcatapult.h"
#include "tier1/strtools.h"
#include <algorithm>
#include <cmath>

namespace peti
{
namespace
{
const char Vertical[] = "ITEM_PROPERTY_VERTICAL_ALIGNMENT";

// Twice the center of the mounting face in voxel coordinates.
Cell FaceCenter( const Item &item )
{
	const Cell n = Basis(item.angles).z;
	return item.pos + item.pos + Cell(1-n.x,1-n.y,1-n.z);
}

float MinApex( float dz )
{
	return dz == 0 ? 0.5f : std::max(0.0f,dz);
}

// AdjustCatapultWithHeight (ELF 0xcfd70) clamps the stored height first.
// For a ceiling launch the speed argument is relative to the other face.
void AdjustSpeed( Item &plate, const Item &target )
{
	const Cell a = FaceCenter(plate), b = FaceCenter(target);
	if ( a == b ) return;
	const float dz = (b.z-a.z)*0.5f;
	const bool vertical = VerticalLaunch(plate);
	const float offset = vertical && Basis(plate.angles).z.z != 1 ? -dz : 0.0f;
	plate.catapultHeight = std::max(plate.catapultHeight,vertical ? offset : MinApex(dz));
	float speed = CatapultSpeed(plate,target,plate.catapultHeight-offset,LaunchBody::Physics);
	char value[48];
	V_snprintf(value,sizeof(value),"%g",speed);
	plate.properties["ITEM_PROPERTY_CATAPULT_SPEED"] = value;
}
}

// GetCatapultSpeed (ELF 0xcfa30, Mach-O 0xaa4d0). Players land 32 map
// units below the target plane. The trigger takes distance divided by
// flight time and applies gravity separately.
float CatapultSpeed( const Item &plate, const Item &target, float height, LaunchBody body )
{
	const Cell a = FaceCenter(plate), b = FaceCenter(target);
	const bool player = body == LaunchBody::Player;
	const float dz = (b.z-a.z)*0.5f - (player ? 0.25f : 0.0f);
	if ( VerticalLaunch(plate) )
	{
		if ( Basis(plate.angles).z.z != 1 ) height += dz;
		return 600.0f * std::sqrt(std::max(0.0f,height)*128.0f/(player ? 600.0f : 300.0f));
	}
	height = std::max(height,MinApex(dz));
	const float dx = (b.x-a.x)*0.5f, dy = (b.y-a.y)*0.5f;
	const float up = std::sqrt(height*128.0f/300.0f);
	const float down = std::sqrt((height-dz)*128.0f/300.0f);
	return std::sqrt(dx*dx+dy*dy+dz*dz)*128.0f/(up+down);
}

// ComputeCatapultApexHeightFromHandle (ELF 0xd0690, Mach-O 0xaab40).
// The grip is at half flight time, which differs from the apex whenever
// the two surfaces have different heights. Z is relative to the launch.
bool AdjustCatapultHeight( Item &plate, const Item &target, float midpointZ )
{
	if ( !std::isfinite(midpointZ) ) return false;
	const Cell start = FaceCenter(plate), end = FaceCenter(target);
	if ( start == end ) return false;
	float height;
	if ( VerticalLaunch(plate) )
		height = midpointZ*Basis(plate.angles).z.z;
	else
	{
		// Fit z(u) = a*u²+b*u at u = 0, 0.5 and 1. Restrict its
		// maximum to the part of the curve between the two items.
		const float dz = (end.z-start.z)*0.5f;
		const float a = 2*dz - 4*midpointZ, b = 4*midpointZ - dz;
		height = std::max(0.0f,dz);
		if ( a < 0 && b > 0 && b < -2*a )
			height = -b*b/(4*a);
	}
	if ( !std::isfinite(height) ) return false;
	plate.catapultHeight = height;
	AdjustSpeed(plate,target);
	return true;
}

bool VerticalLaunch( const Item &plate )
{
	auto property = plate.properties.find(Vertical);
	return property != plate.properties.end() && property->second == "1";
}

bool OppositeTarget( const Item &plate, const Item &target )
{
	const Cell n = Basis(plate.angles).z;
	return n.z && Basis(target.angles).z.z == -n.z && plate.pos.x == target.pos.x &&
	       plate.pos.y == target.pos.y && (target.pos.z-plate.pos.z)*n.z >= 0;
}

// MoveTarget (Mach-O 0xa97a0) ends at the first opposing surface.
void MoveCatapultTarget( const Grid &grid, const Item &plate, Item &target )
{
	const Cell n = Basis(plate.angles).z;
	if ( !n.z ) return;
	target.pos = plate.pos;
	while ( !grid.Solid(target.pos+n) ) target.pos = target.pos+n;
	target.angles = n.z > 0 ? Cell(0,180,180) : Cell();
}

void SetVerticalLaunch( const Grid &grid, Item &plate, Item &target, bool vertical )
{
	plate.properties[Vertical] = target.properties[Vertical] = vertical ? "1" : "0";
	if ( vertical ) MoveCatapultTarget(grid,plate,target);
	AdjustSpeed(plate,target);
}

// OnMoveEnd (ELF 0xd32b0 and 0xd3af0). Dropping the target back on
// the plate selects the opposing surface, as does a direct vertical hit.
void FinishCatapultMove( const Grid &grid, Item &plate, Item &target )
{
	const Cell n = Basis(plate.angles).z;
	const bool same = plate.pos == target.pos && n == Basis(target.angles).z;
	SetVerticalLaunch(grid,plate,target,n.z && (same || OppositeTarget(plate,target)));
}

void RefreshCatapultTargets( Chamber &room )
{
	for ( const Connection &link : room.connections )
	{
		if ( link.type != "CONNECTION_CATAPULT_TARGET" || size_t(link.sender) >= room.items.size() ||
		     size_t(link.receiver) >= room.items.size() ) continue;
		Item &plate = room.items[link.sender];
		if ( VerticalLaunch(plate) )
			MoveCatapultTarget(room.grid,plate,room.items[link.receiver]);
	}
}
}
