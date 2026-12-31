#include "Objects/Material.h"

#include <sol/sol.hpp>

#include <algorithm>
#include "irrlicht.h"

#include "Objects/Vec2.h"
#include "Objects/Vec3.h"
#include "Objects/Vec4.h"
#include "Objects/Texture.h"
#include "Objects/ShaderMaterial.h"

Material::Material() {
	material = std::make_unique<irr::video::SMaterial>();
	setQuality(1);
}

Material::Material(const Texture& img) {
	material = std::make_unique<irr::video::SMaterial>();
	loadTexture(img);
	setQuality(1);
}

Material::Material(const Material& other) {
	material = std::make_unique<irr::video::SMaterial>(*other.material);
	for (irr::u32 i = 0; i < irr::video::MATERIAL_MAX_TEXTURES; ++i)
		if (irr::video::ITexture* t = material->getTexture(i)) t->grab();
}

// SMaterial doesn't grab its textures, so we hold them here to keep them alive while this Material uses them
Material::~Material() {
	for (irr::u32 i = 0; i < irr::video::MATERIAL_MAX_TEXTURES; ++i)
		if (irr::video::ITexture* t = material->getTexture(i)) t->drop();
}

Material::Material(int quality) {
	material = std::make_unique<irr::video::SMaterial>();
	setQuality(quality);
}

int Material::getID() const {
	return material->ID;
}

void Material::setID(int v) {
	material->ID = v;
}

Vec2 Material::getTextureScroll(int layer) const {
	if (layer < 0) layer = 0;
	if (layer >= _IRR_MATERIAL_MAX_TEXTURES_) layer = _IRR_MATERIAL_MAX_TEXTURES_ - 1;
	auto& m = material->getTextureMatrix(layer);
	return Vec2(m[8], m[9]);
}

void Material::setTextureScroll(const Vec2& coords, int layer) {
	if (layer < 0) layer = 0;
	if (layer >= _IRR_MATERIAL_MAX_TEXTURES_) layer = _IRR_MATERIAL_MAX_TEXTURES_ - 1;
	auto& m = material->getTextureMatrix(layer);
	m.setTextureTranslate(coords.getX(), coords.getY());
	material->setTextureMatrix(layer, m);
}

void Material::setTextureScroll(const Vec2& coords) {
	setTextureScroll(coords, 0);
}

void Material::loadTexture(const Texture& img, int layer) {
	if (layer < 0) layer = 0;
	if (layer >= _IRR_MATERIAL_MAX_TEXTURES_) layer = _IRR_MATERIAL_MAX_TEXTURES_ - 1;
	irr::video::ITexture* t = img.getTexture();
	if (t) t->grab();
	if (irr::video::ITexture* old = material->getTexture(layer)) old->drop();
	material->setTexture(layer, t);
}

void Material::loadTexture(const Texture& img) {
	loadTexture(img, 0);
}

void Material::clearTexture(int layer) {
	if (layer < 0) layer = 0;
	if (layer >= _IRR_MATERIAL_MAX_TEXTURES_) layer = _IRR_MATERIAL_MAX_TEXTURES_ - 1;
	if (irr::video::ITexture* old = material->getTexture(layer)) old->drop();
	material->setTexture(layer, nullptr);
}

Vec2 Material::getTextureUVWrapBehavior(int layer) const {
	if (layer < 0) layer = 0;
	if (layer >= _IRR_MATERIAL_MAX_TEXTURES_) layer = _IRR_MATERIAL_MAX_TEXTURES_ - 1;
	return Vec2(material->TextureLayer[layer].TextureWrapU, material->TextureLayer[layer].TextureWrapV);
}

void Material::setTextureUVWrapBehavior(int u, int v, int layer) {
	if (layer < 0) layer = 0;
	if (layer >= _IRR_MATERIAL_MAX_TEXTURES_) layer = _IRR_MATERIAL_MAX_TEXTURES_ - 1;
	material->TextureLayer[layer].TextureWrapU = u;
	material->TextureLayer[layer].TextureWrapV = v;
}

void Material::setTextureUVWrapBehavior(int u, int layer) {
	setTextureUVWrapBehavior(u, u, layer);
}

void Material::setTextureUVWrapBehavior(int u) {
	setTextureUVWrapBehavior(u, u, 0);
}

Vec2 Material::getTextureScale(int layer) const {
	if (layer < 0) layer = 0;
	if (layer >= _IRR_MATERIAL_MAX_TEXTURES_) layer = _IRR_MATERIAL_MAX_TEXTURES_ - 1;
	auto& m = material->getTextureMatrix(layer);
	return Vec2(m.getScale().X, m.getScale().Y);
}

void Material::setTextureScale(const Vec2& scale, int layer) {
	if (layer < 0) layer = 0;
	if (layer >= _IRR_MATERIAL_MAX_TEXTURES_) layer = _IRR_MATERIAL_MAX_TEXTURES_ - 1;
	auto& m = material->getTextureMatrix(layer);
	m.setTextureScale(scale.getX(), scale.getY());
	material->setTextureMatrix(layer, m);
}

void Material::setTextureScale(const Vec2& scale) {
	setTextureScale(scale, 0);
}

int Material::getType() const {
	return material->MaterialType;
}

void Material::setType(int v) {
	material->MaterialType = static_cast<irr::video::E_MATERIAL_TYPE>(v);
	prevType = v;
}

bool Material::getFog() const {
	return material->FogEnable;
}

void Material::setFog(bool on) {
	material->FogEnable = on;
}

bool Material::getLighting() const {
	return material->Lighting;
}

void Material::setLighting(bool on) {
	material->Lighting = on;
}

bool Material::getNormalizeNormals() const {
	return material->NormalizeNormals;
}

void Material::setNormalizeNormals(bool normalize) {
	material->NormalizeNormals = normalize;
}

bool Material::getBFCulling() const {
	return material->BackfaceCulling;
}

void Material::setBFCulling(bool on) {
	material->BackfaceCulling = on;
}

bool Material::getFFCulling() const {
	return material->FrontfaceCulling;
}

void Material::setFFCulling(bool on) {
	material->FrontfaceCulling = on;
}

int Material::getQuality() const {
	return m_quality;
}

void Material::setQuality(int quality) {
	if (m_quality == quality) return;
	m_quality = quality;

	auto setFilters = [&](bool bilinear, bool trilinear, irr::u32 aniso) {
			for (int i = 0; i < 2; i++) {
				material->TextureLayer[i].AnisotropicFilter = aniso;
				material->TextureLayer[i].BilinearFilter = bilinear;
				material->TextureLayer[i].TrilinearFilter = trilinear;
			}
		};

	switch (quality) {
	case 1: // Medium
		material->AntiAliasing = irr::video::E_ANTI_ALIASING_MODE::EAAM_SIMPLE;
		setFilters(true, false, 0);
		break;
	case 2: // High
		material->AntiAliasing = irr::video::E_ANTI_ALIASING_MODE::EAAM_QUALITY;
		setFilters(true, true, 16);
		break;
	default: // Low
		material->AntiAliasing = irr::video::E_ANTI_ALIASING_MODE::EAAM_OFF;
		setFilters(false, false, 0);
		break;
	}
}

bool Material::getWireframe() const {
	return material->Wireframe;
}

void Material::setWireframe(bool on) {
	material->Wireframe = on;
}

int Material::getZOrdering() const {
	return static_cast<int>(material->ZBuffer);
}

void Material::setZOrdering(int method) {
	material->ZBuffer = static_cast<irr::video::E_COMPARISON_FUNC>(method);
}

bool Material::getWriteToDepth() const {
	return material->ZWriteEnable;
}

void Material::setWriteToDepth(bool on) {
	material->ZWriteEnable = on;
}

float Material::getOpacity() const {
	return static_cast<float>(material->DiffuseColor.getAlpha()) / 255.0f;
}

void Material::setOpacity(float v) {
	v = std::clamp(v, 0.0f, 1.0f);
	const irr::u32 outA = static_cast<irr::u32>(v * 255.0f + 0.5f);

	material->AmbientColor.setAlpha(outA);
	material->DiffuseColor.setAlpha(outA);
}

bool Material::getMipMaps() const {
	return material->UseMipMaps;
}

void Material::setMipMaps(bool on) {
	material->UseMipMaps = on;
}

float Material::getShine() const {
	return static_cast<float>(material->Shininess) / 30.0f;
}

void Material::setShine(float v) {
	v = std::clamp(v, 0.0f, 1.0f);
	material->Shininess = static_cast<irr::f32>(v * 30.0f);
}

void Material::applyShader(const ShaderMaterial& sm) {
	if (!sm.isValid()) return;
	material->MaterialType = static_cast<irr::video::E_MATERIAL_TYPE>(sm.getMaterialType());
}

void Material::clearShader() {
	if (prevType == -1) {
		material->MaterialType = irr::video::EMT_SOLID;
		prevType = (int)irr::video::EMT_SOLID;
		return;
	}
	material->MaterialType = static_cast<irr::video::E_MATERIAL_TYPE>(prevType);
}

Vec4 Material::getAmbientColor() const {
	irr::video::SColor c = material->AmbientColor;
	return Vec4(c.getRed(), c.getGreen(), c.getBlue(), c.getAlpha());
}

Vec4 Material::getDiffuseColor() const {
	irr::video::SColor c = material->DiffuseColor;
	return Vec4(c.getRed(), c.getGreen(), c.getBlue(), c.getAlpha());
}

Vec4 Material::getSpecularColor() const {
	irr::video::SColor c = material->SpecularColor;
	return Vec4(c.getRed(), c.getGreen(), c.getBlue(), c.getAlpha());
}

Vec4 Material::getEmissiveColor() const {
	irr::video::SColor c = material->EmissiveColor;
	return Vec4(c.getRed(), c.getGreen(), c.getBlue(), c.getAlpha());
}

void Material::setAmbientColor(const Vec4& rgba) {
	irr::video::SColor c = irr::video::SColor(rgba.getW(), rgba.getX(), rgba.getY(), rgba.getZ());
	material->AmbientColor = c;
}

void Material::setDiffuseColor(const Vec4& rgba) {
	irr::video::SColor c = irr::video::SColor(rgba.getW(), rgba.getX(), rgba.getY(), rgba.getZ());
	material->DiffuseColor = c;
}

void Material::setSpecularColor(const Vec4& rgba) {
	irr::video::SColor c = irr::video::SColor(rgba.getW(), rgba.getX(), rgba.getY(), rgba.getZ());
	material->SpecularColor = c;
}

void Material::setEmissiveColor(const Vec4& rgba) {
	irr::video::SColor c = irr::video::SColor(rgba.getW(), rgba.getX(), rgba.getY(), rgba.getZ());
	material->EmissiveColor = c;
}

void Object::MaterialBind::bind(lua_State* ls) {
	// Object Material, An object used to hold material parameters for 3D objects. A Material has at most four layers, with `Lime.Enum.MaterialType` allowing for different combinations of said layers.

	// Constructor
	// Constructor Texture img
	// Constructor Material other
	// Constructor Lime.Enum.Quality quality

	sol::state_view view(ls);
	sol::usertype<Material> obj = view.new_usertype<Material>(
		"Material",
		sol::constructors<Material(), Material(const Texture& img), Material(const Material& other), Material(int quality)>(),
		sol::meta_function::type, [](const Material&) { return "Material"; },

		// Field number ID, An ID to identify this `Material` with, being useful for raycast hit results as those can contain a hit ID.
		"ID", sol::property(&Material::getID, &Material::setID),
		// Field Lime.Enum.MaterialType type, Sets the type of this `Material`, determing how the layers interact with themselves and the world.
		"type", sol::property(&Material::getType, &Material::setType),
		// Field boolean fog, Enables fog for this `Material`.
		"fog", sol::property(&Material::getFog, &Material::setFog),
		// Field boolean lighting, Enables lighting for this `Material`.
		"lighting", sol::property(&Material::getLighting, &Material::setLighting),
		// Field boolean normalizeNormals, Corrects lighting on scaled objects with this `Material`.
		"normalizeNormals", sol::property(&Material::getNormalizeNormals, &Material::setNormalizeNormals),
		// Field boolean backfaceCulling, Change backface culling behavior for this `Material`.
		"backfaceCulling", sol::property(&Material::getBFCulling, &Material::setBFCulling),
		// Field boolean frontfaceCulling, Change frontface culling behavior for this `Material`.
		"frontfaceCulling", sol::property(&Material::getFFCulling, &Material::setFFCulling),
		// Field Lime.Enum.Quality quality, Sets the quality of this `Material` using `Lime.Enum.Quality` presets, where Low is unfiltered and High is smooth.
		"quality", sol::property(&Material::getQuality, &Material::setQuality),
		// Field boolean wireframe, Enables wireframe view for this `Material`.
		"wireframe", sol::property(&Material::getWireframe, &Material::setWireframe),
		// Field Lime.Enum.ZOrderMethod zMethod, Sets Z ordering method for this `Material` using `Lime.Enum.ZOrderMethod`.
		"zMethod", sol::property(&Material::getZOrdering, &Material::setZOrdering),
		// Field number opacity, Sets the opacity of this `Material` from 0.0 (invisible) to 1.0 (visible), affecting the transparency of objects with this `Material` applied. (NOTE: Will not affect solid types)
		"opacity", sol::property(&Material::getOpacity, &Material::setOpacity),
		// Field boolean mipmaps, Enables the generation of mipmaps.
		"mipmaps", sol::property(&Material::getMipMaps, &Material::setMipMaps),
		// Field number shine, Sets the shine for this `Material`, ranging from 0 (soft and wide shine) to 1 (harsh and small shine).
		"shine", sol::property(&Material::getShine, &Material::setShine),
		// Field boolean writeToDepth, Enables this `Material` writing to the depth buffer on render, where false is common for transparent objects.
		"writeToDepth", sol::property(&Material::getWriteToDepth, &Material::setWriteToDepth),

		// Field Vec4 ambientColor, Sets the ambient color for this `Material`, the base color.
		"ambientColor", sol::property(
			[](Material& c) { return VEC_LINK(Vec4, AmbientColor); },
			[](Material& c, const Vec4& v) { c.setAmbientColor(v); }
		),

		// Field Vec4 diffuseColor, Sets the diffuse color for this `Material`, the light-affected base color.
		"diffuseColor", sol::property(
			[](Material& c) { return VEC_LINK(Vec4, DiffuseColor); },
			[](Material& c, const Vec4& v) { c.setDiffuseColor(v); }
		),

		// Field Vec4 specularColor, Sets the specular color for this `Material`, the shine color.
		"specularColor", sol::property(
			[](Material& c) { return VEC_LINK(Vec4, SpecularColor); },
			[](Material& c, const Vec4& v) { c.setSpecularColor(v); }
		),

		// Field Vec4 emissiveColor, Sets the emissive color for this `Material`, the color that is seen through shadows, lighting, and fog.
		"emissiveColor", sol::property(
			[](Material& c) { return VEC_LINK(Vec4, EmissiveColor); },
			[](Material& c, const Vec4& v) { c.setEmissiveColor(v); }
		)
	);

	obj[sol::meta_function::to_string] = [](const Material& v) {
		return "Material";
		};

	// Loads a `Shader` into this `Material`.
	// Params Shader shader
	// Returns void
	obj.set_function("loadShader", &Material::applyShader);

	// Clears the `Shader` applied to this `Material`, if any.
	// Returns void
	obj.set_function("clearShader", &Material::clearShader);

	// Loads a `Texture` into this `Material`.
	// Params Texture texture, number layer
	// Params Texture texture
	// Returns void
	obj.set_function("loadTexture",
		sol::overload(
			sol::resolve<void(const Texture&, int)>(&Material::loadTexture),
			sol::resolve<void(const Texture&)>(&Material::loadTexture)
		));

	// Clears the `Texture` in this `Material`.
	// Params number? layer
	// Returns void
	obj.set_function("clearTexture", &Material::clearTexture);

	// Changes the method for `Texture` UV wrapping.
	// Params Lime.Enum.TextureWrapType uMethod, Lime.Enum.TextureWrapType vMethod, number layer
	// Params Lime.Enum.TextureWrapType method, number layer
	// Params Lime.Enum.TextureWrapType method
	// Returns void
	obj.set_function("setTextureWrapMethod",
		sol::overload(
			sol::resolve<void(int, int, int)>(&Material::setTextureUVWrapBehavior),
			sol::resolve<void(int, int)>(&Material::setTextureUVWrapBehavior),
			sol::resolve<void(int)>(&Material::setTextureUVWrapBehavior)
		));

	// Sets the scale of the mapping of a `Texture`.
	// Params Vec2 scale, number layer
	// Params Vec2 scale
	// Returns void
	obj.set_function("setTextureScale",
		sol::overload(
			sol::resolve<void(const Vec2&, int)>(&Material::setTextureScale),
			sol::resolve<void(const Vec2&)>(&Material::setTextureScale)
		));

	// Sets the coordinate offset of a `Texture`.
	// Params Vec2 scroll, number layer
	// Params Vec2 scroll
	// Returns void
	obj.set_function("setTextureOffset",
		sol::overload(
			sol::resolve<void(const Vec2&, int)>(&Material::setTextureScroll),
			sol::resolve<void(const Vec2&)>(&Material::setTextureScroll)
		));

	// Returns the coordinate offset of a `Texture`.
	// Params number? layer
	// Returns Vec2
	obj.set_function("getTextureOffset", &Material::getTextureScroll);

	// End Object
}