#include "puzzlemaker_internal.h"
#include "vmf.h"
#include "compileprogress.h"
#include <cstdlib>
#include <algorithm>

namespace peti
{
bool CPuzzleMaker::Export( const std::string &path, bool startInElevator )
{
	std::string vmf;
	if ( HasErrors() || !ExportVMF(chamber,catalog,info.m_bIsCoop,startInElevator,vmf) )
	{
		Message("Export failed. Check chamber geometry and item placement.");
		return false;
	}
	char dir[MAX_PATH];
	V_ExtractFilePath(path.c_str(),dir,sizeof(dir));
	fs->CreateDirHierarchy(dir,"MOD");
	CUtlBuffer buffer(vmf.data(),int(vmf.size()),CUtlBuffer::READ_ONLY);
	if ( !fs->WriteFile(path.c_str(),"MOD",buffer) )
	{
		Message(("Unable to write "+path).c_str());
		return false;
	}
	Message(("Exported "+path).c_str());
	return true;
}

void CPuzzleMaker::ExportPuzzle_Dev( const char *name )
{
	if ( !name || !*name || V_strlen(name) > 128 || strpbrk(name,"/\\:\r\n") || V_strstr(name,"..") )
	{
		Message("Invalid VMF name");
		return;
	}
	Export("../sdk_content/maps/"+std::string(name)+".vmf",true);
}

void CPuzzleMaker::CompilePuzzle() { StartCompile(false); }
void CPuzzleMaker::PublishPuzzle_Dev()
{
#ifdef NO_STEAM
	Message("Publishing requires a Steamworks build.");
#else
	StartCompile(true);
#endif
}

void CPuzzleMaker::StartCompile( bool publish )
{
	if ( IsCompiling() ) return;
	CancelCompile();
	publishing = publish;
	started = Plat_FloatTime();
	step = PUZZLE_COMPILE_EXPORT;
	if ( !info.m_strMapFileName.Length() ) SavePuzzle(true);
	if ( !info.m_strMapFileName.Length() || !processes )
	{
		Failed("EXPORT",-1);
		return;
	}
	std::string path = info.m_strMapFileName.String();
	std::replace(path.begin(),path.end(),'\\','/');
	if ( path.size() < 10 || path.compare(0,5,"maps/") || path.compare(path.size()-4,4,".bsp") ||
		path.find("..") != std::string::npos ||
		path.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-./") != std::string::npos )
	{
		Failed("EXPORT",-1);
		return;
	}
	info.m_strMapFileName = path.c_str();
	path.replace(path.size()-4,4,".vmf");
	char absolute[MAX_PATH];
	if ( !Export(path,publish) || !fs->RelativePathToFullPath(path.c_str(),"MOD",absolute,sizeof(absolute)) )
	{
		Failed("EXPORT",-1);
		return;
	}
	compilePath = absolute;
	StartStep(PUZZLE_COMPILE_VBSP);
}

static const char *StageName( PuzzleCompileSteps stage )
{
	switch ( stage )
	{
	case PUZZLE_COMPILE_VBSP: return "VBSP";
	case PUZZLE_COMPILE_VVIS: return "VVIS";
	case PUZZLE_COMPILE_VRAD: return "VRAD";
	default: return "EXPORT";
	}
}

void CPuzzleMaker::StartStep( PuzzleCompileSteps next )
{
	step = next;
	outputBytes = 0;
	progress = EstimateCompileProgress(step,outputBytes);
	const char *tool = step == PUZZLE_COMPILE_VBSP ? "vbsp" : step == PUZZLE_COMPILE_VVIS ? "vvis" : "vrad";
	char base[MAX_PATH];
	V_strncpy(base,client->GetGameDirectory(),sizeof(base));
	V_StripTrailingSlash(base);
	V_StripFilename(base);
	std::string bin = std::string(base)+"/bin/";
#ifdef OSX
	std::string exe = bin+tool+"_osx";
#elif defined( LINUX )
	std::string exe = bin+tool+"_linux";
	if ( !fs->FileExists(exe.c_str()) )
		exe = bin+"linux64/"+tool+"_linux";
	if ( !fs->FileExists(exe.c_str()) )
		exe = bin+"linux32/"+tool+"_linux";
#else
	std::string exe = bin+tool+".exe";
#endif
	if ( !fs->FileExists(exe.c_str()) )
	{
		Message(("Missing compiler "+exe).c_str());
		Failed(StageName(step),-1);
		return;
	}

	std::vector<const char *> args = { exe.c_str() };
	if ( step == PUZZLE_COMPILE_VBSP )
		args.insert(args.end(),{"-entity_limit","1750"});
	if ( step == PUZZLE_COMPILE_VRAD )
		args.insert(args.end(),{"-final","-staticproppolys","-staticproplighting","-textureshadows","-hdr"});
	args.insert(args.end(),{"-game",client->GetGameDirectory(),compilePath.c_str()});
	process = processes->StartProcess(int(args.size()),args.data(),STARTPROCESS_CONNECTSTDPIPES | STARTPROCESS_FATPIPES,base);
	if ( !process ) Failed(StageName(step),-1);
}

void CPuzzleMaker::Failed( const char *stage, int code )
{
	errorCode = code;
	failedProcess = stage;
	progress = -1;
	previewDirty = true;
	if ( step == PUZZLE_COMPILE_VBSP && code == 2 ) Message("VBSP failed. Too many entities.");
	else Message((failedProcess+" failed ("+std::to_string(code)+")").c_str());
}

void CPuzzleMaker::PollCompile()
{
	if ( !process ) return;
	IPipeRead *pipe = process->GetStdout();
	if ( pipe && pipe->GetNumBytesAvailable() )
	{
		CUtlString output;
		pipe->ReadAvailable(output,16384);
		Msg("%s",output.String());
		outputBytes += output.Length();
		progress = EstimateCompileProgress(step,outputBytes);
	}
	if ( !process->IsComplete() || (pipe && pipe->GetNumBytesAvailable() > 0) ) return;
	int result = process->GetExitCode();
	process->Release();
	process = nullptr;
	if ( result != 0 )
	{
		// In particular preserve VBSP's too-many-edicts exit code (2).
		Failed(StageName(step),result);
		return;
	}
	if ( step != PUZZLE_COMPILE_VRAD )
	{
		StartStep(PuzzleCompileSteps(int(step)+1));
		return;
	}
	if ( !fs->FileExists(info.m_strMapFileName.String(),"MOD") )
	{
		Failed("VRAD",-1);
		return;
	}
	progress = 1;
	previewDirty = false;
	chamber.compileTime = float(Plat_FloatTime()-started);
	if ( !dirty && info.m_strPuzzleFileName.Length() &&
	     !V_strnicmp(info.m_strPuzzleFileName.String(),"puzzles/",8) )
		Save(info.m_strPuzzleFileName.String(),info);
	if ( publishing )
		Command("puzzlemaker_request_publish");
	else
	{
		std::string map = info.m_strMapFileName.String();
		map = map.substr(5,map.size()-9);
#ifdef NO_STEAM
		Command(("puzzlemaker_show 0; map "+map).c_str());
#else
		Command(("puzzlemaker_show 0; puzzlemaker_switch_session "+map+(info.m_bIsCoop ? " mp" : " sp")).c_str());
#endif
	}
}

void CPuzzleMaker::CancelCompile()
{
	if ( process )
	{
		process->Abort();
		process->Release();
		process = nullptr;
		previewDirty = true;
		Msg("[PuzzleMaker] Canceled %s\n",StageName(step));
	}
	failedProcess.clear();
	errorCode = 0;
	outputBytes = 0;
	progress = 0;
	step = PUZZLE_COMPILE_NONE;
	publishing = false;
}

bool CPuzzleMaker::IsCompiling() { return process != nullptr; }

float CPuzzleMaker::GetCurrentCompileProgress( int *code, CUtlString *failed, PuzzleCompileSteps *current )
{
	PollCompile();
	if ( code ) *code = errorCode;
	if ( failed ) *failed = failedProcess.c_str();
	if ( current ) *current = step;
	return progress;
}

void CPuzzleMaker::GetTagsForCurrentPuzzle( CUtlVector<const char *> &tags )
{
	tags.RemoveAll();
	auto add = [&tags](const char *name) {
		FOR_EACH_VEC(tags,i) if ( !V_strcmp(tags[i],name) ) return;
		tags.AddToTail(name);
	};
	add(info.m_bIsCoop ? "Cooperative" : "Singleplayer");
	static const char *const cubes[] = {"Weighted Cube","Companion Cube","Reflector Cube","Edgeless Safety Cube","Franken Cube"};
	static const char *const drop[] = {"Weighted Cube Dropper","Companion Cube Dropper","Reflector Cube Dropper","Edgeless Safety Cube Dropper","Franken Cube Dropper"};
	static const char *const gel[] = {"Bounce Gel","Speed Gel","Conversion Gel","Cleansing Gel"};
	static const char *const buttons[] = {"Button","Cube Button","Sphere Button"};
	static const std::map<std::string,const char *> simple = {
		{"ITEM_TBEAM","Tractor Beam"}, {"ITEM_BUTTON_PEDESTAL","Pedestal Button"}, {"ITEM_CATAPULT","Faith Plate"},
		{"ITEM_LIGHT_BRIDGE","Light Bridge"}, {"ITEM_PISTON_PLATFORM","Piston Platform"}, {"ITEM_RAIL_PLATFORM","Rail Platform"},
		{"ITEM_PANEL_CLEAR","Glass Panel"}, {"ITEM_PANEL_ANGLED","Angled Panel"}, {"ITEM_PANEL_FLIP","Flip Panel"},
		{"ITEM_PANEL_STAIRS","Stairs"}, {"ITEM_TURRET","Turret"}
	};
	for ( const Item &item : chamber.items )
	{
		if ( !item.Active() ) continue;
		const std::string &type = item.type;
		auto prop = [&item](const char *name, int count) {
			auto found = item.properties.find(name);
			int value = found == item.properties.end() ? 0 : atoi(found->second.c_str());
			return value >= 0 && value < count ? value : 0;
		};
		auto fixed = simple.find(type);
		if ( fixed != simple.end() ) add(fixed->second);
		else if ( type == "ITEM_BUTTON_FLOOR" ) add(buttons[prop("ITEM_PROPERTY_BUTTON_TYPE",3)]);
		else if ( type == "ITEM_CUBE" ) add(cubes[prop("ITEM_PROPERTY_CUBE_TYPE",5)]);
		else if ( type == "ITEM_DROPPER_CUBE" ) add(drop[prop("ITEM_PROPERTY_CUBE_TYPE",5)]);
		else if ( type == "ITEM_PAINT_SPLAT" ) add(gel[prop("ITEM_PROPERTY_PAINT_TYPE",4)]);
		else if ( type == "ITEM_BARRIER" ) add(prop("ITEM_PROPERTY_BARRIER_TYPE",2) ? "Grating" : "Glass");
		else if ( type == "ITEM_BARRIER_HAZARD" ) add(prop("ITEM_PROPERTY_BARRIER_HAZARD_TYPE",2) ? "Laser Field" : "Fizzler");
		else if ( type.find("ITEM_LASER_EMITTER_") == 0 ) add("Laser Emitter");
		else if ( type.find("ITEM_LASER_RELAY_") == 0 ) add("Laser Relay");
		else if ( type.find("ITEM_LASER_CATCHER_") == 0 ) add("Laser Catcher");
	}
	for ( const Connection &link : chamber.connections )
		if ( link.type == "CONNECTION_TBEAM_POLARITY" ) add("Tractor Beam Polarity");
}
}
