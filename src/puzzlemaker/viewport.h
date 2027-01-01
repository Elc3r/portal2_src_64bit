#pragma once

#include "cursor.h"
#include "interface.h"

namespace peti
{
class Viewport
{
public:
	Viewport() = default;
	Viewport( const Viewport & ) = delete;
	Viewport &operator=( const Viewport & ) = delete;
	void Init( IFileSystem *, IMaterialSystem *, vgui::ISurface * );
	void InitIcons( IMDLCache *, IStudioRender *, KeyValues *renderables );
	void SetErrors( const std::vector<uint32_t> &issues, bool reset );
	void ConnectionFeedback( int item, bool connected );
	void Shutdown();
	void Render( const Chamber &, const Catalog &, int selected, FlashlightState_t *,
	             CTextureReference *depth, CTextureReference *color, VMatrix *worldToShadow );
	void InvalidateRoutes( bool connectionsOnly = false );
	void Glow();
	bool Shadow( FlashlightState_t & );
	bool OverCatapultGrip( int x, int y ) const;
	bool BeginCatapultDrag( const Chamber &room, int selected, int x, int y );
	bool DragCatapult( const Chamber &room, int x, int y );
	bool FinishCatapultDrag( Chamber &room, History &history );
	void CancelCatapultDrag();
	void Orbit( int dx, int dy );
	void Zoom( int delta, int x, int y, int mode, bool control );
	void Pan( int dx, int dy );
	void ResetCamera();
	void CameraAngles( float &yaw, float &pitch ) const;
	bool Pick( int x, int y, Cell &cell, int &face, int &item );
	void Highlight( const std::vector<Cell> &selection, const SelectionCursor &cursor, int connection, int menuOwner );
private:
	struct Scene;
	Scene *scene = nullptr;
};
}
