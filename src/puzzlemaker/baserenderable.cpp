#include "baserenderable.h"
#include "studio.h"
#include "istudiorender.h"
#include "bone_setup.h"
#include <cmath>

namespace peti
{
AnimatedIcons::~AnimatedIcons()
{
	if ( model != MDLHANDLE_INVALID ) cache->Release(model);
}

void AnimatedIcons::Init( IMDLCache *models, IStudioRender *renderer, KeyValues *renderables, Kind kind )
{
	if ( model != MDLHANDLE_INVALID ) return;
	const char *name = kind == ErrorState ? "ErrorState" : "ConnectionHeartSolid";
	const int count = kind == ErrorState ? Hide+1 : Count;
	if ( !models || !renderer || !renderables )
	{
		Warning("[PuzzleMaker] Cannot load %s without studio interfaces and Renderables\n",name);
		return;
	}
	MDLCACHE_CRITICAL_SECTION_(models);
	FOR_EACH_TRUE_SUBKEY( renderables, entry )
	{
		if ( V_stricmp(entry->GetString("Type"),name) ) continue;
		KeyValues *animations = entry->FindKey("Animations");
		char path[MAX_PATH];
		V_snprintf(path,sizeof(path),"models/props_map_editor/%s",entry->GetString("Model"));
		V_SetExtension(path,".mdl",sizeof(path));
		MDLHandle_t handle = models->FindMDL(path);
		if ( handle == MDLHANDLE_INVALID ) break;
		studiohdr_t *hdr = models->GetStudioHdr(handle);
		if ( animations && hdr && !models->IsErrorModel(handle) && hdr->numbones > 0 && hdr->numbones <= MAXSTUDIOBONES )
		{
			// GetAnimationInfo (Mach-O 0xfc900) derives playback from the MDL.
			CStudioHdr header(hdr,models);
			float pose[MAXSTUDIOPOSEPARAM] = {};
			Studio_CalcDefaultPoseParameters(&header,pose,MAXSTUDIOPOSEPARAM);
			static const char *names[] = { "ANIM_ICON_SHOW", "ANIM_ICON_IDLE", "ANIM_ICON_HIDE",
				"ANIM_ICON_HEART_BREAK", "ANIM_ICON_HEART_SUCCESS", "ANIM_ICON_HEART_HAPPY_IDLE" };
			static_assert(ARRAYSIZE(names) == Count,"Missing icon animation");
			int i = 0;
			for ( ; i < count; ++i )
			{
				int sequence = animations->GetInt(names[i],-1);
				if ( sequence < 0 || sequence >= header.GetNumSeq() ) break;
				mstudioseqdesc_t &desc = header.pSeqdesc(sequence);
				clips[i] = { sequence,Studio_CPS(&header,desc,sequence,pose),(desc.flags & STUDIO_LOOPING) != 0 };
			}
			if ( i == count )
			{
				model = handle;
				cache = models;
				studio = renderer;
				return;
			}
		}
		models->Release(handle);
		break;
	}
	Warning("[PuzzleMaker] Cannot load %s model or sequences\n",name);
}

void AnimatedIcons::Reset()
{
	icons.clear();
	menuOwner = hoveredItem = -1;
	lastUpdate = 0;
}

void AnimatedIcons::Feedback( int item, bool connected )
{
	if ( model == MDLHANDLE_INVALID || item < 0 ) return;
	auto previous = icons.find(item);
	if ( !connected && previous != icons.end() && previous->second.inMenu )
	{
		// The click callback queues BREAK before the menu is dismissed.
		previous->second.inMenu = false;
		previous->second.queue.push_back(Break);
		return;
	}
	if ( icons.empty() ) lastUpdate = Plat_FloatTime();
	Icon &icon = icons[item];
	icon = Icon();
	icon.motion = connected ? Success : Break;
}

// CAnimationController<CBaseRenderable>::UpdateAnimation (Mach-O 0xa740).
// Leave a loop by running to the nearer boundary at triple speed.
bool AnimatedIcons::Advance( Icon &icon, float dt ) const
{
	const Clip &clip = clips[icon.motion];
	if ( dt <= 0 ) return true;
	float step = dt*clip.rate;
	if ( clip.looping && !icon.queue.empty() ) step *= icon.cycle < 0.5f ? -3.0f : 3.0f;
	icon.cycle += step;
	if ( clip.rate > 0 && icon.cycle > 0 && icon.cycle < 1 ) return true;
	if ( icon.queue.empty() )
	{
		if ( clip.looping ) icon.cycle -= floorf(icon.cycle);
		else if ( icon.motion != Idle ) return false;
		return true;
	}
	icon.motion = icon.queue.front();
	icon.queue.pop_front();
	icon.cycle = 0;
	return true;
}

// CEditorItemBase::OnUpdate (ELF 0x78500) interrupts Show/Idle on
// correction and lets the Hide clip finish before removing the icon.
void AnimatedIcons::SetErrors( const std::vector<uint32_t> &issues, bool reset )
{
	if ( model == MDLHANDLE_INVALID ) return;
	if ( reset ) Reset();
	if ( icons.empty() ) lastUpdate = Plat_FloatTime();
	for ( size_t i = 0; i < issues.size(); ++i )
	{
		auto found = icons.find(int(i));
		if ( issues[i] & BlockingIssues )
		{
			if ( found != icons.end() && found->second.motion != Hide ) continue;
			Icon &icon = icons[int(i)];
			icon = Icon();
			icon.queue.push_back(Idle);
		}
		else if ( found != icons.end() && found->second.motion != Hide )
		{
			found->second = Icon();
			found->second.motion = Hide;
		}
	}
}

void AnimatedIcons::Update( const Chamber &room )
{
	if ( model == MDLHANDLE_INVALID ) return;
	double now = Plat_FloatTime();
	float dt = lastUpdate ? float(now-lastUpdate) : 0;
	lastUpdate = now;
	for ( auto it = icons.begin(); it != icons.end(); )
	{
		if ( size_t(it->first) >= room.items.size() || !Advance(it->second,dt) ) it = icons.erase(it);
		else ++it;
	}
}

void AnimatedIcons::UpdateConnections( const Chamber &room, int owner, int hover )
{
	if ( model == MDLHANDLE_INVALID ) return;
	Update(room);
	// Track endpoints, not row numbers. Two rows can refer to the same
	// item, and disconnecting removes a row before the flyout closes.
	auto endpoint = [&]( const Connection &link ) -> int {
		if ( owner < 0 || !link.UserLink(owner) ) return -1;
		return owner == link.receiver ? link.sender : link.receiver;
	};
	if ( owner != menuOwner )
	{
		for ( auto &entry : icons )
		{
			if ( !entry.second.inMenu ) continue;
			entry.second.queue.push_back(Hide);
			entry.second.inMenu = false;
		}
		if ( owner >= 0 )
		{
			for ( size_t i : room.MenuConnections(owner) )
			{
				int other = endpoint(room.connections[i]);
				if ( size_t(other) >= room.items.size() ) continue;
				Icon &icon = icons[other];
				if ( icon.inMenu ) continue;
				icon = Icon();
				icon.inMenu = true;
				icon.queue.push_back(Idle);
			}
		}
		menuOwner = owner;
		hoveredItem = -1;
	}
	int other = size_t(hover) < room.connections.size() ? endpoint(room.connections[hover]) : -1;
	if ( other == hoveredItem ) return;
	auto previous = icons.find(hoveredItem);
	if ( previous != icons.end() && previous->second.inMenu ) previous->second.queue.push_back(Idle);
	auto current = icons.find(other);
	if ( current != icons.end() && current->second.inMenu ) current->second.queue.push_back(Happy);
	hoveredItem = other;
}

void AnimatedIcons::Draw( IMatRenderContext *ctx, const Chamber &room, const Vector &forward, const Vector &up )
{
	if ( icons.empty() ) return;
	MDLCACHE_CRITICAL_SECTION_(cache);
	DrawModelInfo_t info = {};
	info.m_pStudioHdr = cache->GetStudioHdr(model);
	info.m_pHardwareData = cache->GetHardwareData(model);
	if ( !info.m_pStudioHdr || !info.m_pHardwareData ) return;
	info.m_Decals = STUDIORENDER_DECAL_INVALID;
	CStudioHdr header(info.m_pStudioHdr,cache);
	float pose[MAXSTUDIOPOSEPARAM] = {};
	Studio_CalcDefaultPoseParameters(&header,pose,MAXSTUDIOPOSEPARAM);
	const int mask = BONE_USED_BY_ANYTHING_AT_LOD(0);
	IBoneSetup setup(&header,mask,pose);
	QAngle facing;
	VectorAngles(forward,up,facing);
	// CBaseRenderable::Render (ELF 0x60ed0) faces the camera and uses GL_ALWAYS.
	ctx->OverrideDepthEnable(true,false,false);
	for ( const auto &entry : icons )
	{
		const Item &item = room.items[entry.first];
		const Icon &icon = entry.second;
		const Clip &clip = clips[icon.motion];
		Vector center(item.pos.x+0.5f+item.local[0],item.pos.y+0.5f+item.local[1],item.pos.z+0.5f+item.local[2]);
		Cell normal = Basis(item.angles).z;
		if ( !normal.z ) center -= Vector(normal.x,normal.y,0)*0.45f;
		Vector pos[MAXSTUDIOBONES];
		QuaternionAligned q[MAXSTUDIOBONES];
		setup.InitPose(pos,q);
		setup.AccumulatePose(pos,q,clip.sequence,icon.cycle,1.0f,float(lastUpdate),nullptr);
		CMatRenderData<matrix3x4a_t> bones(ctx,header.numbones());
		// CPuzzleModel::SetupBones at Mach-O 0x10499c uses one unit per voxel.
		Studio_BuildMatrices(&header,facing,center,pos,q,-1,1.0f/128.0f,bones.Base(),mask);
		studio->DrawModel(nullptr,info,bones.Base(),nullptr,nullptr,center,
		                  STUDIORENDER_DRAW_ENTIRE_MODEL|STUDIORENDER_DRAW_NO_FLEXES|STUDIORENDER_DRAW_NO_SHADOWS);
	}
	ctx->OverrideDepthEnable(false,false);
}
}
