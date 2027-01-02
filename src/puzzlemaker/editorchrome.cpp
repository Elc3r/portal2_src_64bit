#include "puzzlemaker_internal.h"
#include "itemexitdoor.h"
#include "assets.h"
#include "vgui/ilocalize.h"
#include "vtf/vtf.h"
#include <algorithm>
#include <cmath>

namespace peti
{
namespace
{
enum CommandID
{
	New, Open, SaveFile, SaveAs, Coop, View, Build, Publish, Exit,
	Undo, Redo, SelectAllItems, HelpHome, HelpHints, HelpKeys, HelpWiki
};
struct Entry
{
	CommandID id;
	const char *token, *english;
	const wchar_t *key;
	bool separator = false;
	Entry( CommandID i, const char *t, const char *e, const wchar_t *k = L"", bool line = false )
		: id(i), token(t), english(e), key(k), separator(line) {}
};
const Entry fileItems[] = {
	{ New, "MainMenu_NewChamber", "New Chamber", L"Ctrl+N" },
	{ Open, "MainMenu_OpenChamber", "Open...", L"Ctrl+O" },
	{ SaveFile, "MainMenu_Save", "Save", L"Ctrl+S" },
	{ SaveAs, "MainMenu_SaveAs", "Save As...", L"Ctrl+Shift+S" },
	{ Coop, "ContextMenu_coop_puzzle", "Cooperative Puzzle" },
	{ View, "MainMenu_Game_View", "Switch to Game View", L"Tab", true },
	{ Build, "MainMenu_Rebuild_Button", "Rebuild...", L"F9" },
	{ Publish, "MainMenu_Publish", "Publish..." },
	{ Exit, "MainMenu_Exit_Button", "Exit Editor", L"Ctrl+Q", true }
};
const Entry editItems[] = {
	{ Undo, "MainMenu_Undo_Button", "Undo", L"Ctrl+Z" },
	{ Redo, "MainMenu_Redo_Button", "Redo", L"Ctrl+Shift+Z" },
	{ SelectAllItems, "ContextMenu_select_all", "Select all", L"Ctrl+A", true }
};
const Entry helpItems[] = {
	{ HelpHome, "HelpMenu_Home", "Home" },
	{ HelpHints, "HelpMenu_Hints", "Hints", L"", true },
	{ HelpKeys, "HelpMenu_Keys", "Keys" },
	{ HelpWiki, "HelpMenu_Wiki", "Wiki" }
};
struct Menu
{
	const char *token, *title, *english;
	const Entry *items;
	int count;
};
const Menu menus[] = {
	{ "MainMenu_File", "MainMenu_FileMenu_Title", "File", fileItems, ARRAYSIZE(fileItems) },
	{ "MainMenu_Edit", "MainMenu_EditMenu_Title", "Edit", editItems, ARRAYSIZE(editItems) },
	{ "MainMenu_Help", "MainMenu_HelpMenu_Title", "Help", helpItems, ARRAYSIZE(helpItems) }
};
const CommandID toolbar[] = { Build, Undo, Redo, View };

// Windows reference client area 1890 x 1063. Keep the drawer independent
// of the projection. Drawing and pointer events use the same rectangles.
struct Layout
{
	int w,h, tile, left, top, grip, tab, bar, button, row, menuWidth, title, labels[4];
	explicit Layout( vgui::ISurface *surface )
	{
		surface->GetScreenSize(w,h);
		tile = MAX(12,MIN((h*84+500)/1000,w/18));
		left = MAX(10,h*31/1000);
		top = (h-8*tile)/2 - MAX(4,h/125);
		grip = MAX(8,h/40);
		tab = MAX(15,h/40);
		bar = EditorBarHeight(h);
		button = MAX(28,h*45/1000);
		row = MAX(19,h*27/1000);
		menuWidth = MIN(w-4,MAX(236,h*346/1000));
		title = MAX(15,h/50);
		labels[0] = 3;
		labels[1] = MAX(58,h*94/1000);
		labels[2] = MAX(122,h*195/1000);
		labels[3] = MIN(w/2-2*button-6,MAX(202,h*325/1000));
	}
	int MenuAt( int x, int y ) const
	{
		if ( y >= 0 && y < bar )
			for ( int i = 0; i < 3; ++i )
				if ( x >= labels[i] && x < labels[i+1] ) return i;
		return -1;
	}
	int ToolAt( int x, int y ) const
	{
		int start = w/2-2*button;
		return y >= 0 && y < bar+3 && x >= start && x < start+4*button ? (x-start)/button : -1;
	}
	int MenuX( int m ) const { return MIN(w-menuWidth-1,labels[m]); }
	int RowY( int m, int i ) const
	{
		int y = bar+title+row/6+i*row;
		for ( int n = 0; n <= i && n < menus[m].count; ++n )
			if ( menus[m].items[n].separator ) y += row/3;
		return y;
	}
	int RowAt( int m, int x, int y ) const
	{
		if ( x < MenuX(m) || x >= MenuX(m)+menuWidth ) return -1;
		for ( int i = 0; i < menus[m].count; ++i )
			if ( y >= RowY(m,i) && y < RowY(m,i)+row ) return i;
		return -1;
	}
	bool InDrawer( int x, int y, bool open ) const
	{
		return x >= 0 && x < (open ? left+4*tile+grip : grip) &&
		       y >= top-tab && y < top+8*tile+tab;
	}
};
}

// Context menus can stack two sections. Keep the hit rectangles and
// painting in the same coordinate system, including edge clamping.
namespace
{
enum ChromeTexture
{
	MainMenu, ToolbarPlay, ToolbarUndo, ToolbarRedo, ToolbarView, FlyoutArrow, TimerUp, TimerDown, IssueIcon,
	LcdStart, LcdTimer, LcdNoReset, LcdNull, LcdZero, TextureCount = LcdZero + 10
};

// CEditorUITimerItem::ResizeSubMenuItem / SetItemPos (Mach-O 0x82bf0 / 0x82d60).
struct TimerLayout
{
	enum { Button = 24, Height = 2*Button + 6 };
	int x, up, down;

	TimerLayout( int left, int top ) :
		x(left+3), up(top+Height/4-Button/2), down(top+Height-Height/4-Button/2) {}

	int Hit( int mx, int my ) const
	{
		if ( mx < x || mx >= x+Button ) return 0;
		if ( my >= up && my < up+Button ) return 1;
		if ( my >= down && my < down+Button ) return -1;
		return 0;
	}
};

struct Popup
{
	int x, y, width, height, hover = -1;
	bool contains = false;
	std::vector<int> tops;
	template <typename Rows, typename Title>
	Popup( const Layout &l, const Rows &rows, Title title, int left, int top, int mx, int my,
	       const Popup *parent = nullptr, int owner = -1 )
	{
		width = MIN(l.w-4,MAX(l.menuWidth,l.h/2));
		height = 0;
		for ( const auto &row : rows )
		{
			if ( row.separator ) height += l.row/3;
			tops.push_back(height);
			height += row.action == title ? l.title+l.row/6 : row.IsTimer() ? TimerLayout::Height : l.row;
		}
		height += l.row/6;
		if ( parent && size_t(owner) < parent->tops.size() )
		{
			// ShowFlyOutMenu (Mach-O 0x81160) anchors at the owning row's top.
			left = parent->x+parent->width;
			if ( left+width > l.w ) left = parent->x-width;
			top = parent->y+parent->tops[owner];
			if ( top+height > l.h ) top -= height;
		}
		x = parent ? clamp(left,0,MAX(0,l.w-width)) : clamp(left,1,MAX(1,l.w-width-2));
		y = clamp(top,1,MAX(1,l.h-height-3));
		contains = mx >= x && mx < x+width && my >= y && my < y+height;
		if ( !contains ) return;
		for ( size_t i = 0; i < rows.size(); ++i )
			if ( rows[i].action != title && my >= y+tops[i] && my < y+tops[i]+(rows[i].IsTimer() ? TimerLayout::Height : l.row) )
				hover = int(i);
	}
};
}

bool CPuzzleMaker::OverChrome() const
{
	Layout l(surface);
	return menu >= 0 || l.MenuAt(mouseX,mouseY) >= 0 || l.ToolAt(mouseX,mouseY) >= 0 ||
	       l.InDrawer(mouseX,mouseY,paletteOpen);
}

void CPuzzleMaker::LoadChrome()
{
	const char *names[] = {
		"mainmenu", "toolbar_play", "toolbar_undo", "toolbar_redo", "toolbar_view", "flyout_menu_icon",
		"timer_button_up", "timer_button_down", "item_error_icon", "lcd_start", "lcdtimer", "lcdnoreset", "lcd_null",
		"lcd0000", "lcd0001", "lcd0002", "lcd0003", "lcd0004", "lcd0005", "lcd0006", "lcd0007", "lcd0008", "lcd0009"
	};
	static_assert(ARRAYSIZE(names) == TextureCount,"Incomplete editor texture table");
	uiTextures.assign(TextureCount,-1);
	for ( int i = 0; i < TextureCount; ++i )
	{
		CUtlBuffer bytes;
		Image image;
		const std::string name = names[i];
		const std::string png = "materials/puzzlemaker/palette/"+name+".png";
		bool loaded = fs->ReadFile(png.c_str(),"GAME",bytes) &&
			LoadPNG(static_cast<const uint8_t *>(bytes.Base()),bytes.TellPut(),image);
		if ( !loaded )
		{
			// toolbar_view is only shipped in the packed VTF palette on Linux.
			CUtlBuffer vtf;
			std::string path = "materials/models/props_map_editor/palette/"+name+".vtf";
			if ( fs->ReadFile(path.c_str(),"GAME",vtf) )
			{
				IVTFTexture *tex = CreateVTFTexture();
				if ( tex && tex->Unserialize(vtf) && tex->Width() > 0 && tex->Height() > 0 &&
				     tex->Width() <= 2048 && tex->Height() <= 2048 )
				{
					image.width = tex->Width();
					image.height = tex->Height();
					image.rgba.resize(size_t(image.width)*image.height*4);
					loaded = ImageLoader::ConvertImageFormat(tex->ImageData(0,0,0),tex->Format(),
						image.rgba.data(),IMAGE_FORMAT_RGBA8888,image.width,image.height);
				}
				if ( tex ) DestroyVTFTexture(tex);
			}
		}
		if ( !loaded ) { Warning("[PuzzleMaker] Cannot load %s\n",names[i]); continue; }
		uiTextures[i] = surface->CreateNewTextureID(true);
		surface->DrawSetTextureRGBALinear(uiTextures[i],image.rgba.data(),image.width,image.height);
	}
}

void CPuzzleMaker::UnloadChrome()
{
	for ( int &id : uiTextures )
	{
		if ( id >= 0 ) surface->DestroyTextureID(id);
		id = -1;
	}
	CloseChrome();
}

void CPuzzleMaker::CloseChrome()
{
	CloseContext();
	rightClick = rotating = false;
	menu = -1;
	palettePinned = paletteOpen = false;
}

int CPuzzleMaker::TileAt( int x, int y ) const
{
	if ( !paletteOpen || menu >= 0 || !context.empty() ) return -1;
	Layout l(surface);
	if ( x < l.left || y < l.top ) return -1;
	const Cell slot((x-l.left)/l.tile,(y-l.top)/l.tile,0);
	for ( size_t i = 0; i < palette.size(); ++i )
		if ( palette[i].position == slot ) return int(i);
	return -1;
}

void CPuzzleMaker::HoverChrome( int x, int y )
{
	if ( !assets || !surface ) return;
	chromeUntil = Plat_FloatTime()+2;
	if ( rotating || rightClick || dragging || selecting || !context.empty() || IsCompiling() ) return;
	Layout l(surface);
	int over = l.MenuAt(x,y);
	if ( menu >= 0 && over >= 0 ) menu = over;
	paletteOpen = palettePinned || (menu < 0 && l.InDrawer(x,y,paletteOpen));
}

void CPuzzleMaker::NewChamberAction()
{
#ifdef NO_STEAM
	if ( !dirty ) NewPuzzle(false);
	else Message("Save the current chamber before starting another");
#else
	Command("puzzlemaker_new_chamber");
#endif
}

void CPuzzleMaker::OpenChamberAction()
{
#ifdef NO_STEAM
	Message("Open a local chamber with puzzlemaker_load_dev in the console");
#else
	Command("puzzlemaker_open_chamber");
#endif
}

// CEditorUISubMenuItem::FrameUpdate (ELF 0xb6c30). Crossing another
// parent row starts the hide timer. Moving into the child cancels it.
void CPuzzleMaker::UpdateFlyout( int hover, bool overParent, bool overChild )
{
	const double now = Plat_FloatTime();
	const double delay = 0.3f;
	if ( overChild || hover < 0 || !context[hover].HasFlyout() || context[hover].disabled )
		hover = -1;
	if ( hover != flyout.pending )
	{
		flyout.pending = hover;
		flyout.openAt = now+delay;
	}
	if ( hover >= 0 && hover != flyout.owner && now >= flyout.openAt )
	{
		ShowFlyout(hover);
		return;
	}
	if ( flyout.owner < 0 || hover == flyout.owner || overChild || !overParent )
		flyout.hideAt = 0;
	else if ( !flyout.hideAt )
		flyout.hideAt = now+delay;
	else if ( now >= flyout.hideAt )
	{
		flyout.rows.clear();
		flyout.owner = -1;
		flyout.hideAt = 0;
	}
}

int CPuzzleMaker::HoveredConnection() const
{
	if ( flyout.rows.empty() || size_t(flyout.owner) >= context.size() ||
	     context[flyout.owner].action != ContextAction::Links ) return -1;
	Layout l(surface);
	Popup parent(l,context,ContextAction::Title,contextX,contextY,mouseX,mouseY);
	Popup child(l,flyout.rows,ContextAction::Title,0,0,mouseX,mouseY,&parent,flyout.owner);
	if ( child.hover < 0 ) return -1;
	const ContextRow &row = flyout.rows[child.hover];
	return row.action == ContextAction::RemoveLink ? row.index : -1;
}

bool CPuzzleMaker::ClickChrome()
{
	Layout l(surface);
	if ( !context.empty() )
	{
		Popup popup(l,context,ContextAction::Title,contextX,contextY,mouseX,mouseY);
		Popup child(l,flyout.rows,ContextAction::Title,0,0,mouseX,mouseY,&popup,flyout.owner);
		bool inChild = !flyout.rows.empty() && child.contains;
		int hover = inChild ? child.hover : popup.hover;
		if ( hover < 0 )
		{
			if ( !inChild && !popup.contains ) CloseContext();
			return true;
		}
		ContextRow row = inChild ? flyout.rows[hover] : context[hover];
		if ( row.disabled ) return true;
		if ( !row.IsTimer() ) Play("P2Editor.MenuSelect");
		if ( row.HasFlyout() ) ShowFlyout(hover);
		else if ( row.IsTimer() )
		{
			TimerLayout timer(popup.x,popup.y+popup.tops[hover]);
			int step = timer.Hit(mouseX,mouseY);
			if ( step ) ChangeOption(row.index,step);
		}
		else
		{
			CloseContext();
			ContextCommand(row);
		}
		return true;
	}
	const int over = l.MenuAt(mouseX,mouseY);
	if ( over >= 0 )
	{
		menu = menu == over ? -1 : over;
		paletteOpen = palettePinned;
		return true;
	}
	CommandID action;
	if ( menu >= 0 )
	{
		const int row = l.RowAt(menu,mouseX,mouseY);
		int m = menu;
		menu = -1;
		if ( row < 0 ) return true;
		action = menus[m].items[row].id;
	}
	else
	{
		const int tool = l.ToolAt(mouseX,mouseY);
		if ( tool < 0 )
		{
			if ( !l.InDrawer(mouseX,mouseY,paletteOpen) || TileAt(mouseX,mouseY) >= 0 ) return false;
			palettePinned = !palettePinned;
			paletteOpen = palettePinned;
			return true;
		}
		action = toolbar[tool];
	}
	switch ( action )
	{
	case New: NewChamberAction(); break;
	case Open: OpenChamberAction(); break;
	case SaveFile: Action(0); break;
	case SaveAs: SavePuzzle(true); break;
	case Coop:
	{
		Chamber next = chamber;
		if ( SwitchDoors(next,catalog,!chamber.Cooperative()) )
		{
			history.Record(chamber);
			chamber = std::move(next);
			ClearSelection();
			Changed();
		}
		else Message("Check both door placements");
		break;
	}
	case View: OnKeyCodeTyped(KEY_TAB); break;
	case Build: Action(4); break;
	case Publish:
#ifdef NO_STEAM
		PublishPuzzle_Dev();
#else
		Command("puzzlemaker_compile_and_publish");
#endif
		break;
	case Exit: Action(5); break;
	case Undo: Action(1); break;
	case Redo: Action(2); break;
	case SelectAllItems: SelectAll(); break;
#ifdef NO_STEAM
	case HelpHome:
	case HelpHints:
	case HelpKeys:
	case HelpWiki:
		Message("Steam Overlay is unavailable in this build");
		break;
#else
	case HelpHome: Command("puzzlemaker_show_overlay_web_page home"); break;
	case HelpHints: Command("puzzlemaker_show_overlay_web_page hints"); break;
	case HelpKeys: Command("puzzlemaker_show_overlay_web_page keys"); break;
	case HelpWiki: Command("puzzlemaker_show_overlay_web_page wiki"); break;
#endif
	}
	return true;
}

void CPuzzleMaker::DrawChrome( int ox, int oy, int footerTop )
{
	Layout l(surface);
	if ( fontHeight != l.h )
	{
		auto set = [&](vgui::HFont &handle, int tall, int weight) {
			if ( !handle ) handle = surface->CreateFont();
			surface->SetFontGlyphSet(handle,"Arial",tall,weight,0,0,vgui::ISurface::FONTFLAG_ANTIALIAS);
		};
		set(menuFont,MAX(16,l.h/42),700);
		set(bodyFont,MAX(15,l.h/50),400);
		set(smallFont,MAX(12,l.h/65),400);
		fontHeight = l.h;
	}
	auto rect = [&](int x,int y,int w,int h,Color c) {
		surface->DrawSetColor(c);
		surface->DrawFilledRect(ox+x,oy+y,ox+x+w,oy+y+h);
	};
	auto border = [&](int x,int y,int w,int h,Color c) {
		surface->DrawSetColor(c);
		surface->DrawOutlinedRect(ox+x,oy+y,ox+x+w,oy+y+h);
	};
	auto icon = [&](int id,int x,int y,int w,int h,Color c) {
		if ( id < 0 ) return;
		surface->DrawSetColor(c);
		surface->DrawSetTexture(id);
		surface->DrawTexturedRect(ox+x,oy+y,ox+x+w,oy+y+h);
	};
	auto caption = [&](const char *token,const char *fallback) -> std::wstring {
		if ( localize )
			if ( const wchar_t *value = localize->Find((std::string("#PORTAL2_PuzzleEditor_")+token).c_str()) )
				return value;
		wchar_t text[256];
		V_UTF8ToUnicode(fallback,text,sizeof(text));
		return text;
	};
	auto label = [&](vgui::HFont f,int x,int mid,int maxWidth,std::wstring text,Color color,bool alignRight = false) {
		int w,h;
		surface->GetTextSize(f,text.c_str(),w,h);
		if ( w > maxWidth )
		{
			while ( !text.empty() && w > maxWidth )
			{
				text.pop_back();
				if ( sizeof(wchar_t) == 2 && !text.empty() && (text.back() & 0xfc00) == 0xd800 ) text.pop_back();
				surface->GetTextSize(f,(text+L"...").c_str(),w,h);
			}
			text += L"...";
		}
		surface->DrawSetTextFont(f);
		surface->DrawSetTextColor(color);
		surface->DrawSetTextPos(ox+x+(alignRight ? maxWidth-w : 0),oy+mid-surface->GetFontTall(f)/2);
		surface->DrawUnicodeString(text.c_str());
	};
	const Color gray(149,149,149,255), dark(47,47,47,255), rim(119,119,119,255);
	const Color white(250,250,250,255), focus(189,240,235,255), panel(219,219,219,255);
	const int w = l.w, h = l.h, size = l.tile;
	const int pad = MAX(3,h/180), x = l.left-pad, y = l.top-pad;
	const int pw = size*4+2*pad, ph = size*8+l.tab;
	const int over = l.MenuAt(mouseX,mouseY), tool = l.ToolAt(mouseX,mouseY);
	const bool show = menu >= 0 || over >= 0 || tool >= 0 || paletteOpen || Plat_FloatTime() < chromeUntil;
	icon(uiTextures[MainMenu],h/64,MAX(l.bar+4,h/26),h/4,h/16,Color(25,25,25,40));
	if ( show )
	{
		const int edge = MAX(4,h/135), corner = EditorFrameInset(h);
		rect(0,0,w,edge,panel);
		// The footer owns the full width when a hint or budget is visible.
		const int upper = MIN(h/3,footerTop), lower = MIN(h*2/3,footerTop);
		rect(w-corner,edge,corner,upper-edge,panel);
		rect(w-edge*2,upper,edge*2,lower-upper,panel);
		rect(w-corner,lower,corner,footerTop-lower,panel);
		if ( footerTop == h )
		{
			rect(w*3/4,h-corner,w-w*3/4-corner,corner,panel);
			rect(0,h-edge,w*3/4,edge,panel);
			for ( int i = 0; i < corner; ++i )
				rect(w*3/4-i,h-corner+i,1,corner-i,panel);
		}
		for ( int i = 0; i < corner; ++i )
			rect(0,edge+i,l.labels[3]+corner-i,1,panel);
		for ( int i = 0; i < 3; ++i )
		{
			int a = l.labels[i], width = l.labels[i+1]-a;
			bool active = over == i || menu == i;
			if ( active )
			{
				rect(a,2,width-2,l.bar-3,focus);
				border(a,2,width-2,l.bar-3,dark);
			}
			label(menuFont,a+l.bar/3,l.bar/2,width-l.bar/3-2,
			      caption(menus[i].token,menus[i].english),active ? dark : gray);
		}
		const int start = w/2-2*l.button, height = l.bar+MAX(3,h/180);
		for ( int i = 0; i < height; ++i )
			rect(start-height+i, i, 4*l.button+2*(height-i),1,Color(211,211,211,255));
		for ( int i = 0; i < 4; ++i )
		{
			int cx = start+i*l.button+l.button/2;
			if ( tool == i ) rect(cx-l.button/2,1,l.button,height-2,focus);
			icon(uiTextures[ToolbarPlay+i],cx-height/2,0,height,height,Color(255,255,255,tool == i ? 255 : 110));
		}
	}
	// The grab strip stays visible while the menus are hidden.
	int handle = paletteOpen ? x+pw : 0;
	int handleWidth = paletteOpen ? MAX(8,l.grip/2) : l.grip;
	Color handleColor = palettePinned ? Color(131,190,188,255) : Color(204,204,204,255);
	rect(handle,y,handleWidth,ph,handleColor);
	for ( int i = 0; i < l.grip; ++i )
	{
		rect(0,y-l.grip+i,i+1,1,handleColor);
		rect(0,y+ph+i,l.grip-i,1,handleColor);
	}
	for ( int i = -1; i <= 1; ++i )
		rect(handle+handleWidth/2+i*MAX(2,h/350),h/2-l.bar/2,1,l.bar,white);
	if ( paletteOpen )
	{
		rect(0,y,x,ph,handleColor);
		rect(x,y+ph,pw,MAX(2,pad/2),Color(0,0,0,40));
		rect(x,y,pw,ph,white);
		border(x,y,pw,ph,rim);
		int tabWidth = MAX(66,size+pad);
		rect(x,y-l.tab,tabWidth,l.tab+1,white);
		border(x,y-l.tab,tabWidth,l.tab+1,rim);
		rect(x+1,y,tabWidth-2,1,white);
		label(bodyFont,x+pad*2,y-l.tab/2,tabWidth-pad*2,caption("Palette_tab_items","Items"),dark);
		const int hover = TileAt(mouseX,mouseY);
		for ( size_t i = 0; i < palette.size(); ++i )
		{
			const Tile &t = palette[i];
			int tx = l.left+t.position.x*size, ty = l.top+t.position.y*size;
			icon(t.texture,tx,ty,size,size,Color(255,255,255,255));
			if ( tile == int(i) || hover == int(i) ) border(tx,ty,size,size,Color(63,163,165,255));
		}
		int index = hover >= 0 ? hover : tile;
		if ( index >= 0 )
		{
			const auto &t = palette[index];
			const std::string &key = catalog.at(t.type).subtypes[t.subtype].tooltip;
			const wchar_t *name = localize ? localize->Find(("#"+key).c_str()) : nullptr;
			if ( name ) label(smallFont,l.left,y+ph-(l.tab-pad)/2,pw-2*pad,name,dark);
		}
	}
	if ( !context.empty() )
	{
		Popup parent(l,context,ContextAction::Title,contextX,contextY,mouseX,mouseY);
		Popup child(l,flyout.rows,ContextAction::Title,0,0,mouseX,mouseY,&parent,flyout.owner);
		int previous = flyout.owner;
		UpdateFlyout(parent.hover,parent.contains,!flyout.rows.empty() && child.contains);
		if ( previous != flyout.owner && flyout.owner >= 0 )
			child = Popup(l,flyout.rows,ContextAction::Title,0,0,mouseX,mouseY,&parent,flyout.owner);
		auto drawPopup = [&]( const Popup &p, const std::vector<ContextRow> &rows, bool child ) {
			const int gutter = p.width/8;
			rect(p.x,p.y+3,p.width,p.height,Color(0,0,0,52));
			rect(p.x,p.y,p.width,p.height,Color(230,230,230,250));
			rect(p.x,p.y,gutter,p.height,Color(202,202,202,250));
			for ( size_t i = 0; i < rows.size(); ++i )
			{
				const ContextRow &row = rows[i];
				const int top = p.y+p.tops[i], mid = top+l.row/2;
				if ( row.action == ContextAction::Title )
				{
					rect(p.x,top,p.width,l.title,rim);
					label(smallFont,p.x+2,top+l.title/2,p.width-6,row.name,white,true);
					continue;
				}
				if ( row.separator ) rect(p.x+gutter,top-l.row/6,p.width-gutter-4,1,gray);
				if ( row.IsTimer() )
				{
					TimerLayout timer(p.x,top);
					int hit = timer.Hit(mouseX,mouseY);
					const int size = TimerLayout::Button, height = TimerLayout::Height;
					icon(uiTextures[TimerUp],timer.x,timer.up,size,size,hit == 1 ? white : Color(195,195,195,255));
					icon(uiTextures[TimerDown],timer.x,timer.down,size,size,hit == -1 ? white : Color(195,195,195,255));
					const int seconds = row.choice;
					const int display[] = { LcdStart, seconds ? LcdZero+seconds/10 : LcdNull,
					                        seconds ? LcdZero+seconds%10 : LcdNull, seconds ? LcdTimer : LcdNoReset };
					int x = p.x+35;
					for ( int part : display )
					{
						icon(uiTextures[part],x,top,height/2,height,white);
						x += height/2;
					}
					label(smallFont,x+pad,top+height/2,p.x+p.width-x-2*pad,row.name,dark);
					continue;
				}
				if ( (int(i) == p.hover || (!child && int(i) == flyout.owner)) && !row.disabled )
					rect(p.x+1,top,p.width-2,l.row,focus);
				Color color = row.disabled ? gray : dark;
				if ( row.action == ContextAction::Issue )
					icon(uiTextures[IssueIcon],p.x+(gutter-l.row)/2,top,l.row,l.row,white);
				else if ( row.action == ContextAction::Undo || row.action == ContextAction::Redo )
					icon(uiTextures[row.action == ContextAction::Undo ? ToolbarUndo : ToolbarRedo],p.x+(gutter-l.row)/2,top,l.row,l.row,
					     Color(255,255,255,row.disabled ? 65 : 255));
				else if ( row.checked >= 0 )
				{
					int side = l.row/2, bx = p.x+(gutter-side)/2;
					border(bx,mid-side/2,side,side,color);
					bool preview = row.action == ContextAction::SetVisibility && p.hover >= 0;
					if ( preview ? p.hover == int(i) : row.checked == 1 ) rect(bx+2,mid-side/2+2,side-4,side-4,color);
					if ( row.checked == 2 ) rect(bx+2,mid-1,side-4,2,color);
				}
				if ( row.HasFlyout() && uiTextures[FlyoutArrow] >= 0 )
				{
					label(bodyFont,p.x+gutter+pad,mid,p.width-gutter-2*pad-l.row,row.name,color);
					icon(uiTextures[FlyoutArrow],p.x+p.width-pad-l.row,top,l.row,l.row,white);
					continue;
				}
				int valueWidth, tall;
				surface->GetTextSize(smallFont,row.value.c_str(),valueWidth,tall);
				valueWidth = MIN(valueWidth+pad,p.width/2);
				label(bodyFont,p.x+gutter+pad,mid,p.width-gutter-2*pad-valueWidth,row.name,color);
				label(smallFont,p.x+p.width-pad-valueWidth,mid,valueWidth,row.value,gray,true);
			}
			border(p.x,p.y,p.width,p.height,rim);
		};
		drawPopup(parent,context,false);
		if ( !flyout.rows.empty() )
		{
			// ShowMenu expands from the parent edge. Entering the panel completes it.
			if ( child.contains ) flyout.shownAt = 0;
			double elapsed = Plat_FloatTime()-flyout.shownAt;
			int x0 = ox, y0 = oy, x1 = ox+l.w, y1 = oy+l.h;
			bool animate = flyout.shownAt && elapsed < 0.15;
			if ( animate )
			{
				int span = MAX(1,int(child.width*elapsed/0.15));
				surface->GetClipRect(x0,y0,x1,y1);
				if ( child.x < parent.x )
					surface->SetClipRect(MAX(x0,ox+child.x+child.width-span),y0,x1,y1);
				else surface->SetClipRect(x0,y0,MIN(x1,ox+child.x+span),y1);
			}
			drawPopup(child,flyout.rows,true);
			if ( animate ) surface->SetClipRect(x0,y0,x1,y1);
		}
		return;
	}
	if ( menu < 0 ) return;
	const Menu &m = menus[menu];
	const int left = l.MenuX(menu), mw = l.menuWidth, bottom = l.RowY(menu,m.count)+l.row/6;
	const int gutter = mw/8, hover = l.RowAt(menu,mouseX,mouseY);
	rect(left,l.bar+3,mw,bottom-l.bar,Color(0,0,0,52));
	rect(left,l.bar,mw,bottom-l.bar,Color(230,230,230,248));
	rect(left,l.bar,gutter,bottom-l.bar,Color(202,202,202,250));
	rect(left,l.bar,mw,l.title,rim);
	border(left,l.bar,mw,bottom-l.bar,rim);
	label(smallFont,left+2,l.bar+l.title/2,mw-6,caption(m.title,m.english),white,true);
	for ( int i = 0; i < m.count; ++i )
	{
		const Entry &e = m.items[i];
		const int top = l.RowY(menu,i), mid = top+l.row/2;
		if ( e.separator ) rect(left+gutter,top-l.row/6,mw-gutter-4,1,gray);
		if ( i == hover ) rect(left+1,top,mw-2,l.row,focus);
		if ( e.id == Undo || e.id == Redo )
			icon(uiTextures[e.id == Undo ? ToolbarUndo : ToolbarRedo],left+(gutter-l.row)/2,top,l.row,l.row,white);
		if ( e.id == Coop )
		{
			int side = l.row/2;
			border(left+(gutter-side)/2,mid-side/2,side,side,dark);
			if ( chamber.Cooperative() ) rect(left+(gutter-side)/2+2,mid-side/2+2,side-4,side-4,dark);
		}
		std::wstring name = caption(e.token,e.english);
		const int available = mw-gutter-2*pad;
		int shortcut = 0;
		if ( *e.key )
		{
			// Keep shortcuts aligned, but use spare space next to a short
			// key such as Tab before truncating a translated command.
			int keyWidth, textWidth, height;
			surface->GetTextSize(smallFont,e.key,keyWidth,height);
			surface->GetTextSize(bodyFont,name.c_str(),textWidth,height);
			const int column = MAX(mw/4,66);
			shortcut = MAX(keyWidth+pad,MIN(column,available-textWidth));
		}
		label(bodyFont,left+gutter+pad,mid,available-shortcut,name,dark);
		if ( shortcut ) label(smallFont,left+mw-shortcut,mid,shortcut-2,e.key,gray);
	}
}
}
