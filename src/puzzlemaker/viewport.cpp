#include "itemexitdoor.h"
#include "itemcatapult.h"
#include <cstdlib>
#include "itembarrieranchor.h"
#include "itembarrierhazard.h"
#include "itemgoo.h"
#include "itemrailplatform.h"
#include "itempistonplatform.h"
#include "itemangledpanel.h"
#include "viewport.h"
#include "baserenderable.h"
#include "wheelzoom.h"
#include "assets.h"
#include "studio.h"
#include "istudiorender.h"
#include "bone_setup.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imesh.h"
#include "tier1/callqueue.h"
#include "texture_group_names.h"
#include "vtf/vtf.h"
#include <cmath>
#include <utility>

namespace peti
{
namespace
{
Vector Point( Cell c ) { return Vector( c.x, c.y, c.z ); }

Vector Origin( const Item &item )
{
	return Point(item.pos) + Vector(0.5f,0.5f,0.5f) + Vector(item.local[0],item.local[1],item.local[2]);
}

// ResetTestChamber stores yaw relative to +Y. AngleVectors measures it from +X.
constexpr float InitialYaw = 90.0f - 22.5f;
constexpr float InitialPitch = 24.0f;
constexpr float InitialDistance = 39.0f;

struct Camera
{
	Vector eye, right, up, forward;
	Vector offset = Vector(0,0,0);
	float unitsPerPixel = 0;
	VMatrix view, projection;
	int width = 0, height = 0;

	void Fit( Cell size, float yaw, float pitch, float zoom )
	{
		Vector extent = Point(size) * 0.5f;
		float aspect = float(width) / height;
		AngleVectors( QAngle(pitch,yaw,0), &forward, &right, &up );
		const float halfWidth = tanf(DEG2RAD(10.0f))*aspect;
		const float distance = InitialDistance;
		unitsPerPixel = 2*halfWidth*distance/(zoom*width);
		eye = extent + offset - forward * (distance / zoom);
		view.Init( right.x, right.y, right.z, -DotProduct(right,eye),
		           up.x, up.y, up.z, -DotProduct(up,eye),
		           -forward.x, -forward.y, -forward.z, DotProduct(forward,eye),
		           0, 0, 0, 1 );
		MatrixBuildPerspectiveX( projection, RAD2DEG(2*atanf(halfWidth)), aspect, 0.05, 512 );
	}

	Vector Ray( int x, int y ) const
	{
		float u = (2.0f*(x+0.5f)/width - 1 + projection[0][2])/projection[0][0];
		float v = (1 - 2.0f*(y+0.5f)/height)/projection[1][1];
		return forward + right*u + up*v;
	}
};

struct PixelSource final : public ITextureRegenerator
{
	Image image;
	void Release() override { delete this; }
	void RegenerateTextureBits( ITexture *, IVTFTexture *vtf, Rect_t * ) override
	{
		if ( vtf->Width() == int(image.width) && vtf->Height() == int(image.height) )
			ImageLoader::ConvertImageFormat( image.rgba.data(), IMAGE_FORMAT_RGBA8888,
				vtf->ImageData(0,0,0), vtf->Format(), image.width, image.height );
	}
};

struct SurfaceMaterial
{
	IMaterial *material = nullptr;
	ITexture *texture = nullptr;
	std::string baseTexture;

	void Release()
	{
		if ( material )
		{
			material->DecrementReferenceCount();
			material->DeleteIfUnreferenced();
		}
		if ( texture )
		{
			texture->DecrementReferenceCount();
			texture->DeleteIfUnreferenced();
		}
	}
};

struct DrawVertex
{
	Vector point, normal;
	float u, v;
	Color color;
};
using Triangles = std::vector<DrawVertex>;

void DrawTriangles( IMatRenderContext *ctx, const Triangles &vertices )
{
	for ( size_t offset = 0; offset + 2 < vertices.size(); )
	{
		IMesh *mesh = ctx->GetDynamicMesh();
		// The dynamic mesh can have a larger stride than the material's
		// minimum format. Size each lock against its actual buffers.
		int maxVertices, maxIndices;
		ctx->GetMaxToRender(mesh,false,&maxVertices,&maxIndices);
		int limit = MIN(maxVertices,maxIndices) / 3;
		if ( limit < 1 ) return;
		int count = int(MIN( size_t(limit), (vertices.size()-offset)/3 ));
		bool normals = (mesh->GetVertexFormat() & VERTEX_NORMAL) != 0;
		CMeshBuilder builder;
		builder.Begin( mesh, MATERIAL_TRIANGLES, count );
		for ( int i = 0; i < count*3; ++i )
		{
			const DrawVertex &v = vertices[offset++];
			builder.Position3fv(v.point.Base());
			if ( normals )
				builder.Normal3fv(v.normal.Base());
			builder.Color4ub( v.color.r(), v.color.g(), v.color.b(), v.color.a() );
			builder.TexCoord2f( 0, v.u, v.v );
			builder.AdvanceVertex();
		}
		builder.End();
		mesh->Draw();
	}
}

void DrawQueued( IMaterialSystem *materials, const Triangles &vertices )
{
	CMatRenderContextPtr ctx(materials);
	DrawTriangles(ctx,vertices);
}

void Draw( IMatRenderContext *ctx, IMaterial *material, const Triangles &vertices )
{
	if ( !material || vertices.empty() ) return;
	ctx->Bind(material);
	DrawTriangles(ctx,vertices);
}

// CQP2EditorViewport::VertexShading (ELF 0x11e0a0, Mach-O 0x11f2b0).
// The two tangent offsets point from the open voxel towards a corner.
int CornerShade( const Grid &grid, Cell p, int face, Cell a, Cell b )
{
	if ( face == 5 ) return 0;
	int shade;
	if ( face == 2 )
	{
		shade = grid.Solid(p+a) + grid.Solid(p+b) + grid.Solid(p+a+b);
		if ( p.z < grid.Size().z-2 )
		{
			const Cell above = p+Cell(0,0,1);
			shade += grid.Solid(above) + grid.Solid(above+a) +
			         grid.Solid(above+b) + grid.Solid(above+a+b);
		}
	}
	else
	{
		const Cell side = a.z ? b : a;
		const Cell vertical = a.z ? a : b;
		if ( vertical.z > 0 && p.z == grid.Size().z-1 ) return 0;
		shade = grid.Solid(p+side) + grid.Solid(p+side+vertical);
		if ( vertical.z > 0 && grid.Solid(p+vertical) ) shade += 2;
	}
	return MIN(shade,3);
}

void ShadedTile( Triangles &out, const Grid &grid, Cell p, int face, Vector center,
                 Vector u, Vector v, Vector normal, Color base )
{
	// DrawTexturedSquareXYShaded (Mach-O 0x120bd4) uses four levels
	// and a fifth vertex at the mean color to avoid a diagonal crease.
	static const int level[] = {100,95,88,72};
	DrawVertex corners[4];
	int r = 0, g = 0, b = 0;
	for ( int i = 0; i < 4; ++i )
	{
		const bool right = i == 1 || i == 2, top = i >= 2;
		const Cell du = Grid::Normal((face+1)%3 + (right ? 0 : 3));
		const Cell dv = Grid::Normal((face+2)%3 + (top ? 0 : 3));
		const int scale = level[CornerShade(grid,p,face,du,dv)];
		Color color((base.r()*scale+50)/100,(base.g()*scale+50)/100,(base.b()*scale+50)/100);
		r += color.r();
		g += color.g();
		b += color.b();
		corners[i] = { center+(right ? u : -u)+(top ? v : -v), normal,
		               right ? 1.f : 0.f, top ? 0.f : 1.f, color };
	}
	const DrawVertex middle = {center,normal,0.5f,0.5f,Color(r/4,g/4,b/4)};
	for ( int i = 0; i < 4; ++i )
		out.insert(out.end(),{corners[i],corners[(i+1)%4],middle});
}

void Quad( Triangles &out, Vector center, Vector u, Vector v, Vector normal, Color bottom, Color top )
{
	const DrawVertex corners[] = {
		{ center-u-v, normal, 0, 1, bottom }, { center+u-v, normal, 1, 1, bottom },
		{ center+u+v, normal, 1, 0, top }, { center-u+v, normal, 0, 0, top }
	};
	for ( int i : { 0,1,2, 0,2,3 } )
		out.push_back(corners[i]);
}

void Quad( Triangles &out, Vector center, Vector u, Vector v, Vector normal, Color color )
{
	Quad(out,center,u,v,normal,color,color);
}

struct Hit
{
	Cell cell;
	int face, item;
	Vector a, b, c;
	bool Intersect( Vector eye, Vector dir, float &nearest ) const
	{
		const Vector e = b-a, f = c-a, p = CrossProduct(dir,f);
		float determinant = DotProduct(e,p);
		if ( fabsf(determinant) < 1e-8f )
			return false;
		Vector delta = eye-a, q = CrossProduct(delta,e);
		float u = DotProduct(delta,p) / determinant, v = DotProduct(dir,q) / determinant;
		if ( u < 0 || v < 0 || u+v > 1 )
			return false;
		float depth = DotProduct(f,q) / determinant;
		if ( depth < 0.05f || depth >= nearest )
			return false;
		nearest = depth;
		return true;
	}
};

struct RenderScope
{
	IMatRenderContext *ctx;
	MaterialFogMode_t fog;
	bool flashlight;
	RenderScope( IMatRenderContext *ctx ) : ctx(ctx), fog(ctx->GetFogMode()), flashlight(ctx->GetFlashlightMode())
	{
		ctx->FogMode(MATERIAL_FOG_NONE);
		ctx->SetFlashlightMode(false);
		for ( auto mode : { MATERIAL_PROJECTION, MATERIAL_VIEW, MATERIAL_MODEL } )
		{
			ctx->MatrixMode(mode);
			ctx->PushMatrix();
			ctx->LoadIdentity();
		}
	}
	~RenderScope()
	{
		for ( auto mode : { MATERIAL_PROJECTION, MATERIAL_VIEW, MATERIAL_MODEL } )
		{
			ctx->MatrixMode(mode);
			ctx->PopMatrix();
		}
		ctx->SetFlashlightMode(flashlight);
		ctx->FogMode(fog);
	}
	void SetCamera( const Camera &camera )
	{
		ctx->MatrixMode(MATERIAL_PROJECTION);
		ctx->LoadMatrix(camera.projection);
		ctx->MatrixMode(MATERIAL_VIEW);
		ctx->LoadMatrix(camera.view);
		ctx->MatrixMode(MATERIAL_MODEL);
	}
};
}

struct Viewport::Scene
{
	IFileSystem *fs;
	IMaterialSystem *materials;
	vgui::ISurface *surface;
	Camera camera;
	WheelZoom wheel;
	float yaw = InitialYaw, pitch = InitialPitch, zoom = 1;
	Cell size;
	bool highlight[Grid::MaxSize][Grid::MaxSize] = {};
	int highlightedFace = -1, plane = -1;
	int highlightedConnection = -1, menuOwner = -1;
	AnimatedIcons hearts, errors;
	IMDLCache *cache = nullptr;
	IStudioRender *studio = nullptr;
	struct Fixture
	{
		MDLHandle_t handle;
		Vector origin;
		QAngle angles;
	};
	std::map<std::string,MDLHandle_t> fixtureModels;
	std::vector<Fixture> fixtures;

	~Scene()
	{
		for ( const auto &entry : fixtureModels )
			if ( entry.second != MDLHANDLE_INVALID ) cache->Release(entry.second);
	}

	// Retail DrawDisplayListModel uses the compiled model. In particular
	// the office uses observation_window_01, unlike the old 3DS preview.
	bool AddFixture( const Item &item, const Model &model )
	{
		if ( !cache || !studio ) return false;
		if ( model.mesh != "observationroom.3ds" && model.mesh != "observation_office_1x1.3ds" &&
		     model.mesh != "doorentry.3ds" && model.mesh != "doorentrycoop2x.3ds" &&
		     model.mesh != "door.3ds" && model.mesh != "door_open.3ds" ) return false;
		MDLCACHE_CRITICAL_SECTION_(cache);
		auto inserted = fixtureModels.emplace(model.mesh,MDLHANDLE_INVALID);
		MDLHandle_t &handle = inserted.first->second;
		if ( inserted.second )
		{
			std::string path = "models/props_map_editor/" + model.mesh.substr(0,model.mesh.size()-4) + ".mdl";
			handle = cache->FindMDL(path.c_str());
		}
		if ( handle == MDLHANDLE_INVALID || cache->IsErrorModel(handle) ) return false;
		const studiohdr_t *hdr = cache->GetStudioHdr(handle);
		if ( !hdr || hdr->numbones != 1 || !cache->GetHardwareData(handle) ) return false;
		fixtures.push_back({handle,Origin(item),QAngle(item.angles.x,item.angles.y,item.angles.z)});
		return true;
	}

	void DrawFixtures( IMatRenderContext *ctx )
	{
		if ( fixtures.empty() ) return;
		MDLCACHE_CRITICAL_SECTION_(cache);
		// Supply a neutral ambient cube in the editor, independent of the loaded BSP.
		Vector ambient[6];
		for ( Vector &side : ambient ) side.Init(0.45f,0.45f,0.45f);
		studio->SetAmbientLightColors(ambient);
		studio->SetLocalLights(0,nullptr);
		for ( const Fixture &fixture : fixtures )
		{
			DrawModelInfo_t info = {};
			info.m_pStudioHdr = cache->GetStudioHdr(fixture.handle);
			info.m_pHardwareData = cache->GetHardwareData(fixture.handle);
			if ( !info.m_pStudioHdr || !info.m_pHardwareData ) continue;
			info.m_Decals = STUDIORENDER_DECAL_INVALID;
			// CPuzzleModel::SetupBones (Mach-O 0x1048ba..0x1049ac).
			// Even a single rigid bone can rotate in the default sequence.
			CStudioHdr header(info.m_pStudioHdr,cache);
			const int mask = BONE_USED_BY_ANYTHING_AT_LOD(0);
			float pose[MAXSTUDIOPOSEPARAM] = {};
			Studio_CalcDefaultPoseParameters(&header,pose,MAXSTUDIOPOSEPARAM);
			IBoneSetup setup(&header,mask,pose);
			Vector pos[MAXSTUDIOBONES];
			QuaternionAligned q[MAXSTUDIOBONES];
			setup.InitPose(pos,q);
			if ( header.GetNumSeq() ) setup.AccumulatePose(pos,q,0,0,1.0f,0,nullptr);
			CMatRenderData<matrix3x4a_t> bones(ctx,header.numbones());
			Studio_BuildMatrices(&header,fixture.angles,fixture.origin,pos,q,-1,1.0f/128.0f,bones.Base(),mask);
			studio->DrawModel(nullptr,info,bones.Base(),nullptr,nullptr,fixture.origin,
			                  STUDIORENDER_DRAW_ENTIRE_MODEL|STUDIORENDER_DRAW_NO_FLEXES|STUDIORENDER_DRAW_NO_SHADOWS);
		}
	}
	SelectionCursor cursor;
	std::map<std::string,Mesh> meshes;
	std::map<std::string,SurfaceMaterial> materialsByName;
	std::map<IMaterial *,Triangles> batches, translucentModels;
	Triangles glow, panes, rim, guides, shadow;
	struct Grip
	{
		enum Kind { Catapult, Piston, Track, Pane, Laser } kind;
		int owner, id; // Target index, piston end flag or local extent index.
		Vector position, axis;
	};
	std::vector<Grip> grips;
	std::vector<Hit> gripHits;
	std::map<IMaterial *,Triangles> gripMeshes;
	Grip pressed = {Grip::Catapult,-1,-1,Vector(0,0,0),Vector(0,0,1)};
	float pressCoordinate = 0;
	int pressX = 0, pressY = 0;
	int snapped = 0;
	bool changed = false;
	Chamber preview;

	// DragCatapultHandle (ELF 0x125c30) intersects the mouse ray with
	// an eye-facing plane through the grip. Allow any unit drag axis.
	bool GripCoordinate( int x, int y, float &coordinate ) const
	{
		Vector normal = camera.eye-pressed.position;
		normal -= pressed.axis*DotProduct(normal,pressed.axis);
		const Vector ray = camera.Ray(x,y);
		const float denom = DotProduct(normal,ray);
		if ( denom >= -1e-5f ) return false;
		const float t = -normal.LengthSqr()/denom;
		coordinate = DotProduct(camera.eye + ray*t,pressed.axis);
		return std::isfinite(coordinate);
	}

	// DrawHandleSelection5Way / DrawHandleSelectionQuad (ELF 0x121f50,
	// 0x121b80). Intersect the item plane, then fold all four selection
	// trapezoids onto one axis. The intervening band (name 10) and gaps
	// between the arrows leave the last configuration in place.
	int LaserConfigAt( const Item &item, int x, int y ) const
	{
		const Basis basis(item.angles);
		const Vector up = Point(basis.z), ray = camera.Ray(x,y);
		const float denom = DotProduct(up,ray);
		if ( fabsf(denom) < 1e-5f ) return -1;
		const Vector eye = camera.eye - (Origin(item)-up*0.25f);
		const float t = -DotProduct(up,eye)/denom;
		if ( t <= 0 ) return -1;
		const Vector hit = eye + ray*t;
		const float u = DotProduct(hit,Point(basis.x)), v = DotProduct(hit,Point(basis.y));
		const float along = MAX(fabsf(u),fabsf(v)), across = MIN(fabsf(u),fabsf(v));
		if ( along <= 0.25f*cosf(DEG2RAD(45.0f)) ) return 11;
		const float inner = 0.29f*cosf(DEG2RAD(30.0f)), outer = 20.0f*cosf(DEG2RAD(44.75f));
		if ( along < inner || along > outer ) return -1;
		const float nearWidth = 0.29f*sinf(DEG2RAD(30.0f)), farWidth = 20.0f*sinf(DEG2RAD(44.75f));
		if ( across > nearWidth + (along-inner)*(farWidth-nearWidth)/(outer-inner) ) return -1;
		if ( fabsf(u) > fabsf(v) ) return u < 0 ? 0 : 18;
		return v > 0 ? 9 : 27;
	}

	const Grip *PickGrip( int x, int y ) const
	{
		if ( grips.empty() ) return nullptr;
		const Vector ray = camera.Ray(x,y);
		float nearest = 512;
		const Grip *best = nullptr;
		for ( const Hit &hit : gripHits )
			if ( hit.Intersect(camera.eye,ray,nearest) )
				best = &grips[hit.item];
		return best;
	}

	std::vector<Hit> hits;
	std::vector<Hit> gooHits;
	bool routesCached = false;
	ConnectionSigns signs, exitSigns;
	IndicatorPanels panels;
	IndicatorRoutes routes;
	std::map<IMaterial *,Triangles> signage;
	Triangles fullDots, turnDots, outlines;

	IMaterial *Material( const std::string &name, bool translucent = false )
	{
		const std::string key = translucent ? name+"#alpha" : name;
		auto found = materialsByName.find(key);
		if ( found != materialsByName.end() )
			return found->second.material;
		SurfaceMaterial &entry = materialsByName[key];
		const std::string stem = name.substr(0,name.find_last_of('.'));
		const std::string id = "__peti_" + stem + (translucent ? "_alpha" : "");
		std::string &baseTexture = entry.baseTexture;
		baseTexture = "white";
		const bool glass = name == "barrier_preview";
		if ( translucent )
		{
			// Share the original texture with its opaque anchor.
			Material(name);
			baseTexture = materialsByName.at(name).baseTexture;
		}
		else if ( !name.empty() && !glass )
		{
			CUtlBuffer data;
			Image image;
			if ( fs->ReadFile(("materials/puzzlemaker/"+name).c_str(),"GAME",data) &&
			     LoadPNG(static_cast<const uint8_t *>(data.Base()),data.TellPut(),image) )
			{
				entry.texture = materials->CreateProceduralTexture( id.c_str(), TEXTURE_GROUP_OTHER,
					image.width, image.height, IMAGE_FORMAT_RGBA8888, TEXTUREFLAGS_NOMIP | TEXTUREFLAGS_NOLOD );
				if ( !IsErrorTexture(entry.texture) )
				{
					PixelSource *source = new PixelSource;
					source->image = std::move(image);
					entry.texture->SetTextureRegenerator(source);
					entry.texture->Download();
					baseTexture = id;
				}
			}
			if ( IsErrorTexture(entry.texture) )
			{
				// The stock arrow and undeployed glass reference PNG names
				// in editoritems.txt but ship as VTFs in the DLC2 VPK.
				const std::string packed = "models/props_map_editor/" + stem;
				if ( fs->FileExists(("materials/"+packed+".vtf").c_str(),"GAME") )
					baseTexture = packed;
				else
					Warning( "PuzzleMaker: unable to load texture %s\n", name.c_str() );
			}
		}
		KeyValues *params = new KeyValues("UnlitGeneric");
		params->SetString( "$basetexture", baseTexture.c_str() );
		if ( translucent || glass || name.find("antline_circle_") == 0 || name.find("signage_shape_") == 0 )
		{
			params->SetInt("$translucent",1);
			params->SetInt("$vertexalpha",1);
		}
		params->SetInt( "$vertexcolor", 1 );
		params->SetInt( "$nocull", 1 );
		params->SetInt( "$receiveflashlight", 1 );
		entry.material = materials->CreateMaterial(id.c_str(),params);
		entry.material->Refresh();
		return entry.material;
	}

	const Mesh &ModelMesh( const std::string &name )
	{
		auto found = meshes.find(name);
		if ( found != meshes.end() )
			return found->second;
		Mesh &mesh = meshes[name];
		CUtlBuffer data;
		if ( (!fs->ReadFile(("models/puzzlemaker/"+name).c_str(),"GAME",data) &&
		      !fs->ReadFile(("models/puzzlemaker/selection_"+name).c_str(),"GAME",data)) ||
		     !Load3DS(static_cast<const uint8_t *>(data.Base()),data.TellPut(),mesh) )
			Warning( "PuzzleMaker: unable to load model %s\n", name.c_str() );
		return mesh;
	}

	// Edges where two exposed faces meet. A pair of hidden faces leaves
	// a dotted guide. A single hidden face exposes the wall thickness.
	void BuildEdges( const Grid &grid, Cell cell, int face, Vector center, Vector normal, bool visible )
	{
		for ( int other = 0; other < 6; ++other )
		{
			if ( other%3 == face%3 || (!visible && other < face) || !grid.Exposed(cell,other) )
				continue;
			Vector outward = Point(Grid::Normal(other));
			Vector edge = center + outward*0.5f;
			if ( DotProduct(camera.eye-edge,outward) < 0 ) continue;
			Vector along = CrossProduct(normal,outward);
			if ( visible )
			{
				const float thickness = 0.18f;
				Vector a = edge-along*0.5f, b = edge+along*0.5f;
				// Join two visible walls at the outside corner of the cut.
				const int axis = 3 - face%3 - other%3;
				for ( int end : { axis, axis+3 } )
				{
					if ( !grid.Exposed(cell,end) ) continue;
					Vector side = Point(Grid::Normal(end));
					if ( DotProduct(camera.eye-edge,side) >= 0.5f ) continue;
					Vector &endpoint = DotProduct(along,side) > 0 ? b : a;
					endpoint += side*thickness;
				}
				Vector mid = (a+b)*0.5f, span = (b-a)*0.5f;
				Vector halfDepth = normal*(thickness*0.5f);
				Quad(rim,mid-halfDepth,span,halfDepth,outward,Color(106,106,105));
				Quad(rim,mid-normal*thickness,span,normal*0.018f,outward,Color(59,59,58));
			}
			else
			{
				Vector across = CrossProduct(along,camera.forward);
				if ( VectorNormalize(across) == 0 ) continue;
				across *= camera.unitsPerPixel*0.7f;
				for ( int i = 0; i < 8; ++i )
					Quad(guides,edge+along*((i-3.5f)/8),along*0.03125f,across,-camera.forward,Color(44,44,44,72));
			}
		}
	}

	// Project each occupied column only once, even in a multilevel room.
	// Merge runs before sampling the penumbra so the shadow follows cutouts.
	void BuildFootprint( const Grid &grid )
	{
		if ( camera.eye.z <= 0 ) return;
		for ( int y = 0; y < size.y; ++y )
		{
			int start = -1;
			for ( int x = 0; x <= size.x; ++x )
			{
				int z = 0;
				while ( z < size.z && grid.Solid(Cell(x,y,z)) ) ++z;
				if ( z < size.z )
				{
					if ( start < 0 ) start = x;
					continue;
				}
				if ( start < 0 ) continue;
				// Linear interpolation between samples avoids visible bands.
				// Adjacent runs have complementary weights over their shared edge.
				const float offsets[] = { -0.5f,-0.25f,0.25f,0.5f };
				const float weights[] = { 0,0.14f,0.86f,1 };
				auto sample = [&](int i, int j) -> DrawVertex {
					int u = i < 4 ? i : 7-i, v = j < 4 ? j : 7-j;
					float px = i < 4 ? start+offsets[u] : x-offsets[u];
					float py = j < 4 ? y+offsets[v] : y+1-offsets[v];
					int alpha = int(56*weights[u]*weights[v]+0.5f);
					return { Vector(px,py,-1.25f),Vector(0,0,1),0,0,Color(0,0,0,alpha) };
				};
				for ( int j = 0; j < 7; ++j )
					for ( int i = 0; i < 7; ++i )
					{
						if ( j == 3 || (i == 3 && x-start == 1) ) continue;
						DrawVertex a = sample(i,j), b = sample(i+1,j);
						DrawVertex c = sample(i+1,j+1), d = sample(i,j+1);
						shadow.insert(shadow.end(),{a,b,c,a,c,d});
					}
				start = -1;
			}
		}
	}

	void BuildWalls( const Chamber &room )
	{
		const Grid &grid = room.grid;
		const GooVolume goo(room);
		// The horizontal plane is only pickable while positioning
		// CanAnchorOnGoo items (Mach-O 0x2842e). It selects the cell
		// above the water, even when the real floor is far below.
		gooHits.clear();
		for ( Cell p : goo.surfaces )
		{
			Cell above = p + Cell(0,0,1);
			if ( grid.Solid(above) ) continue;
			// InitQuad uses the grid boundary (ELF 0x754c1), a
			// quarter cell higher than the visible liquid.
			const Vector base = Point(above);
			const Vector u(1,0,0), v(0,1,0);
			gooHits.push_back({above,2,-1,base,base+u,base+u+v});
			gooHits.push_back({above,2,-1,base,base+u+v,base+v});
		}
		Triangles &walls = batches[Material("grid0.png")];
		Triangles &black = batches[Material("grid0b.png")];
		Triangles &floor = batches[Material("grid3.png")];
		Triangles &darkFloor = batches[Material("grid3b.png")];
		for ( int x = 0; x < size.x; ++x )
			for ( int y = 0; y < size.y; ++y )
				for ( int z = 0; z < size.z; ++z )
				{
					Cell p(x,y,z);
					if ( grid.Solid(p) )
						continue;
					const bool wet = goo.Contains(p);
					const bool top = wet && goo.Surface(p);
					for ( int face = 0; face < 6; ++face )
					{
						Cell step = Grid::Normal(face);
						if ( !grid.Solid(p+step) )
							continue;
						Vector normal = -Point(step);
						Vector center = Point(p) + Vector(0.5f,0.5f,0.5f) - normal*0.5f;
						bool visible = DotProduct(camera.eye-center,normal) > 0;
						BuildEdges(grid,p,face,center,normal,visible);
						if ( !visible )
							continue;
						Vector u = Point(Grid::Normal((face+1)%3))*0.5f;
						Vector v = Point(Grid::Normal((face+2)%3))*0.5f;
						hits.push_back( {p,face,-1,center-u-v,center+u-v,center+u+v} );
						hits.push_back( {p,face,-1,center-u-v,center+u+v,center-u+v} );
						bool marked = face == highlightedFace && p.Axis(face%3) == plane &&
						              highlight[p.Axis((face+1)%3)][p.Axis((face+2)%3)];
						bool white = grid.At(face < 3 ? p : p+step).portal[face%3];
						int shade = (white ? 202 : 181) + int(32*normal.z - 23*fabsf(normal.x));
						Color tile = marked ? Color(102,206,244) : Color(shade,shade,shade);
						Triangles &lightTiles = face == 2 ? floor : walls;
						Triangles &darkTiles = face == 2 ? darkFloor : black;
						ShadedTile(white || marked ? lightTiles : darkTiles,grid,p,face,center,u,v,normal,tile);
						// RenderGooSurfaces (ELF 0x74a60, Mach-O 0x27f70)
						// tints exposed walls and floors in the translucent pass.
						// The surface row leaves the top quarter of a wall dry.
						if ( wet && !(top && face == 5) )
						{
							Vector c = center + normal*0.001f;
							Vector a = u, b = v;
							if ( top && face%3 != 2 )
							{
								c.z -= 0.125f;
								a.z *= 0.75f;
								b.z *= 0.75f;
							}
							Quad(panes,c,a,b,normal,Color(129,158,167,150));
						}
						if ( marked )
							Quad(glow,center,u,v,normal,Color(56,162,255));
					}
				}
	}

	void BuildModel( const Item &item, const Definition &def, int index, bool selected, size_t modelIndex, int alpha = 255 )
	{
		const SubType *sub = item.Variant(def);
		if ( !item.Active() || !sub || modelIndex >= sub->models.size() ) return;
		const Model &model = sub->models[modelIndex];
		const Mesh &mesh = ModelMesh(model.mesh);
		if ( mesh.vertices.empty() )
			return;
		// Keep the authoring mesh for picking and selection outlines.
		const bool fixture = alpha == 255 && AddFixture(item,model);
		const bool translucent = alpha != 255 || (modelIndex == 1 && item.type == "ITEM_GOO");
		Triangles *batch = fixture ? nullptr : &(translucent ? translucentModels : batches)[Material(model.texture,translucent)];
		matrix3x4_t transform;
		AngleMatrix( QAngle(item.angles.x,item.angles.y,item.angles.z), Origin(item), transform );
		Vector down;
		VectorRotate(Vector(0,0,-1),transform,down);
		int face = 0;
		for ( int f = 1; f < 6; ++f )
			if ( DotProduct(down,Point(Grid::Normal(f))) > DotProduct(down,Point(Grid::Normal(face))) )
				face = f;
		for ( size_t i = 0; i < mesh.vertices.size(); i += 3 )
		{
			Vector points[3], normal;
			VectorRotate( mesh.vertices[i].normal, transform, normal.Base() );
			float light = MAX( 0.0f, DotProduct(normal, Vector(-0.4f,-0.5f,0.76f)) );
			int shade = 160 + int(94*light);
			for ( size_t j = i; j < i+3; ++j )
			{
				const Vertex &v = mesh.vertices[j];
				Vector pos;
				VectorTransform(v.position,transform,pos.Base());
				DrawVertex vertex = { pos, normal, v.uv[0], 1-v.uv[1], Color(shade,shade,shade,alpha) };
				points[j-i] = pos;
				if ( batch ) batch->push_back(vertex);
				if ( selected )
				{
					vertex.color = Color(58,180,255);
					glow.push_back(vertex);
				}
			}
			hits.push_back( {item.pos,face,index,points[0],points[1],points[2]} );
		}
	}

	void BuildBarrier( const Chamber &chamber, const BarrierLayout &layout, int index, bool selected )
	{
		const auto *pane = layout.Get(index);
		if ( !pane ) return;
		const Item &item = chamber.items[index];
		const Basis basis(item.angles);
		const Vector normal = Point(basis.x);
		const Vector u = Point(basis.y)*0.5f, v = Point(basis.z)*0.5f;
		const bool grate = pane->grate;
		Triangles &frame = batches[Material("")];
		const Color edge = selected ? Color(31,177,242) : Color(63,79,91);
		int face = 0;
		while ( face < 6 && !(Grid::Normal(face) == basis.Apply({0,0,-1})) ) ++face;
		if ( face == 6 ) return;
		for ( Cell p : pane->tiles )
		{
			if ( layout.At(p,basis.x) != pane ) continue;
			const Vector center = Point(p)+Vector(0.5f,0.5f,0.5f)-normal*(63.0f/128);
			if ( !grate )
				Quad(panes,center,u,v,normal,selected ? Color(22,165,251,110) : Color(86,186,222,72));
			// RenderFrames (ELF 0xc3c80) suppresses interior seams
			// between coplanar tiles of the same subtype.
			for ( int sign : {-1,1} )
			{
				auto border = [&](Cell dir) {
					return layout.NeedsBorder(*pane,p,dir) || layout.At(p+dir,dir);
				};
				if ( border(basis.Apply({0,sign,0})) )
					Quad(frame,center+u*sign,u*0.022f,v,normal,edge);
				if ( border(basis.Apply({0,0,sign})) )
					Quad(frame,center+v*sign,u,v*0.022f,normal,edge);
			}
			if ( grate )
			{
				for ( int i = 1; i < 7; ++i )
				{
					float t = i*2.0f/7-1.0f;
					Quad(frame,center+u*t,u*0.008f,v,normal,edge);
					Quad(frame,center+v*t,u,v*0.008f,normal,edge);
				}
			}
			hits.push_back({p,face,index,center-u-v,center+u-v,center+u+v});
			hits.push_back({p,face,index,center-u-v,center+u+v,center-u+v});
		}
	}

	// DrawLine (ELF 0x110ef0) uses ComputePixelWidthAtPoint (Mach-O
	// 0x1253b0) at both ends so a receding line stays the same width.
	void FieldLine( Vector a, Vector b, float pixels, Color color )
	{
		const Vector eyeA = a-camera.eye, eyeB = b-camera.eye;
		const float da = DotProduct(eyeA,camera.forward), db = DotProduct(eyeB,camera.forward);
		if ( da <= 0.05f && db <= 0.05f ) return;
		if ( da < 0.05f ) a += (b-a)*((0.05f-da)/(db-da));
		if ( db < 0.05f ) b += (a-b)*((0.05f-db)/(da-db));
		Vector across = CrossProduct(b-a,a-camera.eye);
		if ( VectorNormalize(across) < 1e-6f ) return;
		across *= pixels / (camera.height*camera.projection[1][1]);
		const Vector u = across*MAX(da,0.05f), v = across*MAX(db,0.05f);
		for ( const Vector &p : { a-u,a+u,b+v, a-u,b+v,b-v } )
			panes.push_back({p,-camera.forward,0,0,color});
	}

	void BuildHazard( const Chamber &chamber, const Definition &def, int index, bool selected )
	{
		std::vector<HazardLine> lines;
		if ( !HazardLines(chamber,index,lines) ) return;
		const Item &item = chamber.items[index];
		const Basis basis(item.angles);
		const Vector normal = Point(basis.x), right = Point(basis.y), up = Point(basis.z);
		const Vector u = right*0.45f;
		const int type = HazardType(item.properties);
		const bool laser = type == 1;
		// The seven plane colors start white. Only types 0 and 1
		// install a palette (ELF 0xc9c6f, Mach-O 0x9d395).
		auto planeColor = [type]( Color fizzler, Color laserField ) {
			return type == 0 ? fizzler : type == 1 ? laserField : Color(255,255,255,255);
		};
		auto start = item.properties.find("ITEM_PROPERTY_START_ENABLED");
		const bool enabled = start == item.properties.end() || start->second != "0";

		// RenderPlanes (ELF 0xc9b00, Mach-O 0x9d240). Only the anchor
		// has a short gradient. Each emitter pair has its own outline.
		if ( enabled )
			Quad(panes,Origin(item),u,up*0.45f,normal,
			     planeColor(Color(58,141,204,180),Color(255,0,0,180)),
			     planeColor(Color(58,141,204,0),Color(255,0,0,0)));
		int face = 0;
		while ( face < 6 && !(Grid::Normal(face) == basis.Apply({0,0,-1})) ) ++face;
		if ( face == 6 ) return;
		for ( const HazardLine &line : lines )
		{
			Item from = item, to = item;
			from.pos = line.Position(item,line.first);
			to.pos = line.Position(item,line.last);
			to.angles.z = (to.angles.z%360+180)%360;
			// RenderTranslucent (0xcb4e0) skips the opaque anchor.
			BuildModel(from,def,index,selected,0,line.y == 0 ? 255 : 100);
			BuildModel(to,def,index,selected,0,100);
			const Vector center = (Origin(from)+Origin(to))*0.5f;
			const Vector v = up*(line.Length()*0.5f-0.02f);
			if ( enabled )
				Quad(panes,center,u,v,normal,planeColor(Color(58,164,240,24),Color(255,96,32,24)));
			for ( int side : {-1,1} )
			{
				const Vector edge = center+u*side;
				if ( selected && line.y == (side < 0 ? lines.front().y : lines.back().y) )
					Quad(panes,center+u*(0.875f*side),u*0.125f,v,normal,
					     planeColor(Color(58,164,240,75),Color(255,64,64,75)));
				if ( enabled )
				{
					FieldLine(edge-v,edge+v,1,planeColor(Color(193,240,255,60),Color(255,64,32,60)));
					FieldLine(edge-v,edge+v,5,planeColor(Color(59,102,139,30),Color(255,102,139,30)));
				}
				else
					FieldLine(edge-v,edge+v,2,selected ? planeColor(Color(142,156,172,240),Color(255,156,172,240))
					                                    : planeColor(Color(132,147,174,128),Color(255,147,174,128)));
			}
			// RenderHandleLines (0xc9a70) stays on the anchor row even
			// when adjacent emitters terminate at different heights.
			if ( selected && line.y == 0 )
			{
				const Vector a = center+right*(lines.front().y-0.30f);
				const Vector b = center+right*(lines.back().y+0.30f);
				FieldLine(a,b,4,laser ? Color(236,111,98,115) : Color(97,190,237,115));
				FieldLine(a,b,1,laser ? Color(253,231,231,225) : Color(224,239,246,225));
				FieldLine(center-up*0.25f,center+up*0.25f,1,
				          laser ? Color(233,184,179,145) : Color(178,216,234,185));
			}
			// Keep the full cell selectable across the gap between rows.
			const Vector w = right*0.5f, h = up*(line.Length()*0.5f);
			hits.push_back({item.pos,face,index,center-w-h,center+w-h,center+w+h});
			hits.push_back({item.pos,face,index,center-w-h,center+w+h,center-w+h});
		}
	}

	void BuildItem( const Chamber &chamber, const BarrierLayout &barriers,
	                const Definition &def, int index, bool selected )
	{
		const Item &item = chamber.items[index];
		if ( !item.Active() || def.pseudoHandle ) return;
		if ( item.type == "ITEM_GOO" )
		{
			// RenderOpaque / RenderTranslucent (ELF 0xdb1e0, 0xdb280)
			// keep the marker upright even when its anchor is a wall.
			// The water mesh carries its own per-texel alpha.
			Item marker = item;
			marker.angles = {};
			BuildModel(marker,def,index,selected,0);
			BuildModel(marker,def,index,selected,1);
			return;
		}
		if ( item.type == "ITEM_BARRIER_HAZARD" ) return BuildHazard(chamber,def,index,selected);
		if ( item.type == "ITEM_BARRIER" ) BuildBarrier(chamber,barriers,index,selected);
		if ( item.type == "ITEM_PISTON_PLATFORM" )
		{
			std::vector<PistonModel> parts;
			if ( PistonModels(chamber,index,parts) )
			{
				const Cell normal = Basis(item.angles).z;
				for ( const auto &part : parts )
				{
					Item segment = item;
					for ( int i = 0; i < 3; ++i ) segment.local[i] += normal.Axis(i)*part.offset;
					BuildModel(segment,def,index,selected,part.index);
				}
				return;
			}
		}
		if ( item.type == "ITEM_RAIL_PLATFORM" )
		{
			Rail rail;
			if ( rail.Read(chamber,index) )
			{
				Item track = item;
				// The long axis of arm_motionplatform_rail.3ds is local Y.
				if ( !rail.axis ) RotateOnSurface(track);
				for ( int i = 0; i <= rail.Length(); ++i )
				{
					track.pos = rail.Position(item,i);
					BuildModel(track,def,index,selected,1);
				}
			}
		}
		int model = IsAngledPanel(item) ? AngledPanelModel(item) : 0;
		if ( item.type == "ITEM_DROPPER_PAINT" )
		{
			auto paint = item.properties.find("ITEM_PROPERTY_PAINT_TYPE");
			if ( paint != item.properties.end() && paint->second.size() == 1 &&
			     paint->second[0] >= '0' && paint->second[0] <= '3' )
				model = paint->second[0]-'0';
		}
		if ( IsExitDoor(item) && ExitOpen(item) ) model = 1;
		if ( item.type == "ITEM_PANEL_CLEAR" && model >= 8 ) model -= 8;
		BuildModel(item,def,index,selected,model < 0 ? 0 : model);
	}

	template <typename Curve>
	void DottedArc( Triangles &lines, Color color, Curve at )
	{
		for ( int i = 0; i < 21; i += 2 )
		{
			Vector a = at(i/21.0f), b = at((i+1)/21.0f);
			Vector width = CrossProduct(b-a,camera.forward);
			VectorNormalize(width);
			Quad(lines,(a+b)*0.5f,(b-a)*0.5f,width*0.029f,-camera.forward,color);
		}
	}

	void DrawGripMesh( const Mesh &mesh, const Model &model, const matrix3x4_t &transform,
	                   float scale, Color color )
	{
		Triangles &batch = gripMeshes[Material(model.texture)];
		for ( const Vertex &v : mesh.vertices )
		{
			Vector normal, pos;
			VectorRotate(v.normal,transform,normal.Base());
			VectorTransform(Vector(v.position[0],v.position[1],v.position[2])*scale,transform,pos);
			float light = MAX(0.0f,DotProduct(normal,Vector(-0.4f,-0.5f,0.76f)));
			int shade = 160+int(94*light);
			Color tint(shade*color.r()/255,shade*color.g()/255,shade*color.b()/255);
			batch.push_back({pos,normal,v.uv[0],1-v.uv[1],tint});
		}
	}

	void BuildGrip( const Grip &grip, const Model &model, const Vector &origin,
	                const Vector &forward, const Vector &up, float scale = 1.0f )
	{
		// DrawHandles (Mach-O 0x11a3e4). A parallel view has no
		// usable projection of the drag axis. Lasers slide in a plane.
		if ( grip.kind != Grip::Laser && fabsf(DotProduct(camera.forward,grip.axis)) >= 0.97f ) return;
		const Mesh &mesh = ModelMesh(model.mesh);
		if ( mesh.vertices.empty() ) return;
		const matrix3x4_t transform(forward,CrossProduct(up,forward),up,origin);
		DrawGripMesh(mesh,model,transform,scale,grip.kind == Grip::Catapult ? Color(255,228,68) : Color(255,255,255));
		const Mesh &selection = ModelMesh("selection_"+model.mesh);
		const int index = int(grips.size());
		grips.push_back(grip);
		for ( size_t i = 0; i+2 < selection.vertices.size(); i += 3 )
		{
			Vector points[3];
			for ( int j = 0; j < 3; ++j )
				VectorTransform(selection.vertices[i+j].position,transform,points[j].Base());
			gripHits.push_back({Cell(),-1,index,points[0],points[1],points[2]});
		}
	}

	void BuildCatapultGrip( const Connection &link, const Vector &position )
	{
		const Vector up(0,0,1);
		BuildGrip({Grip::Catapult,link.sender,link.receiver,position,up},
		          {"handle_grip_sphere.3ds",""},position,Vector(1,0,0),up);
	}

	void BuildExtentGrips( const Chamber &room, const Catalog &catalog, int index )
	{
		if ( size_t(index) >= room.items.size() ) return;
		const Item &item = room.items[index];
		auto base = catalog.find(item.type);
		if ( base != catalog.end() && base->second.movementHandle == "HANDLE_5_POSITIONS" )
		{
			// DrawHandles (Mach-O 0x11aa3f, 0x11ade5). Only the diamond
			// starts a drag. The five-way guide appears during the gesture.
			const Basis basis(item.angles);
			const Vector up = Point(basis.z), forward = Point(basis.x), origin = Origin(item);
			Vector pos = origin-up*0.25f;
			if ( item.type.find("_OFFSET") != std::string::npos ) pos -= forward*0.5f;
			BuildGrip({Grip::Laser,index,0,pos,up},{"handle_grip_diamond.3ds",""},pos,forward,up);
			if ( pressed.kind == Grip::Laser && pressed.owner == index )
			{
				const Model guide = {"handle5way.3ds",""};
				const matrix3x4_t transform(forward,Point(basis.y),up,origin);
				DrawGripMesh(ModelMesh(guide.mesh),guide,transform,1.0f,Color(255,255,128));
			}
			return;
		}
		const bool piston = item.type == "ITEM_PISTON_PLATFORM";
		if ( !piston && item.type != "ITEM_RAIL_PLATFORM" && !IsBarrier(item) ) return;
		auto def = catalog.find(item.type+"_EXTENT");
		if ( def == catalog.end() || def->second.subtypes.empty() ) return;
		const auto &models = def->second.subtypes.front().models;
		const Basis basis(item.angles);
		const Vector up = Point(basis.z), forward = Point(basis.x);
		if ( piston )
		{
			std::vector<PistonGrip> handles;
			if ( models.size() < 2 || !PistonGrips(room,index,handles) ) return;
			for ( const PistonGrip &handle : handles )
			{
				Vector pos = Origin(item)+up*(handle.offset-0.5f);
				if ( handle.descending ) pos += (forward-Point(basis.y))*0.25f;
				const Vector direction = handle.descending && handle.end ? -up : up;
				// destination_arrow is authored in map units, its selection
				// mesh and the other handles are already in voxel units.
				BuildGrip({Grip::Piston,index,int(handle.end),pos,up},models[handle.end],pos,
				          forward,direction,handle.end ? 1.0f/128 : 1.0f);
			}
		}
		else if ( IsBarrier(item) )
		{
			std::vector<BarrierGrip> handles;
			if ( models.empty() || !BarrierGrips(room,index,handles) ) return;
			for ( const BarrierGrip &handle : handles )
			{
				const Vector axis = Point(handle.direction);
				const Vector pos = Point(handle.pos)+Vector(0.5f,0.5f,0.5f)+axis*handle.outward+
				                   forward*handle.normal+up*handle.midpoint;
				BuildGrip({Grip::Pane,index,handle.id,pos,axis},models.front(),pos,-axis,forward);
			}
		}
		else
		{
			std::vector<RailGrip> handles;
			if ( models.empty() || !RailGrips(room,index,handles) ) return;
			for ( const RailGrip &handle : handles )
			{
				const Vector axis = Point(handle.direction);
				const Vector pos = Point(handle.pos)+Vector(0.5f,0.5f,0.5f)+axis*handle.outward+up*handle.normal;
				BuildGrip({Grip::Track,index,handle.id,pos,axis},models.front(),pos,-axis,up);
			}
		}
	}

	// RenderArc (ELF 0xd0340) samples the same 21 intervals as paint.
	// Use distance/speed for flight time and an upward velocity offset
	// that brings the arc back to the target at the end of the flight.
	void CatapultArc( const Connection &link, const Item &plate, const Item &target, bool selected )
	{
		const Cell n = Basis(plate.angles).z, t = Basis(target.angles).z;
		if ( n == t && plate.pos == target.pos ) return;
		Vector start = Point(plate.pos)+Vector(0.5f,0.5f,0.5f)-Point(n)*0.5f;
		Vector end = Point(target.pos)+Vector(0.5f,0.5f,0.5f)-Point(t)*0.5f;
		Vector delta = end-start;
		Color color(255,255,255,selected ? 255 : 75);
		const bool opposite = OppositeTarget(plate,target);
		if ( opposite || n.z < 0 )
		{
			// GetCatapultHandlePosition (Mach-O 0xaa1e5) uses the apex
			// as the end of the guide for a vertical launch.
			if ( opposite )
			{
				delta = Point(n)*plate.catapultHeight;
				color = Color(85,91,99,255);
				if ( selected ) BuildCatapultGrip(link,start+delta);
			}
			else color = Color(255,70,55,255);
			DottedArc(guides,color,[&]( float u ) { return start+delta*u; });
			return;
		}
		auto prop = plate.properties.find("ITEM_PROPERTY_CATAPULT_SPEED");
		float speed = prop == plate.properties.end() ? 500.0f : std::strtof(prop->second.c_str(),nullptr);
		if ( !std::isfinite(speed) || speed <= 0 ) return;
		float time = MAX(1.0f,delta.Length())*128.0f/speed;
		float lift = 300.0f/128.0f*time*time;
		if ( !std::isfinite(lift) || lift > 4*Grid::MaxSize ) return;
		auto point = [&]( float u ) {
			return start + delta*u + Vector(0,0,lift*u*(1-u));
		};
		DottedArc(guides,color,point);
		if ( selected ) BuildCatapultGrip(link,point(0.5f));
	}

	void PaintArc( Triangles &lines, const Item &dropper, const Item &splat, Color color )
	{
		// ELF 0xdf810 draws alternating segments of a 21-step arc. The
		// guide starts at the mounting plane, but the launch speed is
		// measured from the nozzle, 48 map units in front of that plane.
		Vector normal = Point(Basis(dropper.angles).z);
		Vector start = Point(dropper.pos)+Vector(0.5f,0.5f,0.5f)-normal*0.5f;
		Vector target = Point(splat.pos)+Vector(0.5f,0.5f,0.5f)-Point(Basis(splat.angles).z)*0.5f;
		float travel = DotProduct(target-start,normal)-48.0f/128.0f;
		auto at = [&]( float t ) {
			return start + normal*(travel*t) + Vector(0,0,(target.z-start.z)*t*t);
		};
		DottedArc(lines,color,at);
	}

	void CacheIndicators( const Chamber &chamber, const Catalog &catalog )
	{
		exitSigns.clear();
		routes = LayoutIndicators(chamber,catalog,&signs,&panels,chamber.Cooperative() ? nullptr : &exitSigns);
		routesCached = true;
	}

	// SignagePanel_t::Init and DrawSignage (ELF 0x8a040 and 0x87000).
	// The original glTexCoord2f wrapper (Mach-O 0xffda0) inverts V,
	// putting texture (0,0) at center - u + v just like Quad.
	void BuildSignage( Cell pos, Cell axis, int face, const char *texture )
	{
		const Vector normal = -Point(Grid::Normal(face));
		const Vector center = Point(pos)/128.0f + normal*0.02f;
		if ( DotProduct(camera.eye-center,normal) <= 0 ) return;
		const Vector u = Point(axis)*0.1125f;
		Quad(signage[Material(texture)],center,u,CrossProduct(normal,u),normal,Color(255,255,255,255));
	}

	// DrawAntLine (Mach-O 0x3ac50) draws the path texture first, then
	// texture 2 over the same dots. Keep both passes out of shadow depth.
	void BuildIndicator( const IndicatorStrip &strip, Color color )
	{
		Vector normal = -Point(Grid::Normal(strip.face));
		Vector center = Point(strip.center)/128.0f + normal*0.01f;
		if ( DotProduct(camera.eye-center,normal) <= 0 ) return;
		Vector v = Point(strip.axis)*0.0625f, u = CrossProduct(v,normal);
		for ( int i = 0; i < strip.dots; ++i )
		{
			Vector pos = center + v*float(2*i+1-strip.dots);
			Quad(strip.corner ? turnDots : fullDots,pos,-u,-v,normal,color);
			Quad(outlines,pos,-u,-v,normal,color);
		}
	}

	void BuildLinks( const Chamber &chamber, const Catalog &catalog, int selected )
	{
		// DrawExitSignage (Mach-O 0xb8070) uses the same 0.1125 half-size
		// and 0.02 wall offset as the connection symbols.
		if ( !routesCached ) CacheIndicators(chamber,catalog);
		for ( const auto &pair : exitSigns )
			for ( const ConnectionSign &sign : pair.second )
				BuildSignage(sign.center,sign.axis,sign.face,sign.texture);
		Triangles &lines = batches[Material("")];
		for ( size_t i = 0; i < chamber.connections.size(); ++i )
		{
			const Connection &link = chamber.connections[i];
			if ( size_t(link.sender) >= chamber.items.size() || size_t(link.receiver) >= chamber.items.size() )
				continue;
			if ( link.type == "CONNECTION_BARRIER_ANCHOR_TO_EXTENT" ) continue;
			if ( !chamber.items[link.sender].Active() || !chamber.items[link.receiver].Active() )
				continue;
			bool active = link.sender == selected || link.receiver == selected;
			if ( link.type == "CONNECTION_CATAPULT_TARGET" )
			{
				const Item &plate = chamber.items[link.sender];
				CatapultArc(link,plate,chamber.items[link.receiver],active);
				continue;
			}
			if ( !active && link.type != "CONNECTION_STANDARD" && link.type != "CONNECTION_TBEAM_POLARITY" )
				continue;
			Color color = active ? Color(255,176,35,255) : Color(65,194,249,255);
			if ( link.type == "CONNECTION_PAINT_DROPPER" && !Basis(chamber.items[link.receiver].angles).z.z )
			{
				PaintArc(lines,chamber.items[link.receiver],chamber.items[link.sender],color);
				continue;
			}
			if ( link.type == "CONNECTION_STANDARD" || link.type == "CONNECTION_TBEAM_POLARITY" )
			{
				// Panels can accompany either a dotted path or a pair of shapes.
				auto panel = panels.find(i);
				if ( panel != panels.end() && panel->second.type != IndicatorPanelType::None )
				{
					const IndicatorPanel &p = panel->second;
					BuildSignage(p.center,p.axis,p.face,p.type == IndicatorPanelType::Timer ?
					             "signage_indicator_timer.png" : "signage_indicator_unchecked.png");
				}
				auto pair = signs.find(i);
				if ( pair != signs.end() )
					for ( const ConnectionSign &sign : pair->second )
						BuildSignage(sign.center,sign.axis,sign.face,sign.texture);
				// ELF 0x873d3 reads the per-link highlight flag, independently
				// of endpoint selection. The two RGBA constants are at 0x379cb.
				color = int(i) == highlightedConnection ? Color(255,148,0,225) : Color(77,238,255,225);
				auto found = routes.find(i);
				if ( found != routes.end() )
					for ( const IndicatorStrip &strip : found->second ) BuildIndicator(strip,color);
				else if ( active && pair == signs.end() && panel == panels.end() )
				{
					// Render (ELF 0x8747a) shows a temporary 3-pixel
					// guide when a hidden connection's endpoint is selected.
					auto mount = [](const Item &item) {
						return Origin(item)-Point(Basis(item.angles).z)*0.5f;
					};
					FieldLine(mount(chamber.items[link.sender]),mount(chamber.items[link.receiver]),3,color);
				}
				continue;
			}
			Vector from = Origin(chamber.items[link.sender]);
			Vector to = Origin(chamber.items[link.receiver]);
			Vector axis = to-from;
			float length = axis.Length();
			if ( !(length > 0.001f && length < 64) )
				continue;
			Vector width = CrossProduct(axis,camera.forward);
			VectorNormalize(width);
			width *= active ? 0.029f : 0.018f;
			int steps = 1 + int(length*5);
			Vector step = axis / float(steps);
			for ( int i = 0; i < steps; ++i )
				Quad(lines,from+step*(i+0.5f),step*0.31f,width,-camera.forward,color);
		}
	}

	void BuildCursor()
	{
		Cell a, b;
		if ( plane >= 0 || !cursor.Bounds(a,b) ) return;
		Triangles &lines = batches[Material("")];
		const Vector lo = Point(a), hi = Point(b + Cell(1,1,1));
		const Vector corners[8] = {
			{lo.x,lo.y,lo.z}, {hi.x,lo.y,lo.z}, {lo.x,hi.y,lo.z}, {hi.x,hi.y,lo.z},
			{lo.x,lo.y,hi.z}, {hi.x,lo.y,hi.z}, {lo.x,hi.y,hi.z}, {hi.x,hi.y,hi.z}
		};
		static const int edges[12][2] = {
			{0,1},{2,3},{4,5},{6,7},
			{0,2},{1,3},{4,6},{5,7},
			{0,4},{1,5},{2,6},{3,7}
		};
		const Color color(56,162,255);
		for ( const auto &edge : edges )
		{
			const Vector a = corners[edge[0]], b = corners[edge[1]];
			Vector width = CrossProduct(b-a,camera.forward);
			if ( width.LengthSqr() < 1e-6f ) continue;
			VectorNormalize(width);
			Quad(lines,(a+b)*0.5f,(b-a)*0.5f,width*0.024f,-camera.forward,color);
		}
	}

	void DrawScene( IMatRenderContext *ctx )
	{
		// All queued dynamic meshes share a fixed per-frame vertex arena.
		// A full palette can exhaust it even when every individual lock
		// fits. Queue an owned copy of each opaque batch and stream it
		// directly on the render thread, after the corresponding bind.
		ICallQueue *queue = ctx->GetCallQueue();
		for ( const auto &batch : batches )
		{
			if ( !batch.first || batch.second.empty() ) continue;
			ctx->Bind(batch.first);
			if ( queue ) queue->QueueCall(DrawQueued,materials,batch.second);
			else DrawTriangles(ctx,batch.second);
		}
	}
};

void Viewport::Init( IFileSystem *fs, IMaterialSystem *materials, vgui::ISurface *surface )
{
	Shutdown();
	if ( fs && materials && surface )
	{
		scene = new Scene;
		scene->fs = fs;
		scene->materials = materials;
		scene->surface = surface;
	}
}

void Viewport::InitIcons( IMDLCache *cache, IStudioRender *studio, KeyValues *renderables )
{
	if ( !scene ) return;
	scene->cache = cache;
	scene->studio = studio;
	scene->hearts.Init(cache,studio,renderables,AnimatedIcons::ConnectionHeart);
	scene->errors.Init(cache,studio,renderables,AnimatedIcons::ErrorState);
}

void Viewport::SetErrors( const std::vector<uint32_t> &issues, bool reset )
{
	if ( scene ) scene->errors.SetErrors(issues,reset);
}

void Viewport::ConnectionFeedback( int item, bool connected )
{
	if ( scene ) scene->hearts.Feedback(item,connected);
}

void Viewport::Shutdown()
{
	if ( scene )
	{
		for ( auto &entry : scene->materialsByName )
			entry.second.Release();
		delete scene;
		scene = nullptr;
	}
}

void Viewport::InvalidateRoutes( bool connectionsOnly )
{
	if ( !scene ) return;
	CancelGripDrag();
	scene->grips.clear();
	scene->gripHits.clear();
	if ( !connectionsOnly ) scene->hearts.Reset();
	scene->routes.clear();
	scene->signs.clear();
	scene->exitSigns.clear();
	scene->panels.clear();
	scene->routesCached = false;
}

vgui::CursorCode Viewport::GripCursor( int x, int y ) const
{
	if ( !scene ) return vgui::dc_arrow;
	const auto *grip = scene->pressed.owner >= 0 ? &scene->pressed : scene->PickGrip(x,y);
	if ( !grip ) return vgui::dc_arrow;
	if ( grip->kind == Scene::Grip::Laser ) return vgui::dc_hand;
	const float u = DotProduct(scene->camera.right,grip->axis);
	const float v = DotProduct(scene->camera.up,grip->axis);
	// Divide the projected axis into four cursor directions.
	const float slope = tanf(DEG2RAD(22.5f));
	if ( fabsf(u) <= slope*fabsf(v) ) return vgui::dc_sizens;
	if ( fabsf(v) <= slope*fabsf(u) ) return vgui::dc_sizewe;
	return u*v > 0 ? vgui::dc_sizenesw : vgui::dc_sizenwse;
}

bool Viewport::BeginGripDrag( const Chamber &room, int selected, int x, int y )
{
	const Scene::Grip *grip = scene ? scene->PickGrip(x,y) : nullptr;
	if ( !grip || size_t(grip->owner) >= room.items.size() ) return false;
	const bool plate = grip->kind == Scene::Grip::Catapult;
	if ( plate && size_t(grip->id) >= room.items.size() ) return false;
	if ( selected != grip->owner && !(plate && selected == grip->id) ) return false;
	scene->pressed = *grip;
	const bool laser = grip->kind == Scene::Grip::Laser;
	if ( !laser && !scene->GripCoordinate(x,y,scene->pressCoordinate) )
	{
		CancelGripDrag();
		return false;
	}
	scene->snapped = 0;
	scene->changed = false;
	scene->pressX = x;
	scene->pressY = y;
	if ( plate || laser ) scene->preview = room;
	return true;
}

bool Viewport::DragGrip( const Chamber &room, const Catalog &catalog, int x, int y )
{
	if ( !scene || scene->pressed.owner < 0 ) return false;
	const Scene::Grip &grip = scene->pressed;
	if ( grip.kind == Scene::Grip::Laser )
	{
		// Config values are relative to the current orientation. Re-evaluate
		// against the preview as the diamond moves from one arrow to another.
		if ( !scene->changed && x == scene->pressX && y == scene->pressY ) return true;
		const Item &item = scene->preview.items[grip.owner];
		const int config = scene->LaserConfigAt(item,x,y);
		if ( config >= 0 && scene->preview.SetLaserConfig(catalog,grip.owner,config) )
		{
			const Item &original = room.items[grip.owner];
			scene->changed = item.type != original.type || !(item.angles == original.angles);
			scene->routesCached = false;
		}
		return true;
	}
	float coordinate;
	if ( !scene->GripCoordinate(x,y,coordinate) ) return true;
	const float delta = coordinate-scene->pressCoordinate;
	if ( grip.kind == Scene::Grip::Catapult )
	{
		Item &plate = scene->preview.items[grip.owner];
		const float start = plate.pos.z+0.5f-0.5f*Basis(plate.angles).z.z;
		scene->changed = delta != 0 && AdjustCatapultHeight(plate,room.items[grip.id],
		                 grip.position.z-start+delta) &&
		                 fabsf(plate.catapultHeight-room.items[grip.owner].catapultHeight) >= 0.0001f;
	}
	else
	{
		// Always measure from the original endpoint, including after a
		// reversal. An invalid drop leaves the saved chamber untouched.
		const int step = int(roundf(clamp(delta,-float(Grid::MaxSize),float(Grid::MaxSize))));
		if ( step == scene->snapped ) return true;
		scene->snapped = step;
		// Moving an extent can relocate rail ports or change blocked dots.
		scene->routesCached = false;
		scene->preview = room;
		if ( grip.kind == Scene::Grip::Piston )
			scene->changed = DragPistonGrip(scene->preview,catalog,grip.owner,grip.id != 0,step);
		else if ( grip.kind == Scene::Grip::Pane )
			scene->changed = DragBarrierGrip(scene->preview,catalog,grip.owner,grip.id,step);
		else
			scene->changed = DragRailGrip(scene->preview,catalog,grip.owner,grip.id,step);
	}
	return true;
}

bool Viewport::FinishGripDrag( Chamber &room, History &history )
{
	if ( !scene || scene->pressed.owner < 0 ) return false;
	const bool commit = scene->changed;
	if ( commit )
	{
		history.Record(room);
		room = std::move(scene->preview);
	}
	CancelGripDrag();
	return commit;
}

void Viewport::CancelGripDrag()
{
	if ( !scene ) return;
	if ( scene->changed ) scene->routesCached = false;
	scene->pressed.owner = -1;
	scene->changed = false;
}

void Viewport::Orbit( int dx, int dy )
{
	if ( scene )
	{
		scene->yaw = fmodf(scene->yaw - dx*0.4f,360);
		scene->pitch = clamp(scene->pitch + dy*0.4f, -89.0f,89.0f);
	}
}

void Viewport::Pan( int dx, int dy )
{
	if ( !scene || !scene->camera.unitsPerPixel ) return;
	Camera &camera = scene->camera;
	camera.offset += (camera.up*dy-camera.right*dx)*camera.unitsPerPixel;
}

void Viewport::ResetCamera()
{
	if ( !scene ) return;
	scene->yaw = InitialYaw;
	scene->pitch = InitialPitch;
	scene->zoom = 1;
	scene->camera.offset.Init();
}

void Viewport::CameraAngles( float &yaw, float &pitch ) const
{
	yaw = scene ? scene->yaw : InitialYaw;
	pitch = scene ? scene->pitch : InitialPitch;
}

void Viewport::Zoom( int delta, int x, int y, int mode, bool control )
{
	if ( !scene || !delta ) return;
	Camera &camera = scene->camera;
	if ( camera.width <= 0 || camera.height <= 0 ) return;
	// Source passes notches. The original clamps the Qt delta / 120
	// to one step and scales camera distance by 0.85 per step.
	const float oldZoom = scene->zoom;
	scene->zoom = clamp(delta > 0 ? oldZoom/0.85f : oldZoom*0.85f,0.4f,4.0f);
	if ( scene->wheel.FollowCursor(mode,x,y,delta,control) )
	{
		camera.Fit(scene->size,scene->yaw,scene->pitch,oldZoom);
		const float distance = DotProduct(Point(scene->size)*0.5f+camera.offset-camera.eye,camera.forward);
		camera.offset += (camera.Ray(x,y)-camera.forward)*(distance*(1-oldZoom/scene->zoom));
	}
}

void Viewport::Highlight( const std::vector<Cell> &selection, const SelectionCursor &cursor, int connection, int menuOwner )
{
	if ( !scene ) return;
	scene->menuOwner = menuOwner;
	scene->highlightedConnection = connection;
	scene->cursor = cursor;
	const int face = scene->highlightedFace = cursor.face;
	if ( !cursor.Valid() ) return;
	scene->plane = selection.empty() ? -1 : selection.front().Axis(face%3);
	V_memset(scene->highlight,0,sizeof(scene->highlight));
	for ( Cell p : selection )
		scene->highlight[p.Axis((face+1)%3)][p.Axis((face+2)%3)] = true;
}

bool Viewport::Pick( int x, int y, Cell &cell, int &face, int &item, bool anchorOnGoo )
{
	if ( !scene || scene->hits.empty() )
		return false;
	Vector direction = scene->camera.Ray(x,y);
	float nearest = 512;
	const Hit *best = nullptr;
	for ( const Hit &hit : scene->hits )
		if ( hit.Intersect(scene->camera.eye,direction,nearest) )
			best = &hit;
	if ( anchorOnGoo )
		for ( const Hit &hit : scene->gooHits )
			if ( hit.Intersect(scene->camera.eye,direction,nearest) )
				best = &hit;
	if ( !best )
		return false;
	cell = best->cell;
	face = best->face;
	item = best->item;
	return true;
}

bool Viewport::Shadow( FlashlightState_t &state )
{
	if ( !scene || scene->size.x == 0 )
		return false;
	state.m_pSpotlightTexture = scene->materials->FindTexture("white", TEXTURE_GROUP_OTHER, false);
	if ( IsErrorTexture(state.m_pSpotlightTexture) )
		return false;
	Vector center = Point(scene->size)*0.5f;
	float distance = center.Length()*2.5f;
	QAngle orientation(64,43,0);
	Vector forward;
	AngleVectors(orientation,&forward);
	state.m_vecLightOrigin = center-forward*distance;
	AngleQuaternion(orientation,state.m_quatOrientation);
	state.m_NearZ = distance*0.3f;
	state.m_FarZ = state.m_FarZAtten = distance*1.6f;
	state.m_fHorizontalFOVDegrees = state.m_fVerticalFOVDegrees = 55;
	state.m_fLinearAtten = state.m_fQuadraticAtten = 0;
	state.m_fConstantAtten = 1;
	state.m_Color[0] = state.m_Color[1] = state.m_Color[2] = 0.24f;
	state.m_Color[3] = 0;
	state.m_nSpotlightTextureFrame = 0;
	state.m_bEnableShadows = true;
	state.m_nShadowQuality = 1;
	return true;
}

void Viewport::Render( const Chamber &room, const Catalog &catalog, int selected,
                       FlashlightState_t *light, CTextureReference *depth,
                       CTextureReference *color, VMatrix *worldToShadow )
{
	if ( !scene )
		return;
	const Chamber &chamber = scene->changed ? scene->preview : room;
	Camera &camera = scene->camera;
	scene->surface->GetScreenSize(camera.width,camera.height);
	if ( camera.width <= 0 || camera.height <= 0 )
		return;
	scene->size = chamber.grid.Size();
	camera.Fit(scene->size,scene->yaw,scene->pitch,scene->zoom);
	for ( auto &batch : scene->batches )
		batch.second.clear();
	for ( auto &batch : scene->translucentModels ) batch.second.clear();
	scene->fixtures.clear();
	scene->hits.clear();
	scene->glow.clear();
	scene->panes.clear();
	scene->fullDots.clear();
	scene->turnDots.clear();
	scene->outlines.clear();
	for ( auto &batch : scene->signage ) batch.second.clear();
	scene->rim.clear();
	scene->guides.clear();
	for ( auto &batch : scene->gripMeshes ) batch.second.clear();
	scene->grips.clear();
	scene->gripHits.clear();
	scene->shadow.clear();
	scene->BuildFootprint(chamber.grid);
	scene->BuildWalls(chamber);
	scene->BuildCursor();
	Cell lo, hi;
	const bool volume = scene->cursor.VolumeBounds(lo,hi);
	const BarrierLayout barriers(chamber,catalog);
	for ( size_t i = 0; i < chamber.items.size(); ++i )
	{
		const Item &item = chamber.items[i];
		auto found = catalog.find(item.type);
		if ( found == catalog.end() ) continue;
		const bool highlight = int(i) == selected || (volume && item.AnchorIn(found->second,lo,hi));
		scene->BuildItem(chamber,barriers,found->second,int(i),highlight);
	}
	scene->BuildExtentGrips(chamber,catalog,selected);
	scene->BuildLinks(chamber,catalog,selected);

	CMatRenderContextPtr ctx(scene->materials);
	RenderScope scope(ctx);
	bool shadows = light && depth && color && worldToShadow && depth->IsValid() && color->IsValid();
	if ( shadows )
	{
		// ClientShadowMgr supplies world-to-texture. Undo the UV remap to
		// rasterize identical clip-space positions into its depth buffer.
		VMatrix clip(2,0,0,-1, 0,-2,0,1, 0,0,1,0, 0,0,0,1);
		ctx->PushRenderTargetAndViewport(*color,*depth,0,0,(*depth)->GetActualWidth(),(*depth)->GetActualHeight());
		ctx->ClearBuffers(false,true,false);
		ctx->MatrixMode(MATERIAL_PROJECTION);
		ctx->LoadMatrix(clip * *worldToShadow);
		ctx->MatrixMode(MATERIAL_MODEL);
		scene->DrawScene(ctx);
		scene->DrawFixtures(ctx);
		ctx->PopRenderTargetAndViewport();
	}
	scope.SetCamera(camera);
	ctx->ClearColor4ub(206,206,206,255);
	ctx->ClearBuffers(true,true,true);
	if ( !scene->shadow.empty() ) Draw(ctx,scene->Material("barrier_preview"),scene->shadow);
	scene->DrawScene(ctx);
	if ( !scene->rim.empty() ) Draw(ctx,scene->Material(""),scene->rim);
	if ( shadows )
	{
		ctx->SetFlashlightMode(true);
		ctx->SetFlashlightStateEx(*light,*worldToShadow,*depth);
		scene->DrawScene(ctx);
		ctx->SetFlashlightMode(false);
	}
	scene->DrawFixtures(ctx);
	if ( !scene->fullDots.empty() ) Draw(ctx,scene->Material("antline_circle_full.png"),scene->fullDots);
	if ( !scene->turnDots.empty() ) Draw(ctx,scene->Material("antline_circle_aperture.png"),scene->turnDots);
	if ( !scene->outlines.empty() ) Draw(ctx,scene->Material("antline_circle_hollow.png"),scene->outlines);
	for ( const auto &batch : scene->signage ) Draw(ctx,batch.first,batch.second);
	if ( !scene->panes.empty() ) Draw(ctx,scene->Material("barrier_preview"),scene->panes);
	for ( const auto &batch : scene->translucentModels ) Draw(ctx,batch.first,batch.second);
	if ( !scene->guides.empty() ) Draw(ctx,scene->Material("barrier_preview"),scene->guides);
	for ( const auto &batch : scene->gripMeshes ) Draw(ctx,batch.first,batch.second);
	scene->errors.Update(chamber);
	scene->errors.Draw(ctx,chamber,scene->camera.forward,scene->camera.up);
	scene->hearts.UpdateConnections(chamber,scene->menuOwner,scene->highlightedConnection);
	scene->hearts.Draw(ctx,chamber,scene->camera.forward,scene->camera.up);
}

void Viewport::Glow()
{
	if ( !scene || scene->glow.empty() )
		return;
	// The client owns the stencil mask, blur and composite operations.
	CMatRenderContextPtr ctx(scene->materials);
	RenderScope scope(ctx);
	scope.SetCamera(scene->camera);
	Draw(ctx,scene->Material(""),scene->glow);
}
}
