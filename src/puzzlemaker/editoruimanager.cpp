#include "puzzlemaker_internal.h"
#include "assets.h"
#include "vgui/ilocalize.h"
#include "vgui/cursor.h"
#include "tier1/convar.h"
#include <algorithm>
#include <cmath>

namespace peti
{
static const char *const actions[] = { "Save", "Undo", "Redo", "Connect", "Build", "Exit" };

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
	auto label = [&]( int x, int y, const char *text, Color color ) {
		if ( !font || !*text ) return;
		wchar_t converted[512];
		const wchar_t *wide = localize && *text == '#' ? localize->Find(text) : nullptr;
		if ( !wide )
		{
			V_UTF8ToUnicode(text,converted,sizeof(converted));
			wide = converted;
		}
		surface->DrawSetTextFont(font);
		surface->DrawSetTextColor(color);
		surface->DrawSetTextPos(ox+x,oy+y);
		surface->DrawUnicodeString(wide);
	};
	const Color ink(22,33,42,235), white(238,246,250,255), blue(49,163,221,255), orange(255,154,54,255);
	int size = TileSize();
	rect(0,0,w,36,ink);
	for ( int i = 0; i < 6; ++i )
	{
		if ( (mouseY < 36 && mouseX*6/w == i) || (i == 3 && connectFrom >= 0) )
			rect(i*w/6,0,w/6,36,blue);
		label(i*w/6+14,9,actions[i],white);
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
	rect(0,h-30,w,30,ink);
	if ( budget < 0 ) budget = chamber.Budget(catalog);
	rect(0,h-33,int(w*MIN(1.0f,budget)),3,budget > 1 ? orange : blue);
	std::string hint = "Drag an item   |   Right drag: orbit   |   Wheel: zoom   |   P: portal   |   +/-: wall";
	if ( selected >= 0 ) hint = chamber.items[selected].type+"   |   R: rotate   |   Delete: remove   |   C: connect";
	if ( hover >= 0 || tile >= 0 )
	{
		const Tile &t = palette[hover >= 0 ? hover : tile];
		hint = "#"+catalog.at(t.type).subtypes[t.subtype].tooltip;
	}
	if ( connectFrom >= 0 ) hint = "Select the receiving item. Shift for polarity.";
	if ( Plat_FloatTime() < statusUntil ) hint = status;
	if ( IsCompiling() ) hint = "Compiling... Esc to cancel";
	label(10,h-24,hint.c_str(),white);
}

void CPuzzleMaker::ClearSelection()
{
	connectFrom = selected = tile = face = -1;
	dragging = rotating = copying = false;
}

void CPuzzleMaker::Changed()
{
	confirmQuitUntil = 0;
	dirty = previewDirty = true;
	budget = -1;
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
	if ( face < 0 || !chamber.grid.Contains(cell) ) return;
	Chamber next = chamber;
	Cell p = cell;
	bool portal = next.grid.Portal(cell,face);
	if ( expand )
	{
		p = p + Grid::Normal(face);
		if ( !next.grid.Contains(p) )
		{
			const Cell size = next.grid.Size();
			Cell shift = face < 3 ? Grid::Normal(face+3) : Cell();
			Cell bigger = size + Grid::Normal(face%3+3);
			if ( !next.grid.Resize(bigger) ) { Message("Chamber size limit"); return; }
			if ( face < 3 )
			{
				for ( int z = 0; z <= size.z; ++z )
					for ( int y = 0; y <= size.y; ++y )
						for ( int x = 0; x <= size.x; ++x )
						{
							Cell src(x,y,z);
							next.grid.At(src+shift) = chamber.grid.At(src);
							if ( !src.Axis(face) ) next.grid.At(src).solid = true;
						}
				for ( Item &item : next.items ) item.pos = item.pos+shift;
				p = p+shift;
			}
		}
		next.grid.At(p).solid = false;
	}
	else
	{
		next.grid.At(p).solid = true;
		p = p + Grid::Normal((face+3)%6);
		if ( next.grid.Solid(p) ) return;
	}
	next.grid.Portal(p,face) = portal;
	if ( !next.Valid(catalog) ) { Message("Move the attached items first"); return; }
	history.Record(chamber);
	chamber = std::move(next);
	cell = p;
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
		if ( copying )
		{
			if ( !catalog.at(item.type).copyable ) { Message("This item cannot be copied"); return; }
			item.properties.erase("ITEM_PROPERTY_CONNECTION_COUNT");
			item.properties.erase("ITEM_PROPERTY_CONNECTION_COUNT_POLARITY");
		}
		if ( !copying ) moving = selected;
	}
	else return;
	item.pos = pos;
	item.angles = angles[side];
	if ( !next.Place(catalog,item,moving) ) { Message("Item cannot be placed here"); return; }
	selected = moving >= 0 ? moving : int(chamber.items.size());
	history.Record(chamber);
	chamber = std::move(next);
	const auto &subtypes = catalog.at(item.type).subtypes;
	if ( !subtypes.empty() )
	{
		auto &sounds = subtypes.front().sounds;
		auto s = sounds.find("SOUND_CREATED");
		if ( s != sounds.end() ) Play(s->second.c_str());
	}
	tile = face = -1;
	copying = false;
	Changed();
}

void CPuzzleMaker::OnCursorMoved( int x, int y )
{
	if ( rotating ) viewport.Orbit(x-mouseX,y-mouseY);
	mouseX = x;
	mouseY = y;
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
	int slot = TileAt(mouseX,mouseY);
	if ( slot >= 0 ) { ClearSelection(); tile = slot; dragging = true; return; }
	if ( tile >= 0 || copying ) { dragging = true; return; }
	int hit;
	if ( !viewport.Pick(mouseX,mouseY,cell,face,hit) ) { ClearSelection(); return; }
	if ( connectFrom >= 0 && hit >= 0 )
	{
		Chamber next = chamber;
		const char *kind = input->IsKeyDown(KEY_LSHIFT) ? "CONNECTION_TBEAM_POLARITY" : "CONNECTION_STANDARD";
		if ( next.Connect(catalog,connectFrom,hit,kind) )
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
}

void CPuzzleMaker::OnMouseReleased( ButtonCode_t code )
{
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
	if ( code == MOUSE_LEFT && selected < 0 && face >= 0 ) OnKeyCodeTyped(KEY_P);
}

void CPuzzleMaker::OnMouseWheeled( int delta ) { if ( visible ) viewport.Zoom(delta); }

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
#ifdef OSX
	ctrl |= input->IsKeyDown(KEY_LWIN) || input->IsKeyDown(KEY_RWIN);
#endif
	if ( code == KEY_S && ctrl ) Action(0);
	else if ( code == KEY_Z && ctrl ) Action(input->IsKeyDown(KEY_LSHIFT) ? 2 : 1);
	else if ( code == KEY_Y && ctrl ) Action(2);
	else if ( code == KEY_C && ctrl && selected >= 0 )
	{
		copying = catalog.at(chamber.items[selected].type).copyable;
		Message(copying ? "Select a destination" : "This item cannot be copied");
	}
	else if ( code == KEY_C || code == STEAMCONTROLLER_Y ) Action(3);
	else if ( code == KEY_F9 || code == STEAMCONTROLLER_START ) Action(4);
	else if ( code == KEY_Q && ctrl )
	{
		if ( CanQuitGame() || Plat_FloatTime() < confirmQuitUntil ) QuitGame();
		else RequestQuitGame(PUZZLEMAKER_QUIT_APPLICATION);
	}
	else if ( code == KEY_DELETE && selected >= 0 )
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
	else if ( code == KEY_P && face >= 0 )
	{
		history.Record(chamber);
		bool &b = chamber.grid.Portal(cell,face);
		b = !b;
		Changed();
	}
	else if ( code == KEY_EQUAL || code == KEY_PAD_PLUS ) EditFace(true);
	else if ( code == KEY_MINUS || code == KEY_PAD_MINUS ) EditFace(false);
	else if ( code == STEAMCONTROLLER_A || code == KEY_XBUTTON_A ) OnMousePressed(MOUSE_LEFT);
	else if ( code == STEAMCONTROLLER_DPAD_UP || code == KEY_UP ) viewport.Orbit(0,-12);
	else if ( code == STEAMCONTROLLER_DPAD_DOWN || code == KEY_DOWN ) viewport.Orbit(0,12);
	else if ( code == STEAMCONTROLLER_DPAD_LEFT || code == KEY_LEFT ) viewport.Orbit(-12,0);
	else if ( code == STEAMCONTROLLER_DPAD_RIGHT || code == KEY_RIGHT ) viewport.Orbit(12,0);
}

void CPuzzleMaker::OnKeyCodeReleased( ButtonCode_t code )
{
	if ( code == STEAMCONTROLLER_A || code == KEY_XBUTTON_A ) OnMouseReleased(MOUSE_LEFT);
}
}
