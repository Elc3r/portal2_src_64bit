#include "../cursor.h"
#include <cassert>
#include <cstdio>

using namespace peti;

static void CheckDelta( Cell got, int x, int y, int z )
{
	assert( got.x == x && got.y == y && got.z == z );
}

int main()
{
	// Camera azimuth mapping: azimuth = wrap360(90 - viewportYaw).
	assert( OriginalAzimuth( 55.0f ) == 35.0f );
	assert( OriginalAzimuth( 90.0f ) == 0.0f );
	assert( OriginalAzimuth( 0.0f ) == 90.0f );
	assert( OriginalAzimuth( -45.0f ) == 135.0f );
	assert( OriginalAzimuth( 135.0f ) == 315.0f );
	assert( OriginalAzimuth( 450.0f ) == 0.0f );
	assert( OriginalAzimuth( 90.0f + 1e-8f ) >= 0.0f && OriginalAzimuth( 90.0f + 1e-8f ) < 360.0f );

	// NudgeCaratLeft / NudgeCaratRight (Mach-O 0x12e4e0/0x12e650, ELF 0x127b40/0x127ce0):
	// cardinal quadrants and 10-degree diagonal bands around 45/135/225/315.
	CheckDelta( NudgeLeftDelta( 0.0f ), -1, 0, 0 );
	CheckDelta( NudgeLeftDelta( 35.0f ), -1, 0, 0 );
	CheckDelta( NudgeLeftDelta( 40.0f ), -1, 0, 0 );
	CheckDelta( NudgeLeftDelta( 45.0f ), -1, 1, 0 );
	CheckDelta( NudgeLeftDelta( 50.0f ), 0, 1, 0 );
	CheckDelta( NudgeLeftDelta( 90.0f ), 0, 1, 0 );
	CheckDelta( NudgeLeftDelta( 135.0f ), 1, 1, 0 );
	CheckDelta( NudgeLeftDelta( 180.0f ), 1, 0, 0 );
	CheckDelta( NudgeLeftDelta( 225.0f ), 1, -1, 0 );
	CheckDelta( NudgeLeftDelta( 270.0f ), 0, -1, 0 );
	CheckDelta( NudgeLeftDelta( 315.0f ), -1, -1, 0 );
	CheckDelta( NudgeLeftDelta( 320.0f ), -1, 0, 0 );

	for ( float yaw : { 0.0f, 35.0f, 45.0f, 90.0f, 135.0f, 180.0f, 225.0f, 270.0f, 315.0f, 350.0f } )
	{
		Cell l = NudgeLeftDelta( yaw ), r = NudgeRightDelta( yaw );
		assert( l.x == -r.x && l.y == -r.y && l.z == -r.z );
	}

	// NudgeCaratTop / NudgeCaratBottom (Mach-O 0x12e7b0/0x12eb60, ELF 0x127e70/0x1280e0):
	// level pitch moves along Z; steep pitch > 45 moves horizontally.
	CheckDelta( NudgeTopDelta( 35.0f, 31.0f ), 0, 0, 1 );
	CheckDelta( NudgeBottomDelta( 35.0f, 31.0f ), 0, 0, -1 );
	CheckDelta( NudgeTopDelta( 35.0f, 45.0f ), 0, 0, 1 );
	CheckDelta( NudgeBottomDelta( 35.0f, -45.0f ), 0, 0, -1 );

	CheckDelta( NudgeTopDelta( 35.0f, 60.0f ), 0, 1, 0 );
	CheckDelta( NudgeTopDelta( 45.0f, 60.0f ), 1, 1, 0 );
	CheckDelta( NudgeTopDelta( 90.0f, 60.0f ), 1, 0, 0 );
	CheckDelta( NudgeTopDelta( 135.0f, 60.0f ), 1, -1, 0 );
	CheckDelta( NudgeTopDelta( 180.0f, 60.0f ), 0, -1, 0 );
	CheckDelta( NudgeTopDelta( 225.0f, 60.0f ), -1, -1, 0 );
	CheckDelta( NudgeTopDelta( 270.0f, 60.0f ), -1, 0, 0 );
	CheckDelta( NudgeTopDelta( 315.0f, 60.0f ), -1, 1, 0 );

	CheckDelta( NudgeBottomDelta( 35.0f, 60.0f ), 0, -1, 0 );
	CheckDelta( NudgeBottomDelta( 45.0f, 60.0f ), -1, -1, 0 );
	CheckDelta( NudgeBottomDelta( 90.0f, 60.0f ), -1, 0, 0 );
	CheckDelta( NudgeBottomDelta( 135.0f, 60.0f ), -1, 1, 0 );
	CheckDelta( NudgeBottomDelta( 180.0f, 60.0f ), 0, 1, 0 );
	CheckDelta( NudgeBottomDelta( 225.0f, 60.0f ), 1, 1, 0 );
	CheckDelta( NudgeBottomDelta( 270.0f, 60.0f ), 1, 0, 0 );
	CheckDelta( NudgeBottomDelta( 315.0f, 60.0f ), 1, -1, 0 );

	// Pitch < -45 exact binary branches (Mach-O 0x12e822/0x12ebd2, ELF 0x127fa0/0x128210).
	CheckDelta( NudgeTopDelta( 45.0f, -60.0f ), -1, -1, 0 );
	CheckDelta( NudgeTopDelta( 135.0f, -60.0f ), -1, -1, 0 );
	CheckDelta( NudgeTopDelta( 225.0f, -60.0f ), 1, 1, 0 );
	CheckDelta( NudgeTopDelta( 315.0f, -60.0f ), 1, -1, 0 );
	CheckDelta( NudgeTopDelta( 35.0f, -60.0f ), 0, 1, 0 );
	CheckDelta( NudgeBottomDelta( 45.0f, -60.0f ), 1, 1, 0 );
	CheckDelta( NudgeBottomDelta( 225.0f, -60.0f ), -1, -1, 0 );

	// NudgeCursorIn / NudgeCursorOut (Mach-O 0x12ef10/0x12f0c0, ELF 0x1283a0/0x1285c0).
	CheckDelta( NudgeInDelta( 35.0f, 31.0f ), 0, 1, 0 );
	CheckDelta( NudgeOutDelta( 35.0f, 31.0f ), 0, -1, 0 );
	CheckDelta( NudgeInDelta( 45.0f, 0.0f ), 1, 1, 0 );
	CheckDelta( NudgeInDelta( 90.0f, 0.0f ), 1, 0, 0 );
	CheckDelta( NudgeInDelta( 135.0f, 0.0f ), 1, -1, 0 );
	CheckDelta( NudgeInDelta( 180.0f, 0.0f ), 0, -1, 0 );
	CheckDelta( NudgeInDelta( 225.0f, 0.0f ), -1, -1, 0 );
	CheckDelta( NudgeInDelta( 270.0f, 0.0f ), -1, 0, 0 );
	CheckDelta( NudgeInDelta( 315.0f, 0.0f ), -1, 1, 0 );
	CheckDelta( NudgeInDelta( 35.0f, 60.0f ), 0, 0, -1 );
	CheckDelta( NudgeOutDelta( 35.0f, 60.0f ), 0, 0, 1 );
	CheckDelta( NudgeInDelta( 35.0f, -60.0f ), 0, 0, 1 );
	CheckDelta( NudgeOutDelta( 35.0f, -60.0f ), 0, 0, -1 );

	// Invalid cursor refuses nudges without mutating state.
	SelectionCursor cursor;
	const Cell size( 8, 6, 4 );
	assert( !cursor.Valid() );
	assert( !cursor.Nudge( { 1, 0, 0 }, size, false, false ) );
	assert( !cursor.NudgeDepth( { 0, 1, 0 }, size, false ) );

	// NudgeCarat modifier table (Mach-O 0x12fb40, ELF 0x127900).
	cursor.Set( { 2, 5, 1 }, { 2, 5, 1 }, 4 );
	assert( cursor.Valid() && cursor.IsSurfaceSelection() );

	// Plain move collapses to single cell.
	assert( cursor.Nudge( { 1, 0, 0 }, size, false, false ) );
	assert( cursor.start == Cell( 3, 5, 1 ) && cursor.current == Cell( 3, 5, 1 ) );

	// Shift extends current while keeping start anchored.
	assert( cursor.Nudge( { 1, 0, 0 }, size, true, false ) );
	assert( cursor.Nudge( { 0, 0, 1 }, size, true, false ) );
	assert( cursor.start == Cell( 3, 5, 1 ) && cursor.current == Cell( 4, 5, 2 ) );

	// Alt moves start while keeping current anchored.
	assert( cursor.Nudge( { -1, 0, 0 }, size, false, true ) );
	assert( cursor.start == Cell( 2, 5, 1 ) && cursor.current == Cell( 4, 5, 2 ) );

	// Shift+Alt translates both endpoints together, rejecting out-of-bounds moves.
	assert( cursor.Nudge( { -2, 0, 0 }, size, true, true ) );
	assert( cursor.start == Cell( 0, 5, 1 ) && cursor.current == Cell( 2, 5, 2 ) );
	assert( !cursor.Nudge( { -1, 0, 0 }, size, true, true ) );
	assert( cursor.start == Cell( 0, 5, 1 ) && cursor.current == Cell( 2, 5, 2 ) );

	// Plain move after multi-cell selection collapses to clamped current + delta.
	assert( cursor.Nudge( { 1, 0, 0 }, size, false, false ) );
	assert( cursor.start == Cell( 3, 5, 2 ) && cursor.current == Cell( 3, 5, 2 ) );

	// Clamping at chamber edges for plain/Shift moves.
	assert( cursor.Nudge( { 10, 0, 0 }, size, false, false ) );
	assert( cursor.start == Cell( 7, 5, 2 ) && cursor.current == Cell( 7, 5, 2 ) );

	// Surface selection integration on the stock 8x6x4 chamber.
	Chamber chamber;
	chamber.Initialize();
	const float defaultAzimuth = OriginalAzimuth( 55.0f );
	const float defaultPitch = 31.0f;

	// Back wall (+Y, face 4) cursor moves stay on exposed surface tiles.
	cursor.Set( { 2, 5, 2 }, { 2, 5, 2 }, 4 );
	assert( cursor.Nudge( NudgeRightDelta( defaultAzimuth ), chamber.grid.Size(), false, false ) );
	assert( cursor.Nudge( NudgeBottomDelta( defaultAzimuth, defaultPitch ), chamber.grid.Size(), false, false ) );
	assert( cursor.start == Cell( 3, 5, 1 ) && cursor.current == Cell( 3, 5, 1 ) );
	auto cells = cursor.SurfaceCells( chamber.grid );
	assert( cells.size() == 1 && cells[0] == Cell( 3, 5, 1 ) );

	// Shift+Right + Shift+Up selects a 2x2 planar rectangle on the back wall.
	assert( cursor.Nudge( NudgeRightDelta( defaultAzimuth ), chamber.grid.Size(), true, false ) );
	assert( cursor.Nudge( NudgeTopDelta( defaultAzimuth, defaultPitch ), chamber.grid.Size(), true, false ) );
	cells = cursor.SurfaceCells( chamber.grid );
	assert( cells.size() == 4 );

	// PageDown (NudgeCursorOut) steps off the +Y wall into air; surface cells become empty
	// while cursor remains valid, and PageUp returns cleanly to the exposed wall.
	cursor.Set( { 3, 5, 1 }, { 3, 5, 1 }, 4 );
	assert( cursor.NudgeDepth( NudgeOutDelta( defaultAzimuth, defaultPitch ), chamber.grid.Size(), false ) );
	assert( cursor.current == Cell( 3, 4, 1 ) && cursor.start == Cell( 3, 4, 1 ) );
	assert( cursor.Valid() && cursor.IsSurfaceSelection() );
	assert( cursor.SurfaceCells( chamber.grid ).empty() );
	assert( cursor.NudgeDepth( NudgeInDelta( defaultAzimuth, defaultPitch ), chamber.grid.Size(), false ) );
	assert( cursor.current == Cell( 3, 5, 1 ) );
	cells = cursor.SurfaceCells( chamber.grid );
	assert( cells.size() == 1 && cells[0] == Cell( 3, 5, 1 ) );

	// Shift+PageDown creates a non-planar 3D depth span; surface projection returns empty
	// (avoiding unsafe volume edits), and Shift+PageUp restores the planar surface.
	assert( cursor.NudgeDepth( NudgeOutDelta( defaultAzimuth, defaultPitch ), chamber.grid.Size(), true ) );
	assert( cursor.start == Cell( 3, 5, 1 ) && cursor.current == Cell( 3, 4, 1 ) );
	assert( !cursor.IsSurfaceSelection() );
	assert( cursor.SurfaceCells( chamber.grid ).empty() );
	assert( cursor.NudgeDepth( NudgeInDelta( defaultAzimuth, defaultPitch ), chamber.grid.Size(), true ) );
	assert( cursor.IsSurfaceSelection() );
	assert( cursor.SurfaceCells( chamber.grid ).size() == 1 );

	// Floor (-Z, face 2) at default camera: Left/Right move X and PageUp/PageDown move Y in-plane.
	cursor.Set( { 3, 2, 0 }, { 3, 2, 0 }, 2 );
	assert( cursor.NudgeDepth( NudgeInDelta( defaultAzimuth, defaultPitch ), chamber.grid.Size(), true ) );
	assert( cursor.Nudge( NudgeRightDelta( defaultAzimuth ), chamber.grid.Size(), true, false ) );
	assert( cursor.start == Cell( 3, 2, 0 ) && cursor.current == Cell( 4, 3, 0 ) );
	assert( cursor.IsSurfaceSelection() );
	assert( cursor.SurfaceCells( chamber.grid ).size() == 4 );

	// Stepped wall: making (4,5,1) solid exposes (4,4,1) on face 4; stepping Right then PageDown reaches it.
	chamber.grid.At( { 4, 5, 1 } ).solid = true;
	cursor.Set( { 3, 5, 1 }, { 3, 5, 1 }, 4 );
	assert( cursor.Nudge( NudgeRightDelta( defaultAzimuth ), chamber.grid.Size(), false, false ) );
	assert( cursor.SurfaceCells( chamber.grid ).empty() );
	assert( cursor.NudgeDepth( NudgeOutDelta( defaultAzimuth, defaultPitch ), chamber.grid.Size(), false ) );
	cells = cursor.SurfaceCells( chamber.grid );
	assert( cells.size() == 1 && cells[0] == Cell( 4, 4, 1 ) );

	Cell lo, hi;
	cursor.Set({4,4,0},{2,2,0},2);
	assert( cursor.Bounds(lo,hi) && lo == Cell(2,2,0) && hi == Cell(4,4,0) );
	assert( !cursor.VolumeBounds(lo,hi) );
	cursor.SelectAll({});
	assert( !cursor.Valid() && !cursor.VolumeBounds(lo,hi) );
	cursor.SelectAll({1,1,1});
	assert( cursor.VolumeBounds(lo,hi) && lo == Cell() && hi == Cell() );
	assert( cursor.SurfaceCells(chamber.grid).empty() );
	cursor.SelectAll(chamber.grid.Size());
	assert( cursor.VolumeBounds(lo,hi) && lo == Cell() && hi == chamber.grid.Size()+Cell(-1,-1,-1) );
	assert( cursor.Nudge({-1,0,0},chamber.grid.Size(),false,false) );
	assert( cursor.IsSurfaceSelection() && !cursor.VolumeBounds(lo,hi) );

	// Equal-facing ends bound a slab between two planes irrespective of drag direction.
	cursor.Set({3,5,1},{2,4,0},4);
	assert( cursor.VolumeBounds(lo,hi) && lo == Cell(2,5,0) && hi == Cell(3,5,1) );
	cursor.Set({2,4,0},{3,5,1},4);
	assert( cursor.VolumeBounds(lo,hi) && lo == Cell(2,5,0) && hi == Cell(3,5,1) );
	cursor.Set({1,2,0},{3,2,2},2);
	assert( cursor.VolumeBounds(lo,hi) && lo == Cell(1,2,0) && hi == Cell(3,2,1) );

	std::puts( "3D cursor directions, camera azimuth mapping, modifiers, bounds and surface selection passed" );
	return 0;
}
