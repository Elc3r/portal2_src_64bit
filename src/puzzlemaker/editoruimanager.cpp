#include "itemexitdoor.h"
#include "itembarrieranchor.h"
#include "itemrailplatform.h"
#include "itemangledpanel.h"
#include "puzzlemaker_internal.h"
#include "assets.h"
#include "vgui/ilocalize.h"
#include "vgui/cursor.h"
#include "tier1/convar.h"
#include <algorithm>
#include <cmath>

namespace peti
{
namespace
{
struct Caption
{
	const char *token, *fallback;
};

const Caption actions[] = {
	{ "MainMenu_Save", "Save" }, { "MainMenu_Undo_Button", "Undo" },
	{ "MainMenu_Redo_Button", "Redo" }, { "ContextMenu_connect_to", "Connect" },
	{ "MainMenu_Rebuild_Button", "Build" }, { "MainMenu_Exit_Button", "Exit" }
};
const Caption faceActions[] = {
	{ "ContextMenu_carve", "Move out" }, { "ContextMenu_extrude", "Move in" },
	{ "ContextMenu_portalable", "Portalable" }
};

std::wstring Translate( vgui::IVGUILocalize *localize, const std::string &key, const std::string &fallback )
{
	if ( localize && !key.empty() )
		if ( const wchar_t *text = localize->Find(key.c_str()) )
			if ( *text ) return text;
	wchar_t converted[512];
	V_UTF8ToUnicode(fallback.c_str(),converted,sizeof(converted));
	return converted;
}

std::wstring CaptionText( vgui::IVGUILocalize *localize, const Caption &caption )
{
	return Translate(localize,std::string("#PORTAL2_PuzzleEditor_")+caption.token,caption.fallback);
}

struct Option
{
	const char *key, *label;
	int first, last;
};

static const Option options[] = {
	{ "ITEM_PROPERTY_TIMER_DELAY", "Timer (s)", 1, 30 },
	{ "ITEM_PROPERTY_TIMER_SOUND", "Timer sound", 0, 1 },
	{ "ITEM_PROPERTY_START_ENABLED", "Start enabled", 0, 1 },
	{ "ITEM_PROPERTY_START_DEPLOYED", "Start deployed", 0, 1 },
	{ "ITEM_PROPERTY_START_REVERSED", "Start reversed", 0, 1 },
	{ "ITEM_PROPERTY_DOOR_IS_COOP", "Cooperative", 0, 1 },
	{ "ITEM_PROPERTY_COOP_EXIT_STARTS_LOCKED", "Start locked", 0, 1 },
	{ "ITEM_PROPERTY_START_OPEN", "Start open", 0, 1 },
	{ "ITEM_PROPERTY_BUTTON_TYPE", "Button type", 0, 2 },
	{ "ITEM_PROPERTY_CUBE_TYPE", "Cube type", 0, 4 },
	{ "ITEM_PROPERTY_DROPPER_ENABLED", "Dropper", 0, 1 },
	{ "ITEM_PROPERTY_AUTO_RESPAWN_CUBE", "Auto respawn", 0, 1 },
	{ "ITEM_PROPERTY_AUTO_DROP_CUBE", "Auto drop", 0, 1 },
	{ "ITEM_PROPERTY_DROPPER_FALL_STRAIGHT_DOWN", "Drop straight", 0, 1 },
	{ "ITEM_PROPERTY_PAINT_TYPE", "Gel type", 0, 3 },
	{ "ITEM_PROPERTY_PAINT_FLOW_TYPE", "Gel flow", 0, 4 },
	{ "ITEM_PROPERTY_ALLOW_STREAK_PAINT", "Allow streaks", 0, 1 },
	{ "ITEM_PROPERTY_BARRIER_TYPE", "Barrier type", 0, 1 },
	{ "ITEM_PROPERTY_BARRIER_HAZARD_TYPE", "Hazard type", 0, 1 },
	{ "ITEM_PROPERTY_PISTON_LIFT_BOTTOM_LEVEL", "Bottom level", 0, 3 },
	{ "ITEM_PROPERTY_PISTON_LIFT_TOP_LEVEL", "Top level", 1, 4 },
	{ "ITEM_PROPERTY_PISTON_LIFT_START_UP", "Start raised", 0, 1 },
	{ "ITEM_PROPERTY_ANGLED_PANEL_TYPE", "Angle", 0, 3 },
	{ "ITEM_PROPERTY_RAIL_OSCILLATE", "Oscillate", 0, 1 },
	{ "ITEM_PROPERTY_RAIL_START_ACTIVE", "Start active", 0, 1 },
	{ "ITEM_PROPERTY_PORTALABLE", "Portalable", 0, 1 },
};

static const Option railOptions[] = {
	{ nullptr, "Cross axis", 0, 1 },
	{ nullptr, "Track back", 0, Grid::MaxSize-1 },
	{ nullptr, "Track ahead", 0, Grid::MaxSize-1 }
};

static const Option barrierOptions[] = {
	{ nullptr, "Extend left", 0, Grid::MaxSize-1 },
	{ nullptr, "Extend right", 0, Grid::MaxSize-1 },
	{ nullptr, "Extend up", 0, Grid::MaxSize-1 }
};

static std::vector<const Option *> Options( const Definition &def )
{
	std::vector<const Option *> result;
	for ( const Option &option : options )
	{
		if ( def.itemClass == "ItemAngledPanel" && !V_strcmp(option.key,"ITEM_PROPERTY_PORTALABLE") ) continue;
		if ( def.defaults.count(option.key) ) result.push_back(&option);
	}
	if ( def.type == "ITEM_RAIL_PLATFORM" )
		for ( const auto &option : railOptions ) result.push_back(&option);
	if ( def.type == "ITEM_BARRIER" || def.type == "ITEM_BARRIER_HAZARD" )
	{
		result.push_back(&barrierOptions[0]);
		result.push_back(&barrierOptions[1]);
		if ( def.type == "ITEM_BARRIER" ) result.push_back(&barrierOptions[2]);
	}
	return result;
}

struct ExtentOptions
{
	Rail rail;
	Barrier barrier;
	bool isRail;

	bool Read( const Chamber &room, int index )
	{
		isRail = room.items[index].type == "ITEM_RAIL_PLATFORM";
		return isRail ? rail.Read(room,index) : barrier.Read(room,index);
	}

	int &Field( const Option &option )
	{
		if ( isRail ) return &option == railOptions ? rail.axis : &option == railOptions+1 ? rail.behind : rail.ahead;
		return &option == barrierOptions ? barrier.left : &option == barrierOptions+1 ? barrier.right : barrier.height;
	}

	bool Apply( Chamber &room, const Catalog &catalog, int index )
	{
		return isRail ? ResizeRail(room,catalog,index,rail) : ResizeBarrier(room,catalog,index,barrier);
	}
};

static int Value( const Item &item, const Definition &def, const Option &option )
{
	auto it = item.properties.find(option.key);
	std::string value = it == item.properties.end() ? def.defaults.at(option.key) : it->second;
	for ( int i = option.first; i <= option.last; ++i )
		if ( value == std::to_string(i) ) return i;
	return option.first;
}

std::wstring OptionLabel( vgui::IVGUILocalize *localize, const Option &option )
{
	if ( !option.key ) return Translate(localize,"",option.label);
	std::string suffix = option.key + (sizeof("ITEM_PROPERTY_") - 1);
	if ( suffix == "DOOR_IS_COOP" ) suffix = "coop_puzzle";
	return Translate(localize,"#PORTAL2_PuzzleEditor_ContextMenu_"+suffix,option.label);
}

std::wstring OptionValue( vgui::IVGUILocalize *localize, const Option &option, int value )
{
	// Property IDs follow editoritems.txt, not localization file order.
	static const struct Choice
	{
		const char *key, *prefix, *names[5];
	} choices[] = {
		{ "ITEM_PROPERTY_CUBE_TYPE", "cube_type_", { "standard","companion","reflective","sphere","frankenturret" } },
		{ "ITEM_PROPERTY_BUTTON_TYPE", "button_type_", { "weighted","cube","sphere" } },
		{ "ITEM_PROPERTY_PAINT_TYPE", "paint_type_", { "bounce","speed","conversion","water" } },
		{ "ITEM_PROPERTY_PAINT_FLOW_TYPE", "paint_flow_type_", { "light","medium","heavy","drip","bomb" } },
		{ "ITEM_PROPERTY_BARRIER_TYPE", "barrier_type_", { "glass","grating" } },
		{ "ITEM_PROPERTY_BARRIER_HAZARD_TYPE", "hazard_type_", { "fizzler","laserfield" } }
	};
	if ( option.key )
	{
		for ( const Choice &choice : choices )
			if ( !V_strcmp(choice.key,option.key) && size_t(value) < ARRAYSIZE(choice.names) && choice.names[value] )
				return Translate(localize,std::string("#PORTAL2_PuzzleEditor_ContextMenu_")+choice.prefix+
				                 choice.names[value],choice.names[value]);
		if ( !V_strcmp(option.key,"ITEM_PROPERTY_ANGLED_PANEL_TYPE") )
			return std::to_wstring(AngledPanelDegrees(value))+L"\u00b0";
	}
	if ( option.last == 1 ) return value ? L"[x]" : L"[ ]";
	return std::to_wstring(value);
}

const int optionHeight = 28;
int OptionWidth( int w ) { return clamp(w/3,236,336); }
}

bool CPuzzleMaker::ClickOption()
{
	if ( mouseY < 44 ) return false;
	int w,h;
	surface->GetScreenSize(w,h);
	int optionWidth = OptionWidth(w);
	int x = mouseX - (w-optionWidth-8);
	if ( x < 0 || x >= optionWidth ) return false;
	size_t index = (mouseY-44)/optionHeight;
	if ( selected < 0 )
	{
		if ( selection.empty() || index >= ARRAYSIZE(faceActions) ) return false;
		if ( index == 2 ) OnKeyCodeTyped(KEY_O);
		else EditFace(index == 0);
		return true;
	}
	const Item &item = chamber.items[selected];
	const Definition &def = catalog.at(item.type);
	auto fields = Options(def);
	if ( index >= fields.size() ) return false;
	const Option &option = *fields[index];
	ExtentOptions extents;
	if ( !option.key && !extents.Read(chamber,selected) ) { Message("Incomplete item"); return true; }
	int value = (option.key ? Value(item,def,option) : extents.Field(option)) + (x < 24 ? -1 : 1);
	if ( value > option.last ) value = option.first;
	if ( value < option.first ) value = option.last;
	Chamber next = chamber;
	if ( !option.key ) extents.Field(option) = value;
	if ( option.key ? next.SetProperty(catalog,selected,option.key,std::to_string(value)) :
	                  extents.Apply(next,catalog,selected) )
	{
		history.Record(chamber);
		chamber = std::move(next);
		if ( option.key && !V_strcmp(option.key,"ITEM_PROPERTY_DOOR_IS_COOP") )
			selected = DoorPartner(chamber,selected);
		else if ( !chamber.items[selected].Active() )
			for ( const Connection &link : chamber.connections )
				if ( link.receiver == selected && (link.type == "CONNECTION_BOX_DROPPER" || link.type == "CONNECTION_PAINT_DROPPER") )
				{
					selected = link.sender;
					break;
				}
		Changed();
	}
	else Message("Property would invalidate this item");
	return true;
}

void CPuzzleMaker::LoadAssets()
{
	if ( assets || !fs || !surface ) return;
	KeyValues::AutoDelete data("ItemData");
	if ( !data->LoadFromFile(fs,"scripts/editoritems.txt","GAME") || !ParseCatalog(*data,catalog) )
	{
		Message("Failed to load scripts/editoritems.txt");
		return;
	}
	viewport.Init(fs,materialSystem,surface);
	for ( const auto &entry : catalog )
	{
		const auto &subtypes = entry.second.subtypes;
		for ( size_t i = 0; i < subtypes.size(); ++i )
		{
			const SubType &sub = subtypes[i];
			if ( frame )
				for ( const auto &s : sub.sounds ) frame->PrecacheSound(s.second.c_str());
			if ( sub.palette.x < 0 || sub.palette.y < 0 || sub.image.empty() ) continue;
			int texture = -1;
			CUtlBuffer bytes;
			Image image;
			std::string path = "materials/puzzlemaker/"+sub.image;
			if ( fs->ReadFile(path.c_str(),"GAME",bytes) &&
			     LoadPNG(static_cast<const uint8_t *>(bytes.Base()),bytes.TellPut(),image) )
			{
				texture = surface->CreateNewTextureID(true);
				surface->DrawSetTextureRGBA(texture,image.rgba.data(),image.width,image.height);
			}
			else Warning("[PuzzleMaker] Missing palette icon %s\n",path.c_str());
			palette.push_back({entry.first,int(i),texture,sub.palette});
		}
	}
	assets = true;
	Msg("[PuzzleMaker] %zu item definitions, %zu palette slots\n",catalog.size(),palette.size());
}

void CPuzzleMaker::UnloadAssets()
{
	if ( !assets ) return;
	for ( const Tile &t : palette )
		if ( t.texture >= 0 ) surface->DestroyTextureID(t.texture);
	palette.clear();
	viewport.Shutdown();
	assets = false;
	ClearSelection();
}

int CPuzzleMaker::TileSize() const
{
	int w,h;
	surface->GetScreenSize(w,h);
	return MAX(16,MIN(72,MIN((h-84)/8,w/19)));
}

int CPuzzleMaker::TileAt( int x, int y ) const
{
	int size = TileSize();
	if ( x >= 8 && y >= 46 )
		for ( size_t i = 0; i < palette.size(); ++i )
			if ( palette[i].position == Cell((x-8)/size,(y-46)/size,0) )
				return int(i);
	return -1;
}

void CPuzzleMaker::RenderPuzzleMakerUI( int ox, int oy )
{
	if ( !assets || !screenshot.empty() ) return;
	int w,h;
	surface->GetScreenSize(w,h);
	if ( !font || surface->GetFontTall(font) <= 0 )
	{
		font = surface->CreateFont();
		surface->SetFontGlyphSet(font,"Arial",clamp(h/36,13,20),500,0,0,vgui::ISurface::FONTFLAG_ANTIALIAS);
	}
	auto rect = [&]( int x, int y, int width, int height, Color color ) {
		surface->DrawSetColor(color);
		surface->DrawFilledRect(ox+x,oy+y,ox+x+width,oy+y+height);
	};
	auto width = [&]( const std::wstring &text ) {
		int wide,tall;
		surface->GetTextSize(font,text.c_str(),wide,tall);
		return wide;
	};
	auto label = [&]( int x, int y, int available, const std::wstring &text ) {
		if ( !font || text.empty() || available <= 0 ) return;
		surface->DrawSetTextFont(font);
		surface->DrawSetTextColor(Color(238,246,250,255));
		surface->DrawSetTextPos(ox+x,oy+y);
		if ( width(text) <= available ) { surface->DrawUnicodeString(text.c_str()); return; }
		size_t lo = 0, hi = text.size();
		while ( hi-lo > 1 )
		{
			size_t mid = (lo+hi)/2;
			if ( width(text.substr(0,mid)+L"...") <= available ) lo = mid;
			else hi = mid;
		}
		if ( sizeof(wchar_t) == 2 && lo && (text[lo-1] & 0xfc00) == 0xd800 ) --lo;
		surface->DrawUnicodeString((text.substr(0,lo)+L"...").c_str());
	};
	const int optionWidth = OptionWidth(w);
	const Color ink(22,33,42,235), blue(49,163,221,255), orange(255,154,54,255);
	int size = TileSize();
	rect(0,0,w,36,ink);
	for ( int i = 0; i < 6; ++i )
	{
		if ( (mouseX >= 0 && mouseY >= 0 && mouseY < 36 && mouseX*6/w == i) || (i == 3 && connectFrom >= 0) )
			rect(i*w/6,0,w/6,36,blue);
		label(i*w/6+8,9,w/6-14,CaptionText(localize,actions[i]));
	}
	int hover = TileAt(mouseX,mouseY);
	rect(6,44,size*4+4,size*8+4,ink);
	for ( size_t i = 0; i < palette.size(); ++i )
	{
		auto &t = palette[i];
		int x = 8+t.position.x*size, y = 46+t.position.y*size;
		rect(x,y,size-1,size-1,tile == int(i) ? orange : hover == int(i) ? blue : Color(209,222,228,255));
		if ( t.texture >= 0 )
		{
			surface->DrawSetColor(255,255,255,255);
			surface->DrawSetTexture(t.texture);
			surface->DrawTexturedRect(ox+x+2,oy+y+2,ox+x+size-3,oy+y+size-3);
		}
	}
	if ( selected >= 0 )
	{
		const Item &item = chamber.items[selected];
		const Definition &def = catalog.at(item.type);
		int x = w-optionWidth-8, y = 44;
		ExtentOptions extents = {};
		if ( item.type == "ITEM_RAIL_PLATFORM" || IsBarrier(item) ) extents.Read(chamber,selected);
		for ( const Option *option : Options(def) )
		{
			bool over = mouseX >= x && mouseX < x+optionWidth && mouseY >= y && mouseY < y+optionHeight;
			rect(x,y,optionWidth,optionHeight-1,over ? blue : ink);
			int value = option->key ? Value(item,def,*option) : extents.Field(*option);
			std::wstring text = OptionValue(localize,*option,value);
			int valueWidth = MIN(width(text),optionWidth/2-18);
			label(x+8,y+5,14,L"-");
			label(x+23,y+5,optionWidth-54-valueWidth,OptionLabel(localize,*option));
			label(x+optionWidth-23-valueWidth,y+5,valueWidth,text);
			label(x+optionWidth-15,y+5,14,L"+");
			y += optionHeight;
		}
	}
	else if ( !selection.empty() )
	{
		int x = w-optionWidth-8, y = 44;
		const wchar_t *keys[] = { L"-",L"+",L"O" };
		int index = 0;
		for ( const Caption &action : faceActions )
		{
			bool over = mouseX >= x && mouseX < x+optionWidth && mouseY >= y && mouseY < y+optionHeight;
			rect(x,y,optionWidth,optionHeight-1,over ? blue : ink);
			label(x+10,y+5,optionWidth-36,CaptionText(localize,action));
			label(x+optionWidth-18,y+5,16,keys[index++]);
			y += optionHeight;
		}
	}
	rect(0,h-30,w,30,ink);
	ConVar *bar = cvars ? cvars->FindVar("puzzlemaker_enable_budget_bar") : nullptr;
	ConVar *numbers = cvars ? cvars->FindVar("puzzlemaker_show_budget_numbers") : nullptr;
	const bool showBar = bar && bar->GetBool(), showNumbers = numbers && numbers->GetBool();
	if ( (showBar || showNumbers) && budget.progress < 0 ) budget = chamber.MeasureBudget(catalog);
	if ( showBar )
	{
		rect(0,h-34,w,4,ink);
		const Color fill = budget.peak > 1 ? Color(235,65,57,255) : budget.peak > 0.7f ? orange : blue;
		rect(0,h-34,int(w*MIN(1.0f,budget.progress)),4,fill);
	}
	if ( showNumbers )
	{
		// The diagnostic labels are normalized fractions, including the
		// unweighted average and the weighted progress used by the bar.
		const char *names[] = { "Edict", "Brush", "BrushSide", "Overlay", "Average", "Progress" };
		const int row = surface->GetFontTall(font)+4;
		const int top = h-34-2*row;
		rect(0,top,w,2*row,ink);
		for ( int i = 0; i < 6; ++i )
		{
			float value = i < 4 ? budget.fractions[i] : i == 4 ? budget.mean : budget.progress;
			char text[64];
			V_snprintf(text,sizeof(text),"%s: %g",names[i],value);
			label(10+(i%3)*w/3,top+2+(i/3)*row,w/3-14,Translate(localize,"",text));
		}
	}
	std::wstring hint = CaptionText(localize,{"Hint_Edit_26","Right drag to orbit"});
	if ( selected >= 0 )
	{
		const Item &item = chamber.items[selected];
		const auto &def = catalog.at(item.type);
		const SubType *sub = item.Variant(def);
		hint = Translate(localize,sub ? "#"+sub->name : "",def.type);
		if ( def.copyable ) hint += L"   |   "+CaptionText(localize,{"Hint_Edit_12","Ctrl-drag to duplicate"});
		else if ( !def.inputs.empty() ) hint += L"   |   "+CaptionText(localize,{"Hint_Edit_35","K to connect"});
	}
	if ( !selection.empty() )
		hint = std::to_wstring(selection.size())+L"   |   "+CaptionText(localize,{"Hint_Edit_17","Double-click for a connected surface"});
	if ( hover >= 0 || tile >= 0 )
	{
		const Tile &t = palette[hover >= 0 ? hover : tile];
		hint = Translate(localize,"#"+catalog.at(t.type).subtypes[t.subtype].tooltip,t.type);
	}
	if ( connectFrom >= 0 )
		hint = CaptionText(localize,actions[3])+L"   |   Shift   "+CaptionText(localize,{"ContextMenu_polarity","Polarity"});
	if ( Plat_FloatTime() < statusUntil ) hint = Translate(localize,"",status);
	if ( IsCompiling() )
	{
		const char *stage = step == PUZZLE_COMPILE_VBSP ? "VBSP" : step == PUZZLE_COMPILE_VVIS ? "VVIS" : "VRAD";
		hint = Translate(localize,"",stage)+L"  "+std::to_wstring(int(progress*100))+L"%    Esc";
	}
	label(10,h-24,w-20,hint);
}

void CPuzzleMaker::ClearSelection()
{
	connectFrom = selected = tile = face = -1;
	selection.clear();
	cursor.Clear();
	selecting = dragging = rotating = copying = false;
}

void CPuzzleMaker::MoveCursor( ButtonCode_t code, bool shift, bool alt )
{
	if ( !cursor.Valid() ) return;
	float yaw, pitch;
	viewport.CameraAngles(yaw,pitch);
	const float azimuth = OriginalAzimuth(yaw);
	const Cell size = chamber.grid.Size();
	bool moved = false;
	if ( code == KEY_LEFT ) moved = cursor.Nudge(NudgeLeftDelta(azimuth),size,shift,alt);
	else if ( code == KEY_RIGHT ) moved = cursor.Nudge(NudgeRightDelta(azimuth),size,shift,alt);
	else if ( code == KEY_UP ) moved = cursor.Nudge(NudgeTopDelta(azimuth,pitch),size,shift,alt);
	else if ( code == KEY_DOWN ) moved = cursor.Nudge(NudgeBottomDelta(azimuth,pitch),size,shift,alt);
	else if ( code == KEY_PAGEUP ) moved = cursor.NudgeDepth(NudgeInDelta(azimuth,pitch),size,shift);
	else if ( code == KEY_PAGEDOWN ) moved = cursor.NudgeDepth(NudgeOutDelta(azimuth,pitch),size,shift);
	if ( !moved ) return;
	selecting = false;
	selected = -1;
	face = cursor.face;
	selectionStart = cursor.start;
	selection = cursor.SurfaceCells(chamber.grid);
}

void CPuzzleMaker::Changed()
{
	confirmQuitUntil = 0;
	dirty = previewDirty = true;
	info.m_bIsCoop = chamber.Cooperative();
	viewport.InvalidateRoutes();
	budget.progress = -1;
	statusUntil = 0;
}

void CPuzzleMaker::Action( int index )
{
	switch ( index )
	{
	case 0:
#ifdef NO_STEAM
		SavePuzzle(false);
#else
		Command("puzzlemaker_save_chamber");
#endif
		break;
	case 1:
	case 2:
		if ( index == 1 ? history.Undo(chamber) : history.Redo(chamber) )
		{
			ClearSelection();
			Changed();
		}
		break;
	case 3:
		if ( selected < 0 ) Message("Select a sender first");
		else { connectFrom = selected; statusUntil = 0; }
		break;
	case 4:
#ifdef NO_STEAM
		CompilePuzzle();
#else
		Command("puzzlemaker_compile_and_preview");
#endif
		break;
	case 5:
		if ( RequestQuitGame(PUZZLEMAKER_QUIT_TO_MAINMENU) )
		{
			SetActive(false);
			Command("puzzlemaker_show 0; gameui_activate");
		}
		break;
	}
}

void CPuzzleMaker::EditFace( bool expand )
{
	Cell anchor = selection.empty() ? Cell() : selection.front();
	Chamber next = chamber;
	if ( !next.EditFaces(catalog,selection,face,expand) )
	{
		Message("Check wall selection, attached items and chamber size");
		return;
	}
	if ( cursor.Valid() && !selection.empty() )
	{
		cursor.Shift({selection.front().x-anchor.x,selection.front().y-anchor.y,selection.front().z-anchor.z});
		selectionStart = cursor.start;
	}
	history.Record(chamber);
	chamber = std::move(next);
	Changed();
}

void CPuzzleMaker::Submit( int x, int y )
{
	int hit;
	Cell pos;
	int side;
	if ( TileAt(x,y) >= 0 || !viewport.Pick(x,y,pos,side,hit) || side < 0 ) return;
	if ( tile < 0 && !dragging && !copying ) return;
	const Cell angles[] = { {-90,180,0},{-90,-90,0},{0,0,0},{-90,0,0},{-90,90,0},{0,180,180} };
	Chamber next = chamber;
	Item item;
	int moving = -1;
	if ( tile >= 0 )
	{
		const Tile &t = palette[tile];
		item.type = t.type;
		const Definition &def = catalog.at(t.type);
		if ( !def.subTypeProperty.empty() ) item.properties[def.subTypeProperty] = std::to_string(t.subtype);
	}
	else if ( selected >= 0 )
	{
		item = chamber.items[selected];
		if ( !copying ) moving = selected;
	}
	else return;
	item.pos = pos;
	item.angles = angles[side];
	if ( !(copying ? next.Copy(catalog,selected,pos,&item.angles) : next.Place(catalog,item,moving)) )
	{
		Message("Item cannot be placed here");
		return;
	}
	selected = moving >= 0 ? moving : int(chamber.items.size());
	history.Record(chamber);
	chamber = std::move(next);
	if ( const SubType *sub = item.Variant(catalog.at(item.type)) )
	{
		const auto &sounds = sub->sounds;
		auto s = sounds.find("SOUND_CREATED");
		if ( s != sounds.end() ) Play(s->second.c_str());
	}
	tile = face = -1;
	selection.clear();
	cursor.Clear();
	copying = false;
	Changed();
}

void CPuzzleMaker::OnCursorMoved( int x, int y )
{
	if ( rotating )
	{
		if ( input->IsKeyDown(KEY_LSHIFT) || input->IsKeyDown(KEY_RSHIFT) ) viewport.Pan(x-mouseX,y-mouseY);
		else viewport.Orbit(x-mouseX,y-mouseY);
	}
	mouseX = x;
	mouseY = y;
	if ( selecting )
	{
		Cell end;
		int side,hit;
		if ( viewport.Pick(x,y,end,side,hit) && side == face )
		{
			auto rectangle = chamber.grid.SelectFaces(selectionStart,end,face,false);
			if ( !rectangle.empty() )
			{
				selection.swap(rectangle);
				cursor.Set(selectionStart,end,face);
			}
		}
	}
	if ( frame ) frame->SetCursor(rotating ? vgui::dc_sizeall : TileAt(x,y) >= 0 ? vgui::dc_hand :
		tile >= 0 || connectFrom >= 0 ? vgui::dc_crosshair : vgui::dc_arrow);
}

void CPuzzleMaker::OnMousePressed( ButtonCode_t code )
{
	if ( !visible || !assets || IsCompiling() ) return;
	if ( code == MOUSE_WHEEL_UP || code == MOUSE_WHEEL_DOWN )
	{
		OnMouseWheeled(code == MOUSE_WHEEL_UP ? 1 : -1);
		return;
	}
	if ( code == MOUSE_RIGHT || code == MOUSE_MIDDLE ) { rotating = true; return; }
	if ( code != MOUSE_LEFT ) return;
	pressX = mouseX;
	pressY = mouseY;
	if ( mouseY >= 0 && mouseY < 36 )
	{
		int w,h;
		surface->GetScreenSize(w,h);
		if ( mouseX >= 0 && mouseX < w ) Action(mouseX*6/w);
		return;
	}
	if ( ClickOption() ) return;
	int slot = TileAt(mouseX,mouseY);
	if ( slot >= 0 ) { ClearSelection(); tile = slot; dragging = true; return; }
	if ( tile >= 0 || copying ) { dragging = true; return; }
	int hit;
	selection.clear();
	selecting = false;
	if ( !viewport.Pick(mouseX,mouseY,selectionStart,face,hit) ) { ClearSelection(); return; }
	if ( hit >= 0 )
	{
		face = -1;
		cursor.Clear();
	}
	else
	{
		selection = chamber.grid.SelectFaces(selectionStart,selectionStart,face,false);
		selecting = !selection.empty();
		if ( selecting ) cursor.Set(selectionStart,selectionStart,face);
		else { face = -1; cursor.Clear(); }
	}
	if ( connectFrom >= 0 && hit >= 0 )
	{
		Chamber next = chamber;
		const char *kind = (input->IsKeyDown(KEY_LSHIFT) || input->IsKeyDown(KEY_RSHIFT)) ? "CONNECTION_TBEAM_POLARITY" : "CONNECTION_STANDARD";
		if ( next.Disconnect(connectFrom,hit,kind) || next.Connect(catalog,connectFrom,hit,kind) )
		{
			history.Record(chamber);
			chamber = std::move(next);
			Changed();
			Play("P2Editor.ConnectItems");
		}
		else Message("Invalid connection");
		connectFrom = -1;
		return;
	}
	selected = hit;
	dragging = selected >= 0;
	if ( dragging && (input->IsKeyDown(KEY_LCONTROL) || input->IsKeyDown(KEY_RCONTROL) ||
	                   input->IsKeyDown(KEY_LWIN) || input->IsKeyDown(KEY_RWIN)) )
	{
		copying = catalog.at(chamber.items[selected].type).copyable;
		if ( !copying ) { dragging = false; Message("This item cannot be copied"); }
	}
}

void CPuzzleMaker::OnMouseReleased( ButtonCode_t code )
{
	if ( code == MOUSE_LEFT ) selecting = false;
	if ( code == MOUSE_LEFT && dragging )
	{
		if ( tile >= 0 || copying || abs(mouseX-pressX)+abs(mouseY-pressY) > 4 ) Submit(mouseX,mouseY);
		dragging = false;
	}
	if ( code == MOUSE_RIGHT || code == MOUSE_MIDDLE ) rotating = false;
}

void CPuzzleMaker::OnMouseDoublePressed( ButtonCode_t code )
{
	if ( mouseY < 36 || TileAt(mouseX,mouseY) >= 0 ) return;
	OnMousePressed(code);
	if ( code == MOUSE_LEFT && selecting )
	{
		selecting = false;
		selection = chamber.grid.SelectFaces(selectionStart,selectionStart,face,true);
		if ( !selection.empty() )
		{
			Cell lo = selection.front(), hi = selection.front();
			for ( Cell p : selection )
			{
				lo.x = std::min(lo.x,p.x); lo.y = std::min(lo.y,p.y); lo.z = std::min(lo.z,p.z);
				hi.x = std::max(hi.x,p.x); hi.y = std::max(hi.y,p.y); hi.z = std::max(hi.z,p.z);
			}
			cursor.Set(lo,hi,face);
			selectionStart = lo;
		}
		else { face = -1; cursor.Clear(); }
	}
}

void CPuzzleMaker::OnMouseWheeled( int delta )
{
	if ( !visible || !assets || IsCompiling() ) return;
	ConVar *mode = cvars ? cvars->FindVar("puzzlemaker_zoom_to_mouse") : nullptr;
	bool control = input->IsKeyDown(KEY_LCONTROL) || input->IsKeyDown(KEY_RCONTROL)
		|| input->IsKeyDown(KEY_LWIN) || input->IsKeyDown(KEY_RWIN);
	viewport.Zoom(delta,mouseX,mouseY,mode ? mode->GetInt() : 1,control);
}

void CPuzzleMaker::OnKeyCodeTyped( ButtonCode_t code )
{
	if ( !visible || !assets ) return;
	if ( code == KEY_ESCAPE || code == STEAMCONTROLLER_B || code == KEY_XBUTTON_B )
	{
		if ( IsCompiling() ) CancelCompile();
		else if ( selected >= 0 || tile >= 0 || face >= 0 ) ClearSelection();
		else Command("gameui_activate");
		return;
	}
	if ( IsCompiling() ) return;
	bool ctrl = input->IsKeyDown(KEY_LCONTROL) || input->IsKeyDown(KEY_RCONTROL);
	// Both ELF 0x104210 and Mach-O 0xfd790 use the Control mask for Meta.
	ctrl |= input->IsKeyDown(KEY_LWIN) || input->IsKeyDown(KEY_RWIN);
	// Default binding constructors at ELF 0x44370 and Mach-O 0xe81d0.
	bool shift = input->IsKeyDown(KEY_LSHIFT) || input->IsKeyDown(KEY_RSHIFT);
	bool alt = input->IsKeyDown(KEY_LALT) || input->IsKeyDown(KEY_RALT);
	if ( code == KEY_S && ctrl && shift ) SavePuzzle(true);
	else if ( code == KEY_S && ctrl ) Action(0);
	else if ( code == KEY_Z && ctrl ) Action(shift ? 2 : 1);
	else if ( code == KEY_Y && ctrl ) Action(2);
	else if ( code == KEY_N && ctrl )
	{
#ifdef NO_STEAM
		if ( !dirty ) NewPuzzle(false);
		else Message("Save the current chamber before starting another");
#else
		Command("puzzlemaker_new_chamber");
#endif
	}
	else if ( code == KEY_O && ctrl )
	{
#ifdef NO_STEAM
		Message("Open a local chamber with puzzlemaker_load_dev in the console");
#else
		Command("puzzlemaker_open_chamber");
#endif
	}
	else if ( (code == KEY_C || (code == KEY_D && ctrl)) && selected >= 0 )
	{
		copying = catalog.at(chamber.items[selected].type).copyable;
		Message(copying ? "Select a destination" : "This item cannot be copied");
	}
	else if ( code == KEY_K || code == KEY_PAD_MULTIPLY || (code == KEY_8 && shift) || code == STEAMCONTROLLER_Y || code == KEY_XBUTTON_Y ) Action(3);
	else if ( code == KEY_F9 && shift )
	{
		ConVar *var = cvars ? cvars->FindVar("puzzlemaker_shadows") : nullptr;
		if ( var ) var->SetValue(!var->GetBool());
	}
	else if ( code == KEY_F9 || code == STEAMCONTROLLER_START || code == KEY_XBUTTON_START ) Action(4);
	else if ( code == KEY_Q && ctrl )
	{
		if ( CanQuitGame() || Plat_FloatTime() < confirmQuitUntil ) QuitGame();
		else RequestQuitGame(PUZZLEMAKER_QUIT_APPLICATION);
	}
	else if ( (code == KEY_DELETE || code == KEY_BACKSPACE) && selected >= 0 )
	{
		Chamber next = chamber;
		if ( next.Remove(selected) )
		{
			history.Record(chamber);
			chamber = std::move(next);
			ClearSelection();
			Changed();
		}
	}
	else if ( code == KEY_TAB )
	{
		// switch_to_game_view (Mach-O 0x12d7b1, Linux 0x125820): cancel current action and hide editor.
		ClearSelection();
		Command("puzzlemaker_show 0");
	}
	else if ( code == KEY_F11 )
	{
		// The original export_again action cancels the edit and warns
		// without starting a compile (ELF 0x1257f0, Mach-O 0x12d6d5).
		ClearSelection();
		Warning("[PuzzleMaker] F11 export is unavailable. Use puzzlemaker_export <name> for a VMF.\n");
	}
	else if ( code == KEY_LEFT || code == KEY_RIGHT || code == KEY_UP || code == KEY_DOWN ||
	          code == KEY_PAGEUP || code == KEY_PAGEDOWN )
	{
		// Actions 22-27 (Mach-O 0x12d9af..0x12dab8, ELF 0x137940..0x137a64).
		// Zero-modifier fallback at Mach-O 0xe8135 dispatches regardless of Ctrl.
		MoveCursor(code,shift,alt);
	}
	else if ( ctrl ) return;
	else if ( code == KEY_HOME || code == KEY_H ) viewport.ResetCamera();
	else if ( code == KEY_W ) viewport.Pan(0,16);
	else if ( code == KEY_S ) viewport.Pan(0,-16);
	else if ( code == KEY_A ) viewport.Pan(16,0);
	else if ( code == KEY_D ) viewport.Pan(-16,0);
	else if ( code == KEY_Q ) viewport.Orbit(-12,0);
	else if ( code == KEY_E ) viewport.Orbit(12,0);
	else if ( code == KEY_F ) viewport.Orbit(0,12);
	else if ( code == KEY_R && !shift ) viewport.Orbit(0,-12);
	else if ( code == KEY_R && selected >= 0 )
	{
		Item item = chamber.items[selected];
		if ( !RotateOnSurface(item) ) return;
		Chamber next = chamber;
		if ( next.Place(catalog,item,selected) )
		{
			history.Record(chamber);
			chamber = std::move(next);
			Changed();
		}
	}
	else if ( (code == KEY_P || code == KEY_O || code == KEY_LBRACKET || code == KEY_RBRACKET) && face >= 0 )
	{
		Chamber next = chamber;
		using Edit = Chamber::PortalEdit;
		Edit edit = code == KEY_LBRACKET ? Edit::Enable : code == KEY_RBRACKET ? Edit::Disable :
		            code == KEY_O || shift ? Edit::Invert : Edit::Toggle;
		if ( next.EditPortalability(selection,face,edit) )
		{
			history.Record(chamber);
			chamber = std::move(next);
			Changed();
		}
		else Message("This surface cannot change portalability");
	}
	// SelectionSolid and SelectionVoid (Mach-O 0x12e1a0 and 0x12e240).
	else if ( code == KEY_EQUAL || code == KEY_PAD_PLUS || code == KEY_PAD_ENTER ) EditFace(false);
	else if ( code == KEY_MINUS || code == KEY_PAD_MINUS ) EditFace(true);
	else if ( code == STEAMCONTROLLER_A || code == KEY_XBUTTON_A ) OnMousePressed(MOUSE_LEFT);
	else if ( code == STEAMCONTROLLER_DPAD_UP || code == KEY_XBUTTON_UP ) viewport.Orbit(0,-12);
	else if ( code == STEAMCONTROLLER_DPAD_DOWN || code == KEY_XBUTTON_DOWN ) viewport.Orbit(0,12);
	else if ( code == STEAMCONTROLLER_DPAD_LEFT || code == KEY_XBUTTON_LEFT ) viewport.Orbit(-12,0);
	else if ( code == STEAMCONTROLLER_DPAD_RIGHT || code == KEY_XBUTTON_RIGHT ) viewport.Orbit(12,0);
}

void CPuzzleMaker::OnKeyCodeReleased( ButtonCode_t code )
{
	if ( code == STEAMCONTROLLER_A || code == KEY_XBUTTON_A ) OnMouseReleased(MOUSE_LEFT);
}
}
