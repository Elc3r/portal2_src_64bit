#include "itempistonplatform.h"
#include "puzzlemaker_internal.h"
#include "save_versioning.h"
#include "vmf.h"
#include <ctime>
#include "igameevents.h"
#include "tier1/convar.h"
#include "vgui/ilocalize.h"

namespace peti
{
static CPuzzleMaker editor;

void CPuzzleMaker::Connect( IFileSystem *files, IVEngineClient *engine, IMaterialSystem *materials,
	CGlobalVarsBase *, IMDLCache *models, IVModelInfoClient *, IVModelRender *, IStudioRender *studio,
	vgui::ISurface *vguiSurface, vgui::IInput *vguiInput, vgui::IVGUILocalize *localization,
	IProcessUtils *utils, ICvar *console, IGameEventManager2 *manager )
{
	fs = files;
	client = engine;
	materialSystem = materials;
	modelCache = models;
	studioRender = studio;
	surface = vguiSurface;
	input = vguiInput;
	localize = localization;
	processes = utils;
	cvars = console;
	events = manager;
}

void CPuzzleMaker::Command( const char *command )
{
	if ( client ) client->ClientCmd_Unrestricted(command);
}

void CPuzzleMaker::Message( const char *text )
{
	status = text;
	statusUntil = Plat_FloatTime()+4;
	Msg("[PuzzleMaker] %s\n",text);
}

void CPuzzleMaker::Event( const char *name )
{
	if ( events )
		if ( IGameEvent *event = events->CreateEvent(name) )
			events->FireEventClientSide(event);
}

void CPuzzleMaker::PostInit( CPuzzleMakerFrame *panel )
{
	frame = panel;
	frame->SetVisible(false);
}

void CPuzzleMaker::ApplySchemeSettings( vgui::IScheme *scheme )
{
	font = scheme->GetFont("FriendsListStatusLine",true);
	if ( !font ) font = scheme->GetFont("DefaultBold",true);
}

void CPuzzleMaker::LevelInitPreEntity()
{
	loading = true;
	StopSounds();
	snapshot.Shutdown();
}

void CPuzzleMaker::LevelInitPostEntity()
{
	loading = false;
	if ( visible ) RestartSounds();
}

void CPuzzleMaker::LevelShutdownPostEntity()
{
	loading = false;
	snapshot.Shutdown();
	StopSounds();
	if ( !active ) UnloadAssets();
}

void CPuzzleMaker::Shutdown()
{
	CancelCompile();
	StopSounds();
	UnloadAssets();
	snapshot.Shutdown();
	callback = nullptr;
	screenshot.clear();
	frame = nullptr;
	active = visible = false;
}

void CPuzzleMaker::Show( bool show )
{
	if ( show )
	{
		if ( chamber.items.empty() ) NewPuzzle(false);
		SetActive(true);
		LoadAssets();
		if ( frame )
		{
			frame->SetVisible(true);
			frame->RequestFocus();
		}
		if ( !visible ) { RestartSounds(); chromeUntil = Plat_FloatTime()+2; }
	}
	else
	{
		StopSounds();
		Play("P2Editor.OnEditorExit");
		CloseChrome();
		viewport.CancelCatapultDrag();
		rotating = dragging = false;
	}
	visible = show;
	Message(show ? "Editor visible" : "Editor hidden");
}

bool CPuzzleMaker::IsVisible() { return visible; }
bool CPuzzleMaker::GetActive() const { return active; }
bool CPuzzleMaker::HasUnsavedChanges() { return dirty; }
bool CPuzzleMaker::HasUncompiledChanges() { return previewDirty; }
bool CPuzzleMaker::HasErrors() { return !chamber.Valid(catalog); }
bool CPuzzleMaker::IsOverLimits() { return chamber.OverLimits(catalog); }
bool CPuzzleMaker::IsSaving() { return saving || !screenshot.empty(); }
bool CPuzzleMaker::ShouldRenderWorld() { return !visible || loading || !screenshot.empty(); }
bool CPuzzleMaker::CanShowInGameMenu() { return !visible || (!dragging && !rotating); }
bool CPuzzleMaker::IsInCoopSession() { return client && client->IsInGame() && client->GetMaxClients() > 1; }

void CPuzzleMaker::SetActive( bool state )
{
	if ( active == state ) return;
	active = state;
	if ( cvars )
		if ( ConVar *var = cvars->FindVar("puzzlemaker_active") ) var->SetValue(state);
	const char *command = state ? "cl_puzzlemaker_activate" : "cl_puzzlemaker_deactivate";
	if ( cvars && cvars->FindCommand(command) ) Command(command);
	if ( !state )
	{
		if ( visible ) Show(false);
		CancelCompile();
		UnloadAssets();
		Event("puzzlemaker_showing");
	}
}

void CPuzzleMaker::Play( const char *sound )
{
	if ( !frame || !sound || !*sound ) return;
	ConVar *enabled = cvars ? cvars->FindVar("puzzlemaker_play_sounds") : nullptr;
	if ( enabled && !enabled->GetBool() ) return;
	int guid = frame->PlaySoundEffect(sound);
	if ( guid > 0 ) playing.push_back(guid);
}

void CPuzzleMaker::RestartSounds()
{
	StopSounds();
	if ( active ) Play("P2Editor.OnEditorStartup");
}

void CPuzzleMaker::StopSounds()
{
	if ( frame )
		for ( int guid : playing ) frame->StopSoundByGUID(guid);
	playing.clear();
}

static bool ReplaceFileInMod( IFileSystem *fs, const std::string &temp, const std::string &dest )
{
#ifdef _WIN32
	// The Windows CRT rename used by IFileSystem cannot replace a file.
	if ( fs->FileExists(dest.c_str(),"MOD") )
	{
		std::string backup = dest+".bak";
		if ( !fs->RenameFile(dest.c_str(),backup.c_str(),"MOD") ) return false;
		if ( fs->RenameFile(temp.c_str(),dest.c_str(),"MOD") )
		{
			fs->RemoveFile(backup.c_str(),"MOD");
			return true;
		}
		if ( !fs->RenameFile(backup.c_str(),dest.c_str(),"MOD") )
			Warning("[PuzzleMaker] Previous file retained at %s\n",backup.c_str());
		return false;
	}
#endif
	return fs->RenameFile(temp.c_str(),dest.c_str(),"MOD");
}

bool CPuzzleMaker::FrameUpdate( bool ignore )
{
	PollCompile();
	if ( !screenshot.empty() )
	{
		// Only accept a new capture, even when replacing an older autosave.
		std::string temp = screenshot+".capture.jpg";
		bool ready = fs->FileExists(temp.c_str(),"MOD") && fs->Size(temp.c_str(),"MOD") > 0 &&
			ReplaceFileInMod(fs,temp,screenshot);
		if ( ready || Plat_FloatTime() > screenshotDeadline )
		{
			auto done = callback;
			std::string path;
			path.swap(screenshot);
			callback = nullptr;
			if ( !ready ) Message("Screenshot failed");
			if ( done ) done(ready ? path.c_str() : "");
		}
	}
	if ( visible && dirty && !IsSaving() && !IsCompiling() && Plat_FloatTime() >= nextAutosave )
		AutoSave_Dev();
	return visible && !loading && assets && !ignore;
}

void CPuzzleMaker::UpdateSnapshot( ITexture *texture )
{
	if ( ShouldRenderWorld() ) snapshot.Init(texture);
}

bool CPuzzleMaker::GetDepthShadowState( FlashlightState_t &state )
{
	return visible && viewport.Shadow(state);
}

void CPuzzleMaker::RenderPuzzleMaker( FlashlightState_t *light, CTextureReference *depth,
	CTextureReference *color, VMatrix *matrix )
{
	bool links = size_t(flyout.owner) < context.size() && context[flyout.owner].action == ContextAction::Links;
	viewport.Highlight(selection,cursor,HoveredConnection(),links ? selected : -1);
	viewport.Render(chamber,catalog,selected,light,depth,color,matrix);
}

void CPuzzleMaker::RenderPuzzleMakerGlow()
{
	if ( visible && assets ) viewport.Glow();
}

const PuzzleFilesInfo_t &CPuzzleMaker::GetPuzzleInfo() const { return info; }
void CPuzzleMaker::SetPuzzleInfo( const PuzzleFilesInfo_t &data )
{
	info = data;
	dirty = true;
}

std::string CPuzzleMaker::UserDirectory() const
{
	char path[MAX_PATH];
	V_strncpy(path,client->GetSaveDirName(),sizeof(path));
	V_StripTrailingSlash(path);
	const char *user = V_UnqualifiedFileName(path);
	return user && *user && strspn(user,"0123456789") == V_strlen(user) ? user : "0";
}

static bool ValidName( const char *name )
{
	return name && *name && V_strlen(name) < 128 && !V_strstr(name,"..") &&
		!strpbrk(name,"/\\:\";\r\n");
}

void CPuzzleMaker::SetPaths( const std::string &name )
{
	std::string id = UserDirectory();
	std::string path = "puzzles/"+id+"/"+name;
	info.m_strSteamIDPath = id.c_str();
	info.m_strPuzzleFileName = (path+".p2c").c_str();
	info.m_strScreenshotFileName = (path+".jpg").c_str();
	info.m_strMapFileName = ("maps/puzzlemaker/"+id+"/"+name+".bsp").c_str();
}

void CPuzzleMaker::NewPuzzle( bool fromMenu )
{
	CancelCompile();
	chamber.Initialize();
	LoadAssets();
	for ( Item &item : chamber.items )
	{
		auto found = catalog.find(item.type);
		if ( found != catalog.end() ) item.properties = found->second.defaults;
	}
	for ( int i = 0; i < 2; ++i )
	{
		chamber.items[i].properties["Enabled"] = "1";
		Item door;
		door.type = i ? "ITEM_COOP_EXIT_DOOR" : "ITEM_COOP_ENTRY_DOOR";
		door.deletable = false;
		door.properties = { {"Enabled","0"}, {"DoorInstanceID","0"}, {"Facing","0 0 0"},
			{"ITEM_PROPERTY_CONNECTION_COUNT","0"}, {"ITEM_PROPERTY_START_OPEN","1"} };
		chamber.connections.push_back({i,int32_t(chamber.items.size()),"CONNECTION_BARRIER_ANCHOR_TO_EXTENT"});
		chamber.items.push_back(door);
	}
	info = PuzzleFilesInfo_t();
	info.m_strPuzzleTitle = "New Chamber";
	info.m_uTimeStamp_Created = uint64(std::time(nullptr));
	info.m_strSteamIDPath = UserDirectory().c_str();
	history.Reset();
	viewport.ResetCamera();
	viewport.InvalidateRoutes();
	RefreshIssues(true);
	budget.progress = -1;
	ClearSelection();
	dirty = false;
	previewDirty = true;
	nextAutosave = Plat_FloatTime()+120;
	if ( !fromMenu ) SetActive(true);
}

void CPuzzleMaker::LoadPuzzle( const char *path )
{
	if ( !fs || !path || !*path ) return;
	KeyValues::AutoDelete puzzle("portal2_puzzle");
	puzzle->UsesEscapeSequences(true);
	Chamber loaded;
	PuzzleFilesInfo_t data = {};
	bool preview;
	if ( !puzzle->LoadFromFile(fs,path,"MOD") || !ReadPuzzle(*puzzle,loaded,data,preview) )
	{
		Message(("Unable to load "+std::string(path)).c_str());
		return;
	}
	LoadAssets();
	for ( const Item &item : loaded.items )
		if ( !catalog.count(item.type) )
		{
			Message(("Unknown item "+item.type).c_str());
			return;
		}
	for ( size_t i = 0; i < loaded.items.size(); ++i )
		if ( loaded.items[i].type == "ITEM_PISTON_PLATFORM" &&
		     !PistonExport(loaded,int(i),loaded.items[i].properties) )
		{
			Message("Invalid piston platform");
			return;
		}
	CancelCompile();
	chamber = std::move(loaded);
	info = data;
	char name[MAX_PATH];
	V_FileBase(path,name,sizeof(name));
	SetPaths(name);
	info.m_strPuzzleFileName = path;
	history.Reset();
	viewport.ResetCamera();
	viewport.InvalidateRoutes();
	RefreshIssues(true);
	budget.progress = -1;
	ClearSelection();
	dirty = false;
	previewDirty = preview;
	nextAutosave = Plat_FloatTime()+120;
	Message(("Loaded "+std::string(path)).c_str());
}

static bool Store( IFileSystem *files, const std::string &path, KeyValues *data )
{
	if ( path.size()+5 >= MAX_PATH ) return false;
	char dir[MAX_PATH];
	V_ExtractFilePath(path.c_str(),dir,sizeof(dir));
	files->CreateDirHierarchy(dir,"MOD");
	std::string temp = path+".tmp";
	CUtlBuffer text(0,0,CUtlBuffer::TEXT_BUFFER);
	data->RecursiveSaveToFile(text,0);
	if ( !files->WriteFile(temp.c_str(),"MOD",text) || !ReplaceFileInMod(files,temp,path) )
	{
		files->RemoveFile(temp.c_str(),"MOD");
		return false;
	}
	return true;
}

bool CPuzzleMaker::Save( const std::string &path, const PuzzleFilesInfo_t &metadata )
{
	if ( !fs || chamber.items.empty() || saving ) return false;
	saving = true;
	KeyValues::AutoDelete puzzle("portal2_puzzle");
	WritePuzzle(*puzzle,chamber,metadata,previewDirty);
	bool ok = Store(fs,path,puzzle);
	saving = false;
	Message(((ok ? "Saved " : "Unable to save ")+path).c_str());
	return ok;
}

void CPuzzleMaker::SavePuzzle( bool generate )
{
	PuzzleFilesInfo_t previous = info;
	uint64 now = uint64(std::time(nullptr));
	if ( generate || !info.m_strPuzzleFileName.Length() )
	{
		char name[40];
		do
		{
			V_snprintf(name,sizeof(name),"%llu",now++);
			SetPaths(name);
		} while ( fs->FileExists(info.m_strPuzzleFileName.String(),"MOD") );
		info.m_uTimeStamp_Created = now-1;
		info.m_uFileID = 0;
	}
	info.m_uTimeStamp_Modified = uint64(std::time(nullptr));
	if ( Save(info.m_strPuzzleFileName.String(),info) )
	{
		dirty = false;
		TakeScreenshotAsync(nullptr,true);
	}
	else info = previous;
}

void CPuzzleMaker::LoadPuzzle_Dev( const char *name )
{
	if ( !ValidName(name) ) { Message("Invalid puzzle name"); return; }
	LoadPuzzle(("../sdk_content/puzzles/"+std::string(name)+".p2c").c_str());
}

void CPuzzleMaker::SavePuzzle_Dev( const char *name )
{
	if ( !ValidName(name) ) { Message("Invalid puzzle name"); return; }
	if ( chamber.items.empty() ) NewPuzzle(false);
	PuzzleFilesInfo_t copy = info;
	copy.m_uTimeStamp_Modified = uint64(std::time(nullptr));
	Save("../sdk_content/puzzles/"+std::string(name)+".p2c",copy);
}

void CPuzzleMaker::AutoSave_Dev()
{
	nextAutosave = Plat_FloatTime()+120;
	PuzzleFilesInfo_t copy = info;
	copy.m_uTimeStamp_Modified = uint64(std::time(nullptr));
	if ( Save("puzzles/"+UserDirectory()+"/autosave.p2c",copy) )
		TakeScreenshotAsync(nullptr,false,true);
}

void CPuzzleMaker::UpdateSaveFileVersion( KeyValues *root, const char *file )
{
	if ( !root || !file || root->GetInt("Version") == SAVE_FILE_VERSION_NUMBER ) return;
	auto saveVersion = [this,file](KeyValues &data) {
		const int version = data.GetInt("Version");
		if ( version == SAVE_FILE_VERSION_NUMBER ) return Store(fs,file,&data);
		const std::string backup = std::string(file)+"_"+std::to_string(version);
		return fs->FileExists(backup.c_str(),"MOD") || Store(fs,backup,&data);
	};
	if ( !fs || !Upgrade(*root,saveVersion) ) Message("Puzzle upgrade failed");
}

void CPuzzleMaker::TakeScreenshotAsync( ScreenshotCallback_t done, bool useName, bool autosave )
{
	if ( !screenshot.empty() )
	{
		if ( done ) done("");
		return;
	}
	std::string dir = "puzzles/"+UserDirectory()+"/";
	fs->CreateDirHierarchy(dir.c_str(),"MOD");
	screenshot = useName && info.m_strScreenshotFileName.Length() ? info.m_strScreenshotFileName.String()
		: dir+(autosave ? "autosave.jpg" : "preview.jpg");
	if ( screenshot.size()+sizeof(".capture.jpg") > MAX_PATH )
	{
		screenshot.clear();
		if ( done ) done("");
		return;
	}
	if ( useName && !autosave ) info.m_strScreenshotFileName = screenshot.c_str();
	callback = done;
	screenshotDeadline = Plat_FloatTime()+10;
	std::string temp = screenshot+".capture.jpg";
	if ( fs->FileExists(temp.c_str(),"MOD") ) fs->RemoveFile(temp.c_str(),"MOD");
	client->WriteScreenshot(temp.c_str());
}

bool CPuzzleMaker::CanQuitGame() { return quitting || !active || !dirty; }

bool CPuzzleMaker::RequestQuitGame( PuzzleMakerQuitReason_t reason )
{
	if ( CanQuitGame() ) return true;
#ifdef NO_STEAM
	AutoSave_Dev();
	confirmQuitUntil = Plat_FloatTime()+4;
	Message("Unsaved chamber. Ctrl+S saves. Ctrl+Q within 4 seconds discards and quits.");
#else
	char command[64];
	V_snprintf(command,sizeof(command),"puzzlemaker_quit %d",int(reason));
	Command(command);
#endif
	return false;
}

void CPuzzleMaker::QuitGame()
{
	SetActive(false);
	quitting = true;
	Command("quit");
}
}

IPuzzleMaker *g_pPuzzleMaker = &peti::editor;
