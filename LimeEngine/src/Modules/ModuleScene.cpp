#include "Modules/ModuleScene.h"

#include "DebugConsole.h"
#include "Application.h"
#include "Renderer.h"
#include "RenderHelper.h"

#include "Objects/Event.h"
#include "Objects/Texture.h"
#include "Objects/Vec2.h"
#include "Objects/Vec3.h"
#include "Objects/Vec4.h"
#include "Objects/Mesh.h"
#include "Objects/ShaderMaterial.h"
#include "Objects/Camera.h"

#include "ITexture.h"

#include <sol/sol.hpp>

static DebugConsole* d;
static Application* a;
static Renderer* r;
static RenderHelper* rh;

void Module::Scene::bind(Application* app) {
	a = app;
	d = app->GetDebugConsole();
	r = app->GetRenderer();
	rh = app->GetRenderHelper();
	sol::state& lua = app->GetLuaState();

	// Module Lime.Scene
	sol::table module = lua["Lime"]["Scene"].get_or_create<sol::table>();

	// Returns the amount of 3D objects in the scene.
	// Returns number
	module.set_function("getObjectCount", &Module::Scene::Bind::GetObjectCount);

	// Returns the amount of textures in the scene.
	// Returns number
	module.set_function("getTextureCount", &Module::Scene::Bind::GetTextureCount);

	// Returns the amount of cached meshes in the scene.
	// Returns number
	module.set_function("getMeshCount", &Module::Scene::Bind::GetMeshCount);

	// [+] Sets the ambient color of the scene to `rgba`.
	// Params Vec4 rgba
	// Returns void
	module.set_function("setAmbientColor", &Module::Scene::Bind::SetAmbientColor);

	// [+] Sets the background color of the scene to `rgba`. This color is generally only visible when there is no `Skydome`.
	// Params Vec4 rgba
	// Returns void
	module.set_function("setBackgroundColor", &Module::Scene::Bind::SetBackgroundColor);

	// [+] Sets the color of the scene's fog to `rgba`.
	// Params Vec4 rgba
	// Returns void
	module.set_function("setFogColor", &Module::Scene::Bind::SetFogColor);

	// [+] Sets where the scene's fog starts and ends.
	// Params number near, number far
	// Returns void
	module.set_function("setFogRange", &Module::Scene::Bind::SetFogPlanes);

	// [+] Sets the color of stencil shadows in the scene to `rgba`.
	// Params Vec4 rgba
	// Returns void
	module.set_function("setShadowColor", &Module::Scene::Bind::SetShadowColor);

	// [+] Sets the light management behavior using `Lime.Enum.LightManagementType`. 
	// Params Lime.Enum.LightManagementType type
	// Returns void
	module.set_function("setLightManagementType", &Module::Scene::Bind::SetLightManagementType);

	// [+] Sets the default `Texture` creation quality using `Lime.Enum.TextureCreationQuality`, where Low is optimized for speed and High is optimized for quality. **WARNING**: If post processing effects or window-render-matching are active, using this function will influence the quality of the application output.
	// Params Lime.Enum.TextureCreationQuality quality
	// Returns void
	module.set_function("setTextureCreationQuality", &Module::Scene::Bind::SetTextureCreationQuality);

	// [+] If set to true, newly created textures will generate mipmaps.
	// Params boolean mipmaps
	// Returns void
	module.set_function("setMipMapping", &Module::Scene::Bind::SetMipMapGen);

	// [+] Returns whether or not textures create mipmaps on load.
	// Returns boolean
	module.set_function("getMipMapping", &Module::Scene::Bind::GetMipMapGen);

	// [+] Returns a `Texture` of a lime and white checkerboard pattern, 2x2. Useful for missing Textures and the like.
	// Returns Texture
	module.set_function("getErrorTexture", &Module::Scene::Bind::GetErrorTexture);

	// If set to true, the rendering resolution will be that of the window resolution, updating on any window size changes. If false, the rendering resolution will remain the same size but upscale to the window resolution using a letterboxed viewport.
	// Params boolean dynamic
	// Returns void
	module.set_function("setDynamicResolution", &Module::Scene::Bind::SetMatchRenderResToWindow);

	// Sets the render size to `size`. If the render size is set to rescale to the window size then this change will not take effect. See `Lime.Scene.setDynamicResolution`.
	// Params Vec2 size
	// Returns void
	module.set_function("setSize", &Module::Scene::Bind::SetRenderSize);

	// Sets the render quality of the scene using `Lime.Enum.Quality`. **WARNING**: This function only takes effect if post processing effects or window-render-matching are active.
	// Params Lime.Enum.Quality quality
	// Returns void
	module.set_function("setRenderQuality", &Module::Scene::Bind::SetRenderQuality);

	// [+] Returns a `Mesh` containing a cube.
	// Params Vec3 size
	// Returns Mesh
	module.set_function("createCubeMesh", &Module::Scene::Bind::CreateCubeMesh);

	// [+] Returns a `Mesh` containing a sphere.
	// Params number radius
	// Params number radius, number polyCount
	// Returns Mesh
	module.set_function("createSphereMesh", &Module::Scene::Bind::CreateSphereMesh);

	// [+] Returns a `Mesh` containing a cylinder.
	// Params number radius, number length
	// Params number radius, number length, number polyCount, boolean closed
	// Returns Mesh
	module.set_function("createCylinderMesh", &Module::Scene::Bind::CreateCylinderMesh);

	// [+] Returns a `Mesh` created with tangents.
	// Params string path
	// Returns Mesh
	module.set_function("createMeshWithTangents", &Module::Scene::Bind::CreateMeshWithTangents);

	// [+] Returns a `Mesh` containing a plane. Parameter `repeatCount` controls how much an applied `Texture` will repeat within one tile.
	// Params Vec2 tileSize, Vec2 tileCount
	// Params Vec2 tileSize, Vec2 tileCount, Vec2 repeatCount
	// Returns Mesh
	module.set_function("createPlaneMesh",
		sol::overload(
			sol::resolve<Mesh(const Vec2&, const Vec2&)>(&Module::Scene::Bind::CreatePlaneMesh),
			sol::resolve<Mesh(const Vec2&, const Vec2&, const Vec2&)>(&Module::Scene::Bind::CreatePlaneMesh)
		));

	// Sets a global shader parameter. Instead of using a loop and updating the shader parameters of each object, a global shader parameter can be set and it will update in all shaders utilizing the parameter.
	// Params string name, number value
	// Params string name, Vec2 value
	// Params string name, Vec3 value
	// Params string name, Vec4 value
	module.set_function("setShaderParameter",
		sol::overload(
			sol::resolve<void(const std::string&, float)>(&Module::Scene::Bind::SetShaderParameterFloat),
			sol::resolve<void(const std::string&, const Vec2&)>(&Module::Scene::Bind::SetShaderParameterVec2),
			sol::resolve<void(const std::string&, const Vec3&)>(&Module::Scene::Bind::SetShaderParameterVec3),
			sol::resolve<void(const std::string&, const Vec4&)>(&Module::Scene::Bind::SetShaderParameterVec4)
		));

	// Clears a global shader parameter and stops updating it, if it exists.
	// Params string name
	module.set_function("clearShaderParameter", &Module::Scene::Bind::ClearShaderParameter);

	// If set to false, the application will not update the scene output. A use case is a pseudo-pause your game to save on resources while loading assets.
	// Params boolean active
	// Returns void
	module.set_function("setRenderingActive", &Module::Scene::Bind::SetActivelyRendering);

	// Returns whether or not the application is actively rendering new output from the scene.
	// Returns boolean
	module.set_function("isRenderingActive", &Module::Scene::Bind::GetActivelyRendering);

	// [+] Passes a `Shader` to the renderer be used for special effects on the scene output.
	// Params Shader shader
	// Returns void
	module.set_function("setPostProcessingShader", &Module::Scene::Bind::SetPostProcessingShader);

	// [+] Clears the `Shader` applied to the screen, if any.
	// Returns void
	module.set_function("clearPostProcessingShader", &Module::Scene::Bind::ClearPostProcessingShader);

	// [+] Converts a 3D position to `Vec2` on the screen.
	// Params Vec3 pos
	// Returns Vec2
	module.set_function("toScreenPosition", &Module::Scene::Bind::ConvertToScreenSpace);

	// [+] Preloads a mesh by `path` into the scene for later use. Returns true on success or if the mesh at `path` has already been preloaded.
	// Params string path
	// Returns boolean
	module.set_function("preloadMesh", &Module::Scene::Bind::PreloadMesh);

	// [+] Purges a mesh by `path` from the scene. Returns true on success. `Mesh` objects referencing this mesh will use an engine-defined `Mesh` instead.
	// Params string path
	// Returns boolean
	module.set_function("purgeMesh", &Module::Scene::Bind::PurgeMesh);

	// [+] Preloads a texture by `path` into the scene for later use. Returns true on success or if the texture at `path` has already been preloaded.
	// Params string path
	// Returns boolean
	module.set_function("preloadTexture", &Module::Scene::Bind::PreloadTexture);

	// [+] Purges a texture by `path` from the scene. Returns true on success. `Texture` objects referencing this texture will use an engine-defined `Texture` instead.
	// Params string path
	// Returns boolean
	module.set_function("purgeTexture", &Module::Scene::Bind::PurgeTexture);

	// [+] Sets a `Texture` to be drawn over the screen, under the GUI layer. This `Texture` will inherit post processing shaders, if post processing is enabled.
	// Params Texture? texture
	// Returns void
	module.set_function("setOverlayTexture", &Module::Scene::Bind::SetUserTexture);

	// [-] Sets whether or not the stencil buffer is used. `Shadow Volume` objects are not functional without use of the stencil buffer.
	// Params boolean enable
	// Returns void
	module.set_function("setStencilBuffer", &Module::Scene::Bind::SetStencilBuffer);

	// [+] Sets a `Camera` to be rendered after the main active `Camera` has rendered the scene. Only objects parented to this `Camera` are rendered.
	// Params Camera? camera
	// Returns void
	module.set_function("setViewModelCamera", &Module::Scene::Bind::SetViewModelCamera);

	// Sets whether or not a depth pass should be rendered. The depth pass renders the scene to a render texture 'rtDepth' which can be fetched using `Texture.new("rtDepth")`.
	// Params boolean enable
	// Returns void
	module.set_function("setDepthPass", &Module::Scene::Bind::SetDepthPass);

	// [+] Fires a raycast out into the scene from `startPos` to `endPos`. Only objects with collision enabled will be tested.
	// Params Vec3 startPos, Vec3 endPos, number? rayLifeMs, boolean? includeMaterial
	// Returns HitResult
	module.set_function("fireRaycast", &Module::Scene::Bind::FireRaycast);

	// [+] Fires a raycast out from a screenspace position `Vec2` of length `length`. Only objects with collision enabled will be tested.
	// Params Vec2 startPos, number length, number? rayLifeMs, boolean? includeMaterial
	// Returns HitResult
	module.set_function("fireScreenspaceRaycast", &Module::Scene::Bind::FireScreenRaycast);

	// End Module

	// Object HitResult, An object that stores raycast hit data.
	// Field Vec3 startPos, The starting position of this raycast.
	// Field Vec3 endPos, The ending position of this raycast. If an object was hit, this will be the hit position.
	// Field Vec3 normal, The normal vector of the hit triangle, if any.
	// Field number objectID, If hit, this will be the hit object's ID. Else, 0.
	// Field number materialID, If hit, this will be the hit material's ID. Else, 0.
	// Field boolean hit, True if the raycast hit a collidable object.
	// Field table attributes, Attributes of the hit object, if any.
	// End Object
}

// Functions

int Module::Scene::Bind::GetObjectCount() {
	return r->getObjectCount();
}

int Module::Scene::Bind::GetTextureCount() {
	return r->getTextureCount();
}

int Module::Scene::Bind::GetMeshCount() {
	return r->getMeshCount();
}

void Module::Scene::Bind::SetBackgroundColor(const Vec4& color) {
	r->setBackgroundColor(color);
}

void Module::Scene::Bind::SetFogColor(const Vec4& color) {
	r->setFogColor(color);
}

void Module::Scene::Bind::SetFogPlanes(int n, int f) {
	r->setFogPlanes(n, f);
}

void Module::Scene::Bind::SetAmbientColor(const Vec4& color) {
	r->setAmbientColor(color);
}

void Module::Scene::Bind::SetShadowColor(const Vec4& color) {
	r->setShadowColor(color);
}

void Module::Scene::Bind::SetLightManagementType(int type) {
	r->setLightManagementType(type);
}

void Module::Scene::Bind::SetTextureCreationQuality(int quality) {
	r->setTextureCreationQuality(quality);
}

void Module::Scene::Bind::SetMipMapGen(bool enable) {
	r->setDoMipmapGen(enable);
}

bool Module::Scene::Bind::GetMipMapGen() {
	return r->getDoMipmapGen();
}

void Module::Scene::Bind::SetMatchRenderResToWindow(bool v) {
	r->setMatchRes(v);
}

Texture Module::Scene::Bind::GetErrorTexture() {
	return r->getErrorTexture();
}

void Module::Scene::Bind::SetRenderSize(const Vec2& size) {
	r->setRenderSize(size);
}

void Module::Scene::Bind::SetRenderQuality(int q) {
	r->setSceneRenderQuality(q);
}

void Module::Scene::Bind::SetActivelyRendering(bool v) {
	r->setActivelyRendering(v);
}

bool Module::Scene::Bind::GetActivelyRendering() {
	return r->getIsActivelyRendering();
}

void Module::Scene::Bind::SetLightManagerType(int type) {
	r->setLightManagementType(type);
}

void Module::Scene::Bind::SetPostProcessingShader(const ShaderMaterial& sm) {
	r->setPostProcessingShader(sm);
}

void Module::Scene::Bind::ClearPostProcessingShader() {
	r->clearPostProcessingShader();
}

Vec2 Module::Scene::Bind::ConvertToScreenSpace(const Vec3& pos) {
	return rh->toScreenPos(pos);
}

#include "Objects/HitResult.h"
sol::table Module::Scene::Bind::FireRaycast(const Vec3& start, const Vec3& end, float life, bool includeMaterial) {
	HitResult hit = rh->fireRaycast(start, end, includeMaterial, life);

	sol::state& lua = a->GetLuaState();
	sol::table out = lua.create_table();

	out["hit"] = hit.hit;
	out["startPos"] = hit.startPos;
	out["endPos"] = hit.endPos;
	out["normal"] = hit.normal;
	out["objectID"] = hit.objID;
	out["materialID"] = hit.matID;
	out["attributes"] = hit.attr.valid() ? hit.attr : lua.create_table();

	return out;
}

sol::table Module::Scene::Bind::FireScreenRaycast(const Vec2& start, float len, float life, bool includeMaterial) {
	HitResult hit = rh->fireScreenRaycast(start, len, life, includeMaterial);

	sol::state& lua = a->GetLuaState();
	sol::table out = lua.create_table();

	out["hit"] = hit.hit;
	out["startPos"] = hit.startPos;
	out["endPos"] = hit.endPos;
	out["normal"] = hit.normal;
	out["objectID"] = hit.objID;
	out["materialID"] = hit.matID;
	out["attributes"] = hit.attr;

	return out; // Only issue is if your window is huge but render size is small, you'll have to figure out inaccuracies within the big pixels vs. small mouse position.
}

Mesh Module::Scene::Bind::CreateCubeMesh(const Vec3& size) {
	return rh->createCubeMesh(size);
}

Mesh Module::Scene::Bind::CreateSphereMesh(float r, int polyCount) {
	return rh->createSphereMesh(r, polyCount);
}

Mesh Module::Scene::Bind::CreateCylinderMesh(float r, float l, int polyCount, bool closed) {
	return rh->createCylinderMesh(r, l, polyCount, closed);
}

Mesh Module::Scene::Bind::CreatePlaneMesh(const Vec2& tileSize, const Vec2& tileCount) {
	return rh->createPlaneMesh(tileSize, tileCount, tileCount);
}

Mesh Module::Scene::Bind::CreatePlaneMesh(const Vec2& tileSize, const Vec2& tileCount, const Vec2& texRepeat) {
	return rh->createPlaneMesh(tileSize, tileCount, texRepeat);
}

Mesh Module::Scene::Bind::CreateMeshWithTangents(const std::string& path) {
	return rh->createTangentMesh(path);
}

bool Module::Scene::Bind::PreloadMesh(const std::string path) {
	return r->preloadMesh(path);
}

bool Module::Scene::Bind::PurgeMesh(const std::string path) {
	return r->purgeMesh(path);
}

bool Module::Scene::Bind::PreloadTexture(const std::string path) {
	return r->preloadTexture(path);
}

bool Module::Scene::Bind::PurgeTexture(const std::string path) {
	return r->purgeTexture(path);
}

void Module::Scene::Bind::SetUserTexture(sol::optional<Texture*> tex) {
	Texture* t = *tex;
	if (!t) { r->clearUserTexture(); return; }
	if (auto* outTex = dynamic_cast<irr::video::ITexture*>(t->getTexture()))
		r->setUserTexture(outTex);
}

void Module::Scene::Bind::SetViewModelCamera(sol::optional<Camera*> cam) {
	Camera* p = *cam;
	if (!p->getNode()) { r->setViewModelCamera(nullptr); return; }
	if (auto* camNode = dynamic_cast<irr::scene::ICameraSceneNode*>(p->getNode()))
		r->setViewModelCamera(camNode);
}

void Module::Scene::Bind::SetStencilBuffer(bool v) {
	r->setStencilBuffer(v);
}

void Module::Scene::Bind::SetDepthPass(bool v) {
	r->setDepthPass(v);
}

void Module::Scene::Bind::SetShaderParameterFloat(const std::string& name, float v) {
	r->setShaderParameter(name, v);
}

void Module::Scene::Bind::SetShaderParameterVec2(const std::string& name, const Vec2& v) {
	r->setShaderParameter(name, v);
}

void Module::Scene::Bind::SetShaderParameterVec3(const std::string& name, const Vec3& v) {
	r->setShaderParameter(name, v);
}

void Module::Scene::Bind::SetShaderParameterVec4(const std::string& name, const Vec4& v) {
	r->setShaderParameter(name, v);
}

void Module::Scene::Bind::ClearShaderParameter(const std::string& name) {
	r->clearShaderParameter(name);
}
