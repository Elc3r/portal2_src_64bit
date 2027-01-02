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
		viewport.CancelGripDrag();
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
	// Release builds can register development-only statistics hooks even
	// though the engine command dispatcher rejects them.
	const ConCommand *hook = cvars ? cvars->FindCommand(command) : nullptr;
	if ( hook && !hook->IsFlagSet(FCVAR_DEVELOPMENTONLY) ) Command(command);
	if ( !state )
	{
		// Leaving through the editor confirms either a save or a discard.
		// Unexpected shutdown goes through Shutdown and keeps the recovery file.
		RetireAutosave();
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
			else if ( path == "puzzles/"+UserDirectory()+"/preview.jpg" ) previewImage = path;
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
	RetireAutosave();
	LoadAssets();
	chamber.Initialize(catalog);
	info = PuzzleFilesInfo_t();
	info.m_uTimeStamp_Created = uint64(std::time(nullptr));
	info.m_strSteamIDPath = UserDirectory().c_str();
	previewImage.clear();
	history.Reset();
	viewport.ResetCamera();
	viewport.InvalidateRoutes();
	RefreshIssues(true);
	budget.progress = -1;
	ClearSelection();
	dirty = false;
	// NewChamber (Mach-O 0xebb99) reuses the stock preview only from the game menu.
	previewDirty = !fromMenu;
	nextAutosave = Plat_FloatTime()+120;
	if ( !fromMenu ) SetActive(true);
}

void CPuzzleMaker::RetireAutosave()
{
	if ( !autosave.Retire(fs) ) return;
	// A pending screenshot must not resurrect the old thumbnail or block the
	// capture for the newly named chamber.
	if ( !callback && screenshot == "puzzles/"+UserDirectory()+"/autosave.jpg" )
		screenshot.clear();
}

void CPuzzleMaker::LoadPuzzle( const char *path )
{
	if ( !fs || !path || !*path ) return;
	KeyValues::AutoDelete puzzle("portal2_puzzle");
	puzzle->UsesEscapeSequences(true);
	Chamber loaded;
	PuzzleFilesInfo_t data = {};
	bool preview;
	LoadAssets();
	const std::string autosavePath = "puzzles/"+UserDirectory()+"/autosave.p2c";
	std::string normalized = path;
	V_FixSlashes(&normalized[0],'/');
	const bool recovering = !V_stricmp(normalized.c_str(),autosavePath.c_str());
	std::string recoveryText;
	bool parsed = recovering ? ( ReadPuzzleText(fs,autosavePath,recoveryText) &&
	                             puzzle->LoadFromBuffer(path,recoveryText.c_str()) )
	                         : puzzle->LoadFromFile(fs,path,"MOD");
	if ( !parsed || !ReadPuzzle(*puzzle,loaded,data,preview,catalog) )
	{
		Message(("Unable to load "+std::string(path)).c_str());
		return;
	}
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
	if ( recovering )
	{
		autosave.path = autosavePath;
		autosave.text.swap(recoveryText);
	}
	else RetireAutosave();
	chamber = std::move(loaded);
	info = data;
	char name[MAX_PATH];
	V_FileBase(path,name,sizeof(name));
	SetPaths(name);
	// My Chambers hides autosave.p2c. A recovered chamber must acquire its
	// own name on save, including save-on-exit and save-before-opening.
	info.m_strPuzzleFileName = recovering ? "" : path;
	previewImage.clear();
	history.Reset();
	viewport.ResetCamera();
	viewport.InvalidateRoutes();
	RefreshIssues(true);
	budget.progress = -1;
	ClearSelection();
	dirty = recovering;
	previewDirty = recovering || preview;
	nextAutosave = Plat_FloatTime()+120;
	Message(("Loaded "+std::string(path)).c_str());
}

bool CPuzzleMaker::Save( const std::string &path, const PuzzleFilesInfo_t &metadata, std::string *committed )
{
	if ( !fs || chamber.items.empty() || saving ) return false;
	saving = true;
	KeyValues::AutoDelete puzzle("portal2_puzzle");
	if ( dirty ) UpdateTimerSounds(chamber,catalog);
	WritePuzzle(*puzzle,chamber,metadata,previewDirty);
	bool ok = StorePuzzle(fs,path,puzzle,committed);
	saving = false;
	Message(((ok ? "Saved " : "Unable to save ")+path).c_str());
	return ok;
}

void CPuzzleMaker::SavePuzzle( bool generate )
{
	PuzzleFilesInfo_t previous = info;
	uint64 now = uint64(std::time(nullptr));
	// Imported development files are inputs. Normal saves belong in My Chambers.
	if ( generate || !info.m_strPuzzleFileName.Length() ||
	     !V_strnicmp(info.m_strPuzzleFileName.String(),"../sdk_content/puzzles/",sizeof("../sdk_content/puzzles/")-1) )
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
		RetireAutosave();
		// Save-and-exit may disconnect before another editor frame. Use
		// the clean preview captured when the dialog opened. Renaming
		// from My Chambers must preserve the existing thumbnail.
		if ( visible && (previewImage.empty() ||
		     !ReplaceFileInMod(fs,previewImage,info.m_strScreenshotFileName.String())) )
			TakeScreenshotAsync(nullptr,true);
		previewImage.clear();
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
	const std::string path = "puzzles/"+UserDirectory()+"/autosave.p2c";
	if ( !autosave.CanWrite(fs,path) )
	{
		Message("Autosave skipped. Another recovery file exists.");
		return;
	}
	if ( Save(path,copy,&autosave.text) )
	{
		autosave.path = path;
		TakeScreenshotAsync(nullptr,false,true);
	}
}

void CPuzzleMaker::UpdateSaveFileVersion( KeyValues *root, const char *file )
{
	if ( !root || !file || root->GetInt("Version") == SAVE_FILE_VERSION_NUMBER ) return;
	auto saveVersion = [this,file](KeyValues &data) {
		const int version = data.GetInt("Version");
		if ( version == SAVE_FILE_VERSION_NUMBER ) return StorePuzzle(fs,file,&data);
		const std::string backup = std::string(file)+"_"+std::to_string(version);
		return fs->FileExists(backup.c_str(),"MOD") || StorePuzzle(fs,backup,&data);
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
	if ( !useName && !autosave ) previewImage.clear();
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
