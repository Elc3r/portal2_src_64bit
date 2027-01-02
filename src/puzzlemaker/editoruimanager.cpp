#include "itemexitdoor.h"
#include "itembarrieranchor.h"
#include "itemrailplatform.h"
#include "itemangledpanel.h"
#include "itemcatapult.h"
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
	{ "ITEM_PROPERTY_TIMER_DELAY", "Timer (s)", 0, 30 },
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
struct OptionLayout
{
	int width, left, top;
	OptionLayout( int w, int h )
		: width(clamp(w/3,236,336)), left(w-width-EditorFrameInset(h)-8),
		  top(MAX(44,EditorBarHeight(h)+8)) {}
};
}

bool CPuzzleMaker::ClickOption()
{
	int w,h;
	surface->GetScreenSize(w,h);
	const OptionLayout layout(w,h);
	int x = mouseX - layout.left;
	if ( x < 0 || x >= layout.width || mouseY < layout.top ) return false;
	size_t index = (mouseY-layout.top)/optionHeight;
	if ( selected < 0 )
	{
		if ( selection.empty() || index >= ARRAYSIZE(faceActions) ) return false;
		if ( index == 2 ) OnKeyCodeTyped(KEY_O);
		else EditFace(index == 0);
		return true;
	}
	return ChangeOption(index,x < 24 ? -1 : 1);
}

bool CPuzzleMaker::ChangeOption( size_t index, int delta, int target )
{
	if ( selected < 0 || size_t(selected) >= chamber.items.size() ) return false;
	const Item &item = chamber.items[selected];
	const Definition &def = catalog.at(item.type);
	auto fields = Options(def);
	if ( index >= fields.size() ) return false;
	const Option &option = *fields[index];
	ExtentOptions extents;
	if ( !option.key && !extents.Read(chamber,selected) ) { Message("Incomplete item"); return true; }
	const int current = option.key ? Value(item,def,option) : extents.Field(option);
	const bool timer = option.key && !V_strcmp(option.key,"ITEM_PROPERTY_TIMER_DELAY");
	int value = current + delta;
	if ( target >= 0 )
	{
		if ( !option.key || target < option.first || target > option.last ) return false;
		value = target;
	}
	else if ( timer )
	{
		// CEditorUITimerItem::ButtonClicked (ELF 0xb7450). Zero disables the timer.
		Play(delta > 0 ? "P2Editor.MenuIncrement" : "P2Editor.MenuDecrement");
		if ( delta > 0 ) value = current == 0 ? 3 : MIN(current+1,option.last);
		else value = current <= 2 ? current : current == 3 ? 0 : current-1;
	}
	else
	{
		if ( value > option.last ) value = option.first;
		if ( value < option.first ) value = option.last;
	}
	if ( target >= 0 )
	{
		// FlyoutMenuItemCallback (Mach-O 0x63220). Panel angles decrease with the index.
		if ( !V_strcmp(option.key,"ITEM_PROPERTY_ANGLED_PANEL_TYPE") )
			Play(current < value ? "P2Editor.LowerPanel" : "P2Editor.RaisePanel");
		else Play("P2Editor.MenuFocus");
	}
	if ( current == value ) return true;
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
		if ( timer )
			for ( auto &row : context )
				if ( row.IsTimer() ) row.choice = value;
	}
	else Message("Property would invalidate this item");
	return true;
}

// ShowContextMenu (ELF 0xac6e0, Mach-O 0x71110). A picked item and
// its support share a menu, with the item section above the surface.
void CPuzzleMaker::OpenContext()
{
	if ( OverChrome() ) return;
	contextX = mouseX;
	contextY = mouseY;
	statusUntil = 0;
	auto add = [&]( ContextAction action, Caption caption, const wchar_t *key = L"" ) -> ContextRow & {
		context.emplace_back(action,CaptionText(localize,caption),key);
		return context.back();
	};
	Cell pos, lo, hi;
	int side, hit;
	if ( !viewport.Pick(mouseX,mouseY,pos,side,hit) )
	{
		ClearSelection();
		add(ContextAction::Title,{"ContextMenu_chamber","Chamber"});
		add(ContextAction::Undo,{"ContextMenu_undo","Undo"},L"Ctrl+Z").disabled = !history.CanUndo();
		add(ContextAction::Redo,{"ContextMenu_redo","Redo"},L"Ctrl+Shift+Z").disabled = !history.CanRedo();
		add(ContextAction::All,{"ContextMenu_select_all","Select all"},L"Ctrl+A").separator = true;
		return;
	}
	hit = chamber.PreferUnwiredDuplicate(hit);
	const bool volume = cursor.VolumeBounds(lo,hi) && pos.Inside(lo,hi);
	if ( !volume && (hit >= 0 || side != face ||
	     std::find(selection.begin(),selection.end(),pos) == selection.end()) )
	{
		ClearSelection();
		selected = hit;
		if ( chamber.grid.Exposed(pos,side) )
		{
			face = side;
			selectionStart = pos;
			cursor.Set(pos,pos,side);
			selection.push_back(pos);
		}
	}
	if ( selected >= 0 && size_t(selected) < chamber.items.size() )
	{
		const Item &item = chamber.items[selected];
		const Definition &def = catalog.at(item.type);
		add(ContextAction::Title,{"ContextMenu_item","Item"});
		const uint32_t issues = size_t(selected) < itemIssues.size() ? itemIssues[selected] : 0;
		auto issue = [&]( ItemIssue flag, Caption caption ) {
			if ( issues & flag ) add(ContextAction::Issue,caption).disabled = true;
		};
		issue(InvalidPosition,{"ContextMenu_error_invalid_position","Invalid position"});
		issue(Submerged,{"ContextMenu_error_submerged_in_goo","Submerged in goo"});
		issue(Misaligned,{"ContextMenu_error_item_not_aligned","Item not aligned"});
		issue(NoConnections,{"ContextMenu_error_no_connections","Connection missing"});
		if ( def.inputs.count("CONNECTION_STANDARD") || def.outputs.count("CONNECTION_STANDARD") )
		{
			int inputs = 0, outputs = 0;
			for ( const Connection &link : chamber.connections )
				if ( link.UserLink(selected) ) (link.sender == selected ? outputs : inputs)++;
			int limit = def.points.empty() ? 8 : MIN(8,int(def.points.size()));
			add(ContextAction::Connect,{"ContextMenu_connect_to","Connect to..."},L"K").disabled =
				(!def.inputs.count("CONNECTION_STANDARD") || inputs >= limit) &&
				(!def.outputs.count("CONNECTION_STANDARD") || outputs >= limit);
			add(ContextAction::Visibility,{"ContextMenu_connection_visibility","Connection visibility"},L">");
			if ( inputs || outputs ) add(ContextAction::Links,{"ContextMenu_remove_connections","Remove connections"},L">");
		}
		const auto fields = Options(def);
		bool firstProperty = true;
		for ( size_t i = 0; i < fields.size(); ++i )
		{
			const Option &option = *fields[i];
			// These controls belong to the separate handle/advanced panel.
			if ( !option.key || !V_strcmp(option.key,"ITEM_PROPERTY_TIMER_SOUND") ||
			     !V_strcmp(option.key,"ITEM_PROPERTY_DROPPER_FALL_STRAIGHT_DOWN") ||
			     !V_strncmp(option.key,"ITEM_PROPERTY_PISTON_LIFT_",26) ) continue;
			int value = Value(item,def,option);
			const bool timer = !V_strcmp(option.key,"ITEM_PROPERTY_TIMER_DELAY");
			const bool choices = !timer && (option.last > 1 || !V_strcmp(option.key,"ITEM_PROPERTY_BARRIER_TYPE") ||
			                       !V_strcmp(option.key,"ITEM_PROPERTY_BARRIER_HAZARD_TYPE"));
			ContextAction action = timer ? ContextAction::Timer : choices ? ContextAction::Choices : ContextAction::Property;
			context.emplace_back(action,OptionLabel(localize,option),choices ? L">" : L"");
			ContextRow &row = context.back();
			row.index = int(i);
			row.separator = firstProperty && context.size() > 2;
			firstProperty = false;
			if ( timer ) row.choice = value;
			else if ( !choices ) row.checked = value;
		}
		ContextRow &remove = add(ContextAction::Delete,{"ContextMenu_delete_item","Delete item"},L"Del");
		remove.disabled = !item.deletable || !def.deletable;
		remove.separator = context.size() > 2;
	}
	else if ( volume )
	{
		int count = 0;
		bool canDelete = false;
		for ( const Item &item : chamber.items )
		{
			const Definition &def = catalog.at(item.type);
			if ( def.pseudoHandle || !item.Active() || !item.AnchorIn(def,lo,hi) ) continue;
			++count;
			canDelete |= item.deletable && def.deletable;
		}
		if ( count > 0 )
		{
			if ( count == 1 ) add(ContextAction::Title,{"ContextMenu_item","Item"});
			else context.emplace_back(ContextAction::Title,std::to_wstring(count)+L" "+
			                          CaptionText(localize,{"ContextMenu_items","Items"}),L"");
			add(ContextAction::Delete,count == 1 ? Caption{"ContextMenu_delete_item","Delete item"} :
			    Caption{"ContextMenu_delete_items","Delete items"},L"Del").disabled = !canDelete;
		}
	}
	if ( !volume && selection.empty() ) return;
	add(ContextAction::Title,volume ? Caption{"ContextMenu_volume","Volume"} : Caption{"ContextMenu_surface","Surface"});
	bool white = false, black = false;
	auto sample = [&]( Cell p, int f ) { (chamber.grid.Portal(p,f) ? white : black) = true; };
	bool blocked = false;
	if ( volume )
	{
		blocked = lo == Cell() && hi + Cell(1,1,1) == chamber.grid.Size();
		for ( int z = lo.z; z <= hi.z; ++z )
			for ( int y = lo.y; y <= hi.y; ++y )
				for ( int x = lo.x; x <= hi.x; ++x )
					for ( int f = 0; f < 6; ++f ) sample({x,y,z},f);
	}
	else for ( Cell p : selection )
	{
		sample(p,face);
		blocked |= chamber.grid.Solid(p+Grid::Normal((face+3)%6));
	}
	add(ContextAction::Portal,faceActions[2],L"P").checked = white && black ? 2 : int(white);
	ContextRow &fill = add(ContextAction::Solid,volume ? Caption{"ContextMenu_fill","Fill"} : faceActions[1],L"+");
	fill.separator = true;
	fill.disabled = blocked;
	add(ContextAction::Void,volume ? Caption{"ContextMenu_void","Void"} : faceActions[0],L"-");
}

void CPuzzleMaker::ShowFlyout( int owner )
{
	if ( size_t(owner) >= context.size() || size_t(selected) >= chamber.items.size() ) return;
	const ContextRow &row = context[owner];
	if ( !row.HasFlyout() || row.disabled ) return;
	flyout = Flyout();
	flyout.owner = owner;
	flyout.shownAt = Plat_FloatTime();
	auto &rows = flyout.rows;
	if ( row.action == ContextAction::Visibility )
	{
		// Original localization tokens also contain a spelling error.
		static const Caption modes[] = {
			{"ContextMenu_connection_visibilty_antline","Antline"},
			{"ContextMenu_connection_visibilty_signage","Signage"},
			{"ContextMenu_connection_visibilty_none","None"}
		};
		rows.emplace_back(ContextAction::Title,row.name,L"");
		for ( int i = 0; i < ARRAYSIZE(modes); ++i )
		{
			rows.emplace_back(ContextAction::SetVisibility,CaptionText(localize,modes[i]),L"");
			rows.back().index = i;
			rows.back().checked = int(chamber.items[selected].visibility) == i;
		}
		return;
	}
	if ( row.action == ContextAction::Choices )
	{
		const Item &item = chamber.items[selected];
		const Definition &def = catalog.at(item.type);
		const auto fields = Options(def);
		if ( size_t(row.index) >= fields.size() ) return;
		const Option &option = *fields[row.index];
		const int current = Value(item,def,option);
		rows.emplace_back(ContextAction::Title,row.name,L"");
		for ( int i = option.first; i <= option.last; ++i )
		{
			rows.emplace_back(ContextAction::SetChoice,OptionValue(localize,option,i),L"");
			rows.back().index = row.index;
			rows.back().choice = i;
			rows.back().checked = i == current;
		}
		return;
	}
	rows.emplace_back(ContextAction::Title,CaptionText(localize,{"ContextMenu_connections","Connections"}),L"");
	for ( size_t i : chamber.MenuConnections(selected) )
	{
		const Connection &link = chamber.connections[i];
		int other = link.sender == selected ? link.receiver : link.sender;
		if ( size_t(other) >= chamber.items.size() ) continue;
		const Item &item = chamber.items[other];
		const SubType *sub = item.Variant(catalog.at(item.type));
		std::wstring name = Translate(localize,sub ? "#"+sub->name : "",item.type);
		if ( link.type == "CONNECTION_TBEAM_POLARITY" )
			name += L" (" + CaptionText(localize,{"ContextMenu_polarity","Polarity"}) + L")";
		rows.emplace_back(ContextAction::RemoveLink,name,L"#"+std::to_wstring(other+1));
		rows.back().index = int(i);
	}
}

void CPuzzleMaker::ContextCommand( const ContextRow &row )
{
	switch ( row.action )
	{
	case ContextAction::Issue:
	case ContextAction::Title: break;
	case ContextAction::Undo: Action(1); break;
	case ContextAction::Redo: Action(2); break;
	case ContextAction::All: SelectAll(); break;
	case ContextAction::Solid: EditFace(false); break;
	case ContextAction::Void: EditFace(true); break;
	case ContextAction::Portal: EditPortal(Chamber::PortalEdit::Toggle); break;
	case ContextAction::Property: ChangeOption(row.index,1); break;
	case ContextAction::Delete: OnKeyCodeTyped(KEY_DELETE); break;
	case ContextAction::Connect: Action(3); break;
	case ContextAction::SetChoice: ChangeOption(row.index,0,row.choice); break;
	case ContextAction::Timer:
	case ContextAction::Visibility:
	case ContextAction::Choices:
	case ContextAction::Links: break; // ClickChrome keeps the parent menu open.
	case ContextAction::SetVisibility:
		Play("P2Editor.MenuFocus");
		if ( size_t(selected) < chamber.items.size() && int(chamber.items[selected].visibility) != row.index )
		{
			history.Record(chamber);
			chamber.items[selected].visibility = ConnectionVisibility(row.index);
			Changed();
		}
		break;
	case ContextAction::RemoveLink:
		if ( size_t(row.index) < chamber.connections.size() )
		{
			const Connection &link = chamber.connections[row.index];
			int other = link.sender == selected ? link.receiver : link.sender;
			Chamber next = chamber;
			if ( link.UserLink(selected) && next.Disconnect(link.sender,link.receiver,link.type) )
			{
				history.Record(chamber);
				chamber = std::move(next);
				Changed(true);
				viewport.ConnectionFeedback(other,false);
				Play("P2Editor.DisconnectItems");
			}
		}
		break;
	}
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
	viewport.InitIcons(modelCache,studioRender,data->FindKey("Renderables"));
	viewport.SetErrors(itemIssues,true);
	LoadChrome();
	if ( frame )
		for ( const char *sound : { "P2Editor.MenuFocus", "P2Editor.MenuSelect", "P2Editor.MenuIncrement",
		                            "P2Editor.MenuDecrement", "P2Editor.LowerPanel", "P2Editor.RaisePanel",
		                            "P2Editor.DisconnectItems", "P2Editor.Error", "P2Editor.Correction" } )
			frame->PrecacheSound(sound);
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
	UnloadChrome();
	viewport.Shutdown();
	assets = false;
	ClearSelection();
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
	const OptionLayout layout(w,h);
	const int optionWidth = layout.width;
	const int textHeight = surface->GetFontTall(font);
	const int textInset = MAX(0,(optionHeight-1-textHeight)/2);
	const Color ink(22,33,42,235), blue(49,163,221,255), orange(255,154,54,255);
	if ( context.empty() && selected >= 0 )
	{
		const Item &item = chamber.items[selected];
		const Definition &def = catalog.at(item.type);
		int x = layout.left, y = layout.top;
		ExtentOptions extents = {};
		if ( item.type == "ITEM_RAIL_PLATFORM" || IsBarrier(item) ) extents.Read(chamber,selected);
		for ( const Option *option : Options(def) )
		{
			bool over = mouseX >= x && mouseX < x+optionWidth && mouseY >= y && mouseY < y+optionHeight;
			rect(x,y,optionWidth,optionHeight-1,over ? blue : ink);
			int value = option->key ? Value(item,def,*option) : extents.Field(*option);
			std::wstring text = OptionValue(localize,*option,value);
			int valueWidth = MIN(width(text),optionWidth/2-18);
			label(x+8,y+textInset,14,L"-");
			label(x+23,y+textInset,optionWidth-54-valueWidth,OptionLabel(localize,*option));
			label(x+optionWidth-23-valueWidth,y+textInset,valueWidth,text);
			label(x+optionWidth-15,y+textInset,14,L"+");
			y += optionHeight;
		}
	}
	else if ( context.empty() && !selection.empty() )
	{
		int x = layout.left, y = layout.top;
		const wchar_t *keys[] = { L"-",L"+",L"O" };
		int index = 0;
		for ( const Caption &action : faceActions )
		{
			bool over = mouseX >= x && mouseX < x+optionWidth && mouseY >= y && mouseY < y+optionHeight;
			rect(x,y,optionWidth,optionHeight-1,over ? blue : ink);
			label(x+10,y+textInset,optionWidth-36,CaptionText(localize,action));
			label(x+optionWidth-18,y+textInset,16,keys[index++]);
			y += optionHeight;
		}
	}

	std::wstring hint;
	if ( selected >= 0 )
	{
		const Item &item = chamber.items[selected];
		const auto &def = catalog.at(item.type);
		const SubType *sub = item.Variant(def);
		hint = Translate(localize,sub ? "#"+sub->name : "",def.type);
		if ( item.type == "ITEM_CATAPULT_TARGET" )
			hint = CaptionText(localize,{"Hint_Edit_41","Drag the target back onto its faith plate for a vertical launch."});
		else if ( def.copyable ) hint += L"   |   "+CaptionText(localize,{"Hint_Edit_12","Ctrl-drag to duplicate"});
		else if ( !def.inputs.empty() ) hint += L"   |   "+CaptionText(localize,{"Hint_Edit_35","K to connect"});
	}
	if ( !selection.empty() )
		hint = std::to_wstring(selection.size())+L"   |   "+CaptionText(localize,{"Hint_Edit_17","Double-click for a connected surface"});
	if ( connectFrom >= 0 )
		hint = CaptionText(localize,{"ContextMenu_connect_to","Connect"})+L"   |   Shift   "+CaptionText(localize,{"ContextMenu_polarity","Polarity"});
	if ( Plat_FloatTime() < statusUntil && status != "Editor visible" ) hint = Translate(localize,"",status);
	if ( IsCompiling() )
	{
		const char *stage = step == PUZZLE_COMPILE_VBSP ? "VBSP" : step == PUZZLE_COMPILE_VVIS ? "VVIS" : "VRAD";
		hint = Translate(localize,"",stage)+L"  "+std::to_wstring(int(progress*100))+L"%    Esc";
	}
	int footerTop = h;
	if ( !hint.empty() )
	{
		const int height = MAX(30,textHeight+6);
		footerTop -= height;
		rect(0,footerTop,w,height,ink);
		label(10,footerTop+(height-textHeight)/2,w-20,hint);
	}

	ConVar *bar = cvars ? cvars->FindVar("puzzlemaker_enable_budget_bar") : nullptr;
	ConVar *numbers = cvars ? cvars->FindVar("puzzlemaker_show_budget_numbers") : nullptr;
	const bool showBar = bar && bar->GetBool(), showNumbers = numbers && numbers->GetBool();
	if ( (showBar || showNumbers) && budget.progress < 0 ) budget = chamber.MeasureBudget(catalog);
	if ( showBar )
	{
		footerTop -= 4;
		rect(0,footerTop,w,4,ink);
		const Color fill = budget.peak > 1 ? Color(235,65,57,255) : budget.peak > 0.7f ? orange : blue;
		rect(0,footerTop,int(w*MIN(1.0f,budget.progress)),4,fill);
	}
	if ( showNumbers )
	{
		// The diagnostic labels are normalized fractions, including the
		// unweighted average and the weighted progress used by the bar.
		const char *names[] = { "Edict", "Brush", "BrushSide", "Overlay", "Average", "Progress" };
		const int row = textHeight+4;
		footerTop -= 2*row;
		rect(0,footerTop,w,2*row,ink);
		for ( int i = 0; i < 6; ++i )
		{
			float value = i < 4 ? budget.fractions[i] : i == 4 ? budget.mean : budget.progress;
			char text[64];
			V_snprintf(text,sizeof(text),"%s: %g",names[i],value);
			label(10+(i%3)*w/3,footerTop+2+(i/3)*row,w/3-14,Translate(localize,"",text));
		}
	}
	DrawChrome(ox,oy,footerTop);
}

void CPuzzleMaker::ClearSelection()
{
	viewport.CancelGripDrag();
	CloseContext();
	rightClick = false;
	connectFrom = selected = tile = face = -1;
	selection.clear();
	cursor.Clear();
	selecting = dragging = rotating = copying = aiming = false;
}

void CPuzzleMaker::SelectAll()
{
	ClearSelection();
	cursor.SelectAll(chamber.grid.Size());
	selectionStart = cursor.start;
	face = cursor.face;
	statusUntil = 0;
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

void CPuzzleMaker::RefreshIssues( bool reset )
{
	auto next = chamber.ItemIssues(catalog);
	// Indices can be reassigned on removal or undo. Never attach a closing
	// icon to a different item. Coalesce sounds across linked endpoints.
	const bool reindexed = reset || itemIssues.size() != next.size();
	bool error = false, correction = false;
	for ( size_t i = 0; i < next.size(); ++i )
	{
		const bool previous = !reindexed && (itemIssues[i] & BlockingIssues);
		const bool current = (next[i] & BlockingIssues) != 0;
		error |= current && !previous;
		correction |= previous && !current;
	}
	itemIssues.swap(next);
	viewport.SetErrors(itemIssues,reindexed);
	if ( error ) Play("P2Editor.Error");
	if ( correction ) Play("P2Editor.Correction");
}

void CPuzzleMaker::Changed( bool connectionsOnly )
{
	aiming = false;
	confirmQuitUntil = 0;
	previewImage.clear();
	dirty = previewDirty = true;
	info.m_bIsCoop = chamber.Cooperative();
	viewport.InvalidateRoutes(connectionsOnly);
	RefreshIssues(false);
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
#ifdef NO_STEAM
		if ( RequestQuitGame(PUZZLEMAKER_QUIT_TO_MAINMENU) )
		{
			SetActive(false);
			Command("puzzlemaker_show 0; disconnect; gameui_activate");
		}
#else
		Command("puzzlemaker_quit 0");
#endif
		break;
	}
}

void CPuzzleMaker::EditFace( bool expand )
{
	Cell lo, hi;
	if ( cursor.VolumeBounds(lo,hi) )
	{
		Chamber next = chamber;
		if ( next.SetVolume(catalog,lo,hi,!expand) )
		{
			history.Record(chamber);
			chamber = std::move(next);
			Changed();
			Play(expand ? "P2Editor.CarveGeo" : "P2Editor.ExtrudeGeo");
		}
		return;
	}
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
	Play(expand ? "P2Editor.CarveGeo" : "P2Editor.ExtrudeGeo");
}

void CPuzzleMaker::EditPortal( Chamber::PortalEdit edit )
{
	Cell lo, hi;
	Chamber next = chamber;
	if ( cursor.VolumeBounds(lo,hi) ? next.EditVolumePortalability(lo,hi,edit) :
	     next.EditPortalability(selection,face,edit) )
	{
		history.Record(chamber);
		chamber = std::move(next);
		Changed();
	}
	else Message("This selection cannot change portalability");
}

void CPuzzleMaker::Submit( int x, int y )
{
	int hit;
	Cell pos;
	int side;
	if ( TileAt(x,y) >= 0 ) return;
	if ( tile < 0 && !dragging && !copying ) return;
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
	const auto def = catalog.find(item.type);
	if ( def == catalog.end() || !viewport.Pick(x,y,pos,side,hit,def->second.anchorOnGoo) || side < 0 )
		return;
	item.pos = pos;
	item.OrientOnFace(def->second,side);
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
	const bool newPlate = moving < 0 && item.type == "ITEM_CATAPULT" && !VerticalLaunch(chamber.items[selected]);
	const bool newTarget = copying && item.type == "ITEM_CATAPULT_TARGET";
	tile = face = -1;
	selection.clear();
	cursor.Clear();
	copying = false;
	Changed();
	// CreateCatapultTarget / CreateCatapult (Mach-O 0xa95e7 / 0xb1553)
	// select the other end for the next click while both meshes overlap.
	if ( newPlate || newTarget )
		for ( const Connection &link : chamber.connections )
			if ( link.type == "CONNECTION_CATAPULT_TARGET" && (newPlate ? link.sender : link.receiver) == selected )
			{
				selected = newPlate ? link.receiver : link.sender;
				aiming = true;
				break;
			}
}

void CPuzzleMaker::OnCursorMoved( int x, int y )
{
	if ( rightClick && abs(x-pressX)+abs(y-pressY) > 4 )
	{
		rightClick = false;
		rotating = true;
		mouseX = pressX;
		mouseY = pressY;
	}
	if ( rotating )
	{
		if ( input->IsKeyDown(KEY_LSHIFT) || input->IsKeyDown(KEY_RSHIFT) ) viewport.Pan(x-mouseX,y-mouseY);
		else viewport.Orbit(x-mouseX,y-mouseY);
	}
	mouseX = x;
	mouseY = y;
	if ( dragging && viewport.DragGrip(chamber,catalog,x,y) )
	{
		if ( frame ) frame->SetCursor(viewport.GripCursor(x,y));
		return;
	}
	HoverChrome(x,y);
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
		tile >= 0 || connectFrom >= 0 ? vgui::dc_crosshair :
		viewport.GripCursor(x,y));
}

void CPuzzleMaker::OnMousePressed( ButtonCode_t code )
{
	if ( !visible || !assets || IsCompiling() ) return;
	if ( code == MOUSE_WHEEL_UP || code == MOUSE_WHEEL_DOWN )
	{
		OnMouseWheeled(code == MOUSE_WHEEL_UP ? 1 : -1);
		return;
	}
	if ( code == MOUSE_RIGHT || code == MOUSE_MIDDLE )
	{
		if ( !context.empty() ) { CloseContext(); return; }
		if ( OverChrome() ) { menu = -1; return; }
		if ( dragging || copying || aiming || connectFrom >= 0 || tile >= 0 ) { ClearSelection(); return; }
		pressX = mouseX;
		pressY = mouseY;
		rightClick = code == MOUSE_RIGHT;
		rotating = code == MOUSE_MIDDLE;
		return;
	}
	if ( code != MOUSE_LEFT ) return;
	pressX = mouseX;
	pressY = mouseY;
	if ( ClickChrome() ) return;
	if ( ClickOption() ) return;
	int slot = TileAt(mouseX,mouseY);
	if ( slot >= 0 ) { ClearSelection(); tile = slot; dragging = true; return; }
	if ( tile >= 0 || copying || aiming ) { dragging = true; return; }
	if ( connectFrom < 0 && viewport.BeginGripDrag(chamber,selected,mouseX,mouseY) )
	{
		dragging = true;
		return;
	}
	int hit;
	selection.clear();
	selecting = false;
	if ( !viewport.Pick(mouseX,mouseY,selectionStart,face,hit) ) { ClearSelection(); return; }
	hit = chamber.PreferUnwiredDuplicate(hit);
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
		bool removed = next.Disconnect(connectFrom,hit,kind) || next.Disconnect(hit,connectFrom,kind);
		if ( removed || next.Connect(catalog,connectFrom,hit,kind) || next.Connect(catalog,hit,connectFrom,kind) )
		{
			history.Record(chamber);
			chamber = std::move(next);
			Changed(true);
			viewport.ConnectionFeedback(hit,!removed);
			Play(removed ? "P2Editor.DisconnectItems" : "P2Editor.ConnectItems");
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
		if ( viewport.DragGrip(chamber,catalog,mouseX,mouseY) )
		{
			if ( viewport.FinishGripDrag(chamber,history) ) Changed();
		}
		else if ( tile >= 0 || copying || aiming || abs(mouseX-pressX)+abs(mouseY-pressY) > 4 ) Submit(mouseX,mouseY);
		dragging = false;
		HoverChrome(mouseX,mouseY);
	}
	if ( code == MOUSE_RIGHT || code == MOUSE_MIDDLE )
	{
		bool open = rightClick && code == MOUSE_RIGHT && visible && assets && !IsCompiling();
		rightClick = rotating = false;
		if ( open ) OpenContext();
	}
}

void CPuzzleMaker::OnMouseDoublePressed( ButtonCode_t code )
{
	if ( !context.empty() || menu >= 0 || mouseY < 36 || TileAt(mouseX,mouseY) >= 0 ) return;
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
	if ( !context.empty() ) return;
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
		else if ( !context.empty() ) CloseContext();
		else if ( menu >= 0 ) menu = -1;
		else if ( selected >= 0 || tile >= 0 || face >= 0 ) ClearSelection();
		else Command("gameui_activate");
		return;
	}
	if ( IsCompiling() ) return;
	CloseContext();
	menu = -1;
	bool ctrl = input->IsKeyDown(KEY_LCONTROL) || input->IsKeyDown(KEY_RCONTROL);
	// Both ELF 0x104210 and Mach-O 0xfd790 use the Control mask for Meta.
	ctrl |= input->IsKeyDown(KEY_LWIN) || input->IsKeyDown(KEY_RWIN);
	// Default binding constructors at ELF 0x44370 and Mach-O 0xe81d0.
	bool shift = input->IsKeyDown(KEY_LSHIFT) || input->IsKeyDown(KEY_RSHIFT);
	bool alt = input->IsKeyDown(KEY_LALT) || input->IsKeyDown(KEY_RALT);
	if ( code == KEY_A && ctrl ) SelectAll();
	else if ( code == KEY_S && ctrl && shift ) SavePuzzle(true);
	else if ( code == KEY_S && ctrl ) Action(0);
	else if ( code == KEY_Z && ctrl ) Action(shift ? 2 : 1);
	else if ( code == KEY_Y && ctrl ) Action(2);
	else if ( code == KEY_N && ctrl ) NewChamberAction();
	else if ( code == KEY_O && ctrl ) OpenChamberAction();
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
#ifdef NO_STEAM
		if ( CanQuitGame() || Plat_FloatTime() < confirmQuitUntil ) QuitGame();
		else RequestQuitGame(PUZZLEMAKER_QUIT_APPLICATION);
#else
		Action(5);
#endif
	}
	else if ( code == KEY_DELETE || code == KEY_BACKSPACE )
	{
		Cell lo, hi;
		if ( selected < 0 && !cursor.VolumeBounds(lo,hi) ) return;
		Chamber next = chamber;
		if ( selected >= 0 ? next.Remove(selected) : next.DeleteVolume(catalog,lo,hi) )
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
	else if ( code == KEY_R && selected >= 0 && size_t(selected) < chamber.items.size() )
	{
		Item item = chamber.items[selected];
		auto def = catalog.find(item.type);
		if ( def == catalog.end() ) return;
		Chamber next = chamber;
		if ( def->second.movementHandle == "HANDLE_5_POSITIONS" )
		{
			// Keyboard access to the five-way handle. Shift+R moves out
			// then turns by +90 degrees, Alt+Shift+R returns to center.
			const int config = alt ? 11 : (item.type.find("_OFFSET") == std::string::npos ? 0 : 27);
			if ( !next.SetLaserConfig(catalog,selected,config) ) return;
		}
		else if ( !RotateOnSurface(item) || !next.Place(catalog,item,selected) ) return;
		history.Record(chamber);
		chamber = std::move(next);
		Changed();
	}
	else if ( (code == KEY_P || code == KEY_O || code == KEY_LBRACKET || code == KEY_RBRACKET) && face >= 0 )
	{
		using Edit = Chamber::PortalEdit;
		EditPortal(code == KEY_LBRACKET ? Edit::Enable : code == KEY_RBRACKET ? Edit::Disable :
		           code == KEY_O || shift ? Edit::Invert : Edit::Toggle);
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
