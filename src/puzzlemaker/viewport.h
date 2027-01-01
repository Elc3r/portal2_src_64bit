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
	void Shutdown();
	void Render( const Chamber &, const Catalog &, int selected, FlashlightState_t *,
	             CTextureReference *depth, CTextureReference *color, VMatrix *worldToShadow );
	void InvalidateRoutes();
	void Glow();
	bool Shadow( FlashlightState_t & );
	void Orbit( int dx, int dy );
	void Zoom( int delta, int x, int y, int mode, bool control );
	void Pan( int dx, int dy );
	void ResetCamera();
	void CameraAngles( float &yaw, float &pitch ) const;
	bool Pick( int x, int y, Cell &cell, int &face, int &item );
	void Highlight( const std::vector<Cell> &selection, const SelectionCursor &cursor, int connection );
private:
	struct Scene;
	Scene *scene = nullptr;
};
}
