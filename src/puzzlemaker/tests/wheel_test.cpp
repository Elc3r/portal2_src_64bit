#include "../wheelzoom.h"
#include <cassert>
#include <cstdio>

int main()
{
	peti::WheelZoom zoom;
	assert(!zoom.FollowCursor(0,200,100,1,false));
	assert(zoom.FollowCursor(0,200,100,1,true));
	assert(zoom.FollowCursor(2,200,100,-1,false));
	assert(!zoom.FollowCursor(2,200,100,-1,true));
	assert(zoom.FollowCursor(1,200,100,1,false));
	assert(zoom.FollowCursor(1,219,100,-1,false));
	assert(!zoom.FollowCursor(1,231,116,-1,false));
	assert(!zoom.FollowCursor(1,231,116,1,false));
	assert(zoom.FollowCursor(1,231,116,1,true));
	assert(!zoom.FollowCursor(1,231,116,1,false));
	assert(zoom.FollowCursor(1,231,96,1,false));
	std::puts("Fixed, smart and simple wheel zoom, 20 pixel threshold and Control override passed");
}
