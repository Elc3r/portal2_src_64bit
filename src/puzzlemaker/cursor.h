#pragma once

#include "datamodel.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace peti
{
// CQP2EditorViewport camera azimuth vs local Viewport yaw.
// Camera_t::Update (Mach-O 0x125450) applies Rx(pitch) * Ry(azimuth) * Rx(-90),
// yielding forward = (sin(a)cos(p), cos(a)cos(p), -sin(p)) and right = (cos(a), -sin(a), 0).
// Local AngleVectors(QAngle(pitch, yaw, 0)) gives identical axes when azimuth = 90 - yaw.
inline float OriginalAzimuth( float viewportYaw )
{
	float angle = std::fmod( 90.0f - viewportYaw, 360.0f );
	if ( angle < 0.0f ) angle += 360.0f;
	if ( angle >= 360.0f ) angle -= 360.0f;
	return angle;
}

// Actions 22-27 direction tables from CQP2EditorViewport::NudgeCaratLeft/Right/Top/Bottom
// and NudgeCursorIn/Out (Mach-O 0x12e4e0..0x12f25c, ELF 0x127b40..0x1287f5).
// Both binaries initialize the diagonal flag [this+0x3ac] and pitch-aware mode
// [this+0x3ad] to true in the viewport constructor (Mach-O 0x11468d/0x114694, ELF 0x12c450).
inline Cell OppositeDelta( Cell delta )
{
	return { -delta.x, -delta.y, -delta.z };
}

inline Cell NudgeLeftDelta( float yaw )
{
	if ( yaw > 40 && yaw < 50 ) return { -1, 1, 0 };
	if ( yaw > 130 && yaw < 140 ) return { 1, 1, 0 };
	if ( yaw > 220 && yaw < 230 ) return { 1, -1, 0 };
	if ( yaw > 310 && yaw < 320 ) return { -1, -1, 0 };
	if ( yaw < 45 || yaw > 315 ) return { -1, 0, 0 };
	if ( yaw < 135 ) return { 0, 1, 0 };
	if ( yaw < 225 ) return { 1, 0, 0 };
	return { 0, -1, 0 };
}

inline Cell NudgeRightDelta( float yaw )
{
	return OppositeDelta( NudgeLeftDelta(yaw) );
}

inline Cell NudgeTopDelta( float yaw, float pitch )
{
	if ( pitch >= -45 && pitch <= 45 ) return { 0, 0, 1 };
	Cell left = NudgeLeftDelta(yaw);
	// The negative-pitch path shares the cardinal fallback. The first
	// two diagonal bands both point southwest (ELF 0x127fa0, Mach-O 0x12e822).
	if ( pitch < -45 && left.x && left.y )
	{
		if ( yaw < 140 ) return { -1, -1, 0 };
		return { 1, ( yaw < 230 ) ? 1 : -1, 0 };
	}
	return { left.y, -left.x, 0 };
}

inline Cell NudgeBottomDelta( float yaw, float pitch )
{
	return OppositeDelta( NudgeTopDelta(yaw,pitch) );
}

inline Cell NudgeInDelta( float yaw, float pitch )
{
	if ( pitch > 45.0f ) return { 0, 0, -1 };
	if ( pitch < -45.0f ) return { 0, 0, 1 };
	if ( yaw > 315.0f || yaw < 45.0f ) return { 0, 1, 0 };
	if ( yaw == 45.0f ) return { 1, 1, 0 };
	if ( yaw > 45.0f && yaw < 135.0f ) return { 1, 0, 0 };
	if ( yaw == 135.0f ) return { 1, -1, 0 };
	if ( yaw > 135.0f && yaw < 225.0f ) return { 0, -1, 0 };
	if ( yaw == 225.0f ) return { -1, -1, 0 };
	if ( yaw > 225.0f && yaw < 315.0f ) return { -1, 0, 0 };
	if ( yaw == 315.0f ) return { -1, 1, 0 };
	return { 0, 0, 0 };
}

inline Cell NudgeOutDelta( float yaw, float pitch )
{
	return OppositeDelta( NudgeInDelta(yaw,pitch) );
}

// 3D selection cursor (CCarat subset, Mach-O 0xe0a0, 0x12fb40, 0x12fd60;
// ELF 0x127900, 0x11b5a0). Tracks start/current voxel bounds and face
// orientation, projecting to exposed planar surface cells for editing.
struct SelectionCursor
{
	Cell start, current;
	int face = -1;

	bool Valid() const { return face >= 0 && face < 6; }

	void Clear()
	{
		start = current = Cell();
		face = -1;
	}

	void Set( Cell from, Cell to, int side )
	{
		if ( side < 0 || side >= 6 ) { Clear(); return; }
		start = from;
		current = to;
		face = side;
	}

	void Shift( Cell delta )
	{
		if ( !Valid() ) return;
		start = start + delta;
		current = current + delta;
	}

	// CCarat::RecomputeCaratBounds (Mach-O 0xe0c9..0xe1ab): a same-face carat
	// is a surface selection iff start and current lie on the same face plane.
	bool IsSurfaceSelection() const
	{
		return Valid() && start.Axis( face % 3 ) == current.Axis( face % 3 );
	}

	static bool InBounds( Cell p, Cell size )
	{
		return p.x >= 0 && p.y >= 0 && p.z >= 0 && p.x < size.x && p.y < size.y && p.z < size.z;
	}

	static Cell Clamp( Cell p, Cell size )
	{
		return {
			std::max( 0, std::min( size.x - 1, p.x ) ),
			std::max( 0, std::min( size.y - 1, p.y ) ),
			std::max( 0, std::min( size.z - 1, p.z ) )
		};
	}

	// CQP2EditorViewport::NudgeCarat (Mach-O 0x12fb40, ELF 0x127900).
	bool Nudge( Cell delta, Cell size, bool shift, bool alt )
	{
		if ( !Valid() || size.x <= 0 || size.y <= 0 || size.z <= 0 ) return false;
		Cell nextCurrent = current + delta;
		Cell nextStart = start + delta;
		if ( shift && alt )
		{
			if ( !InBounds( nextCurrent, size ) || !InBounds( nextStart, size ) ) return false;
			start = nextStart;
			current = nextCurrent;
			return true;
		}
		nextCurrent = Clamp( nextCurrent, size );
		nextStart = Clamp( nextStart, size );
		if ( shift ) current = nextCurrent;
		else if ( alt ) start = nextStart;
		else start = current = nextCurrent;
		return true;
	}

	// CQP2EditorViewport::NudgeCursorIn/Out -> NudgeCursor (Mach-O 0x12fd60, ELF 0x11b5a0).
	bool NudgeDepth( Cell delta, Cell size, bool shift )
	{
		return Nudge( delta, size, shift, false );
	}

	// Only surface selections can be edited with the wall tools.
	std::vector<Cell> SurfaceCells( const Grid &grid ) const
	{
		return grid.SelectFaces( start, current, face, false );
	}
};
}
