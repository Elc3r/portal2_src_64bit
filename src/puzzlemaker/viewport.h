#pragma once

#include "cursor.h"
#include "interface.h"
#include "vgui/cursor.h"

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
	vgui::CursorCode GripCursor( int x, int y ) const;
	bool BeginGripDrag( const Chamber &room, int selected, int x, int y );
	bool DragGrip( const Chamber &room, const Catalog &catalog, int x, int y );
	bool FinishGripDrag( Chamber &room, History &history );
	void CancelGripDrag();
	void Orbit( int dx, int dy );
	void Zoom( int delta, int x, int y, int mode, bool control );
	void Pan( int dx, int dy );
	void ResetCamera();
	void CameraAngles( float &yaw, float &pitch ) const;
	bool Pick( int x, int y, Cell &cell, int &face, int &item, bool anchorOnGoo = false );
	void Highlight( const std::vector<Cell> &selection, const SelectionCursor &cursor, int connection, int menuOwner );
private:
	struct Scene;
	Scene *scene = nullptr;
};
}
