#pragma once

#include "interface.h"
#include "datamodel.h"
#include "datacache/imdlcache.h"
#include <deque>
#include <map>

namespace peti
{
// Runtime animation data is separate from the saved item and its undo history.
class AnimatedIcons
{
public:
	AnimatedIcons() = default;
	AnimatedIcons( const AnimatedIcons & ) = delete;
	AnimatedIcons &operator=( const AnimatedIcons & ) = delete;
	~AnimatedIcons();
	enum Kind { ConnectionHeart, ErrorState };
	void Init( IMDLCache *cache, IStudioRender *studio, KeyValues *renderables, Kind kind );
	void Reset();
	void Feedback( int item, bool connected );
	void SetErrors( const std::vector<uint32_t> &issues, bool reset );
	void Update( const Chamber &room );
	void UpdateConnections( const Chamber &room, int owner, int hover );
	void Draw( IMatRenderContext *ctx, const Chamber &room, const Vector &forward, const Vector &up );

private:
	enum Motion { Show, Idle, Hide, Break, Success, Happy, Count };
	struct Clip
	{
		int sequence;
		float rate;
		bool looping;
	};
	struct Icon
	{
		Motion motion = Show;
		float cycle = 0;
		bool inMenu = false;
		std::deque<Motion> queue;
	};
	bool Advance( Icon &icon, float dt ) const;
	IMDLCache *cache = nullptr;
	IStudioRender *studio = nullptr;
	MDLHandle_t model = MDLHANDLE_INVALID;
	Clip clips[Count] = {};
	std::map<int,Icon> icons;
	int menuOwner = -1, hoveredItem = -1;
	double lastUpdate = 0;
};
}
