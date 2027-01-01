#pragma once

#include "interface.h"
#include "datamodel.h"
#include "datacache/imdlcache.h"
#include <deque>
#include <map>

namespace peti
{
// Runtime animation data is separate from the saved item and its undo history.
class ConnectionHearts
{
public:
	ConnectionHearts() = default;
	ConnectionHearts( const ConnectionHearts & ) = delete;
	ConnectionHearts &operator=( const ConnectionHearts & ) = delete;
	~ConnectionHearts();
	void Init( IMDLCache *cache, IStudioRender *studio, KeyValues *renderables );
	void Reset();
	void Feedback( int item, bool connected );
	void Update( const Chamber &room, int owner, int hover );
	void Draw( IMatRenderContext *ctx, const Chamber &room, const Vector &forward, const Vector &up );

private:
	enum Motion { Show, Idle, Hide, Break, Success, Happy, Count };
	struct Clip
	{
		int sequence;
		float rate;
		bool looping;
	};
	struct Heart
	{
		Motion motion = Show;
		float cycle = 0;
		bool inMenu = false;
		std::deque<Motion> queue;
	};
	bool Advance( Heart &heart, float dt ) const;
	IMDLCache *cache = nullptr;
	IStudioRender *studio = nullptr;
	MDLHandle_t model = MDLHANDLE_INVALID;
	Clip clips[Count] = {};
	std::map<int,Heart> hearts;
	int menuOwner = -1, hoveredItem = -1;
	double lastUpdate = 0;
};
}
