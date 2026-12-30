#pragma once

namespace peti
{
// CQP2EditorViewport::wheelEvent (ELF 0x127230, Mach-O 0x12cbf0).
// In smart mode a zoom-out at the same spot retraces the zoom-in.
// Moving the pointer at least 20 pixels starts a new gesture.
struct WheelZoom
{
	int lastX = 0, lastY = 0;
	bool follow = true;

	bool FollowCursor( int mode, int x, int y, int delta, bool control )
	{
		if ( mode == 1 )
		{
			float dx = float(x)-lastX, dy = float(y)-lastY;
			if ( dx*dx + dy*dy >= 400 ) follow = delta > 0;
			lastX = x;
			lastY = y;
		}
		else follow = mode != 0;
		return follow != control;
	}
};
}
