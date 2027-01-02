#pragma once

#include "viewport.h"
#include "save_storage.h"

namespace peti
{
inline int EditorBarHeight( int height ) { return MAX(22,height/36); }
inline int EditorFrameInset( int height ) { return EditorBarHeight(height)-3; }

class CPuzzleMaker final : public IPuzzleMaker
{
public:
	void Connect( IFileSystem *_g_pFullFileSystem, IVEngineClient *_engine, IMaterialSystem *_materials, CGlobalVarsBase *_gpGlobals, IMDLCache *_g_pMDLCache, IVModelInfoClient *_modelinfo, IVModelRender *_modelrender, IStudioRender *_g_pStudioRender, vgui::ISurface *_g_pVGuiSurface, vgui::IInput *_g_pVGuiInput, vgui::IVGUILocalize *_g_pVGuiLocalize, IProcessUtils *_g_pProcessUtils, ICvar *_g_pCVar, IGameEventManager2 *_g_pGameEventManager ) override;
	void ApplySchemeSettings( vgui::IScheme *pScheme ) override;
	void Show( bool bShow ) override;
	bool IsVisible( void ) override;
	bool FrameUpdate( bool bIgnore = false ) override;
	void RenderPuzzleMaker( FlashlightState_t *pFlashlight = NULL, CTextureReference *pDepthTexture = NULL, CTextureReference *pColorTexture = NULL, VMatrix *pWorldToShadow = NULL) override;
	void RenderPuzzleMakerGlow( void ) override;
	void RenderPuzzleMakerUI( int xOrigin, int yOrigin ) override;
	bool ShouldRenderWorld( void ) override;
	void UpdateSnapshot( ITexture *pTexture ) override;
	bool GetDepthShadowState( FlashlightState_t &flashlightState ) override;
	void OnKeyCodeTyped( ButtonCode_t code ) override;
	void OnKeyCodeReleased( ButtonCode_t code ) override;
	void OnMousePressed( ButtonCode_t code ) override;
	void OnMouseReleased( ButtonCode_t code ) override;
	void OnMouseDoublePressed( ButtonCode_t code ) override;
	void OnMouseWheeled( int delta ) override;
	void OnCursorMoved( int x, int y ) override;
	void NewPuzzle( bool bFromGameMenu ) override;
	void LoadPuzzle( const char *name ) override;
	void SavePuzzle( bool bGenerateFileName ) override;
	void CompilePuzzle( void ) override;
	void CancelCompile( void ) override;
	bool IsCompiling( void ) override;
	void SetActive( bool bActive ) override;
	bool GetActive() const override;
	bool HasUnsavedChanges( void ) override;
	bool HasUncompiledChanges( void ) override;
	bool HasErrors( void ) override;
	bool IsOverLimits( void ) override;
	bool IsSaving( void ) override;
	void TakeScreenshotAsync( void(*pt2Callback)( const char * ), bool bUsePuzzleName, bool bAutoSave = false ) override;
	const PuzzleFilesInfo_t& GetPuzzleInfo() const override;
	void SetPuzzleInfo( const PuzzleFilesInfo_t &publishInfo ) override;
	bool CanShowInGameMenu( void ) override;
	void RestartSounds( void ) override;
	void StopSounds( void ) override;
	float GetCurrentCompileProgress( int *pnFailedErrorCode, CUtlString *pstrFailedProcess, PuzzleCompileSteps *peCompileStep ) override;
	void GetTagsForCurrentPuzzle( CUtlVector< const char * > &vecTags ) override;
	bool RequestQuitGame( PuzzleMakerQuitReason_t reason ) override;
	bool CanQuitGame( void ) override;
	void QuitGame( void ) override;
	void PostInit( CPuzzleMakerFrame *pFrame ) override;
	void LevelInitPreEntity( void ) override;
	void LevelInitPostEntity( void ) override;
	void LevelShutdownPostEntity( void ) override;
	void Shutdown( void ) override;
	void LoadPuzzle_Dev( const char *name ) override;
	void SavePuzzle_Dev( const char *name ) override;
	void ExportPuzzle_Dev( const char *name ) override;
	void PublishPuzzle_Dev( void ) override;
	void AutoSave_Dev( void ) override;
	void UpdateSaveFileVersion( KeyValues *pKeyValues, const char* pFileName ) override;
	bool IsInCoopSession( void ) override;

private:
	IFileSystem *fs = nullptr;
	IVEngineClient *client = nullptr;
	IMaterialSystem *materialSystem = nullptr;
	IMDLCache *modelCache = nullptr;
	IStudioRender *studioRender = nullptr;
	vgui::ISurface *surface = nullptr;
	vgui::IInput *input = nullptr;
	vgui::IVGUILocalize *localize = nullptr;
	IProcessUtils *processes = nullptr;
	ICvar *cvars = nullptr;
	IGameEventManager2 *events = nullptr;
	CPuzzleMakerFrame *frame = nullptr;
	vgui::HFont font = 0;
	CTextureReference snapshot;
	Viewport viewport;
	Chamber chamber;
	std::vector<uint32_t> itemIssues;
	Catalog catalog;
	History history;
	PuzzleFilesInfo_t info = {};
	bool visible = false, active = false, loading = false, assets = false;
	bool dirty = false, previewDirty = true, saving = false, quitting = false;
	AutosaveRecord autosave;
	double nextAutosave = 0, confirmQuitUntil = 0;
	ScreenshotCallback_t callback = nullptr;
	std::string screenshot, previewImage;
	double screenshotDeadline = 0;
	std::vector<int> playing;
	std::string status;
	double statusUntil = 0;

	struct Tile
	{
		std::string type;
		int subtype, texture;
		Cell position;
	};
	std::vector<Tile> palette;
	int mouseX = 0, mouseY = 0, selected = -1, tile = -1, face = -1;
	Cell selectionStart;
	SelectionCursor cursor;
	std::vector<Cell> selection;
	bool selecting = false;
	bool rotating = false, dragging = false, copying = false, aiming = false;
	int connectFrom = -1;
	MapBudget budget;
	int pressX = 0, pressY = 0;

	IProcess *process = nullptr;
	PuzzleCompileSteps step = PUZZLE_COMPILE_NONE;
	std::string compilePath, failedProcess;
	int errorCode = 0;
	uint64 outputBytes = 0;
	float progress = 0;
	double started = 0;
	bool publishing = false;

	void Message( const char *text );
	void Command( const char *command );
	void Event( const char *name );
	void Play( const char *sound );
	void LoadAssets();
	void UnloadAssets();
	void ClearSelection();
	void SelectAll();
	void MoveCursor( ButtonCode_t code, bool shift, bool alt );
	void RefreshIssues( bool reset );
	void Changed( bool connectionsOnly = false );
	bool ClickOption();
	bool ChangeOption( size_t index, int delta, int target = -1 );
	enum class ContextAction { Title, Issue, Undo, Redo, All, Portal, Solid, Void, Connect, Visibility, SetVisibility, Links, RemoveLink,
	                           Property, Choices, SetChoice, Timer, Delete };
	struct ContextRow
	{
		ContextAction action;
		std::wstring name, value;
		int index = -1;
		bool separator = false, disabled = false;
		int checked = -1, choice = -1;
		bool IsTimer() const { return action == ContextAction::Timer; }
		bool HasFlyout() const
		{
			return action == ContextAction::Visibility || action == ContextAction::Links || action == ContextAction::Choices;
		}
		ContextRow( ContextAction a, const std::wstring &n, const std::wstring &v ) : action(a), name(n), value(v) {}
	};
	struct Flyout
	{
		std::vector<ContextRow> rows;
		int owner = -1, pending = -1;
		double openAt = 0, hideAt = 0, shownAt = 0;
	};
	Flyout flyout;
	std::vector<ContextRow> context;
	int contextX = 0, contextY = 0;
	bool rightClick = false;
	void OpenContext();
	bool OverChrome() const;
	void ContextCommand( const ContextRow &row );
	void CloseContext() { context.clear(); flyout = Flyout(); }
	void ShowFlyout( int owner );
	int HoveredConnection() const;
	void UpdateFlyout( int hover, bool overParent, bool overChild );
	void EditPortal( Chamber::PortalEdit edit );
	void EditFace( bool expand );
	void Submit( int x, int y );
	void Action( int index );
	void LoadChrome();
	void UnloadChrome();
	void DrawChrome( int ox, int oy, int footerTop );
	void HoverChrome( int x, int y );
	bool ClickChrome();
	void CloseChrome();
	void NewChamberAction();
	void OpenChamberAction();
	int menu = -1;
	bool paletteOpen = false, palettePinned = false;
	double chromeUntil = 0;
	std::vector<int> uiTextures;
	vgui::HFont menuFont = 0, bodyFont = 0, smallFont = 0;
	int fontHeight = 0;
	int TileAt( int x, int y ) const;
	void SetPaths( const std::string &name );
	std::string UserDirectory() const;
	void RetireAutosave();
	bool Save( const std::string &path, const PuzzleFilesInfo_t &metadata, std::string *committed = nullptr );
	bool Export( const std::string &path, bool startInElevator );
	void StartCompile( bool publish );
	void StartStep( PuzzleCompileSteps next );
	void PollCompile();
	void Failed( const char *stage, int code );
};
}
