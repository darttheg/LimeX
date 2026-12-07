#include "Objects/IrrShaderMat.h"

#include "Objects/Vec2.h"
#include "Objects/Vec3.h"
#include "Objects/Vec4.h"

#include "Renderer.h"
#include <iostream>

static Renderer* r;

static bool wantsHLSL(irr::video::E_DRIVER_TYPE t) {
	return t == irr::video::EDT_DIRECT3D8 || t == irr::video::EDT_DIRECT3D9;
}

static bool endsWith(const std::string& s, const std::string& suffix) {
	return s.size() >= suffix.size() &&
		   s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

IrrShaderMaterial::IrrShaderMaterial(irr::video::IVideoDriver* driver, const std::string& vsPath, const std::string& psPath, int type) {
	auto* gpu = driver->getGPUProgrammingServices();
	if (!gpu) return;

	bool isHlsl = endsWith(vsPath, ".hlsl");
	bool isGlsl = endsWith(vsPath, ".vsh") || endsWith(psPath, ".psh") || endsWith(vsPath, ".glsl");
	bool driverWantsHlsl = wantsHLSL(driver->getDriverType());

	if ((isHlsl && !driverWantsHlsl) || (isGlsl && driverWantsHlsl))
		return;

	this->type = gpu->addHighLevelShaderMaterialFromFiles(
		vsPath.c_str(), "vertexMain", irr::video::EVST_VS_3_0,
		psPath.c_str(), "pixelMain", irr::video::EPST_PS_3_0,
		this,
		static_cast<irr::video::E_MATERIAL_TYPE>(type),
		irr::video::EGSL_DEFAULT
	);
}

void IrrShaderMaterial::setRenderer(Renderer* r1) {
	r = r1;
}

void IrrShaderMaterial::OnSetConstants(irr::video::IMaterialRendererServices* services, irr::s32 userData) {
	auto* driver = services->getVideoDriver();
	if (!driver) return;

	cachedServices = services;

	wvp = driver->getTransform(irr::video::ETS_PROJECTION);
	wvp *= driver->getTransform(irr::video::ETS_VIEW);
	wvp *= driver->getTransform(irr::video::ETS_WORLD);
	world = driver->getTransform(irr::video::ETS_WORLD);

	irr::core::matrix4 wv = driver->getTransform(irr::video::ETS_VIEW);
	wv *= driver->getTransform(irr::video::ETS_WORLD);

	const irr::f32 t = r ? r->getDtTime() : 0.0f;

	irr::core::matrix4 invWorld;
	world.getInverse(invWorld);
	irr::core::matrix4 viewProj = driver->getTransform(irr::video::ETS_PROJECTION);
	viewProj *= driver->getTransform(irr::video::ETS_VIEW);
	irr::core::matrix4 invVP;
	viewProj.getInverse(invVP);

	services->setVertexShaderConstant("mInvWorld", invWorld.pointer(), 16);
	services->setVertexShaderConstant("mInvViewProj", invVP.pointer(), 16);
	services->setVertexShaderConstant("mWorldView", wv.pointer(), 16);
	services->setVertexShaderConstant("mWorldViewProj", wvp.pointer(), 16);
	services->setVertexShaderConstant("mWorld", world.pointer(), 16);
	services->setVertexShaderConstant("uTime", &t, 1);

	const irr::f32 texLayer0 = 0;
	const irr::f32 texLayer1 = 1;
	const irr::f32 texLayer2 = 2;
	const irr::f32 texLayer3 = 3;
	services->setPixelShaderConstant("texture0", &texLayer0, 1);
	services->setPixelShaderConstant("texture1", &texLayer1, 1);
	services->setPixelShaderConstant("texture1", &texLayer2, 1);
	services->setPixelShaderConstant("texture1", &texLayer3, 1);
	services->setPixelShaderConstant("uTime", &t, 1);

	irr::video::SColor fogColor;
	irr::video::E_FOG_TYPE fogType;
	irr::f32 fogStart, fogEnd, fogDensity;
	bool pixelFog, rangeFog;
	driver->getFog(fogColor, fogType, fogStart, fogEnd, fogDensity, pixelFog, rangeFog);

	irr::f32 fogColorF[4] = {
		fogColor.getRed() / 255.0f,
		fogColor.getGreen() / 255.0f,
		fogColor.getBlue() / 255.0f,
		fogColor.getAlpha() / 255.0f
	};
	irr::f32 fogParams[2] = { fogStart, fogEnd };

	services->setVertexShaderConstant("uFogColor", fogColorF, 4);
	services->setPixelShaderConstant("uFogColor", fogColorF, 4);
	services->setVertexShaderConstant("uFogRange", fogParams, 2);
	services->setPixelShaderConstant("uFogRange", fogParams, 2);

	if (r) {
		for (auto& [name, p] : r->getShaderParameters()) {
			services->setVertexShaderConstant(name.c_str(), p.data, p.count);
			services->setPixelShaderConstant(name.c_str(), p.data, p.count);
		}
	}

	for (auto& [name, val] : uniforms) {
		std::visit([&](auto&& v) {
			using T = std::decay_t<decltype(v)>;
			if constexpr (std::is_same_v<T, float>) {
				services->setVertexShaderConstant(name.c_str(), &v, 1);
				services->setPixelShaderConstant(name.c_str(), &v, 1);
			}
			else if constexpr (std::is_same_v<T, int>) {
				const irr::f32 fv = static_cast<irr::f32>(v);
				services->setVertexShaderConstant(name.c_str(), &fv, 1);
				services->setPixelShaderConstant(name.c_str(), &fv, 1);
			}
			else if constexpr (std::is_same_v<T, Vec2>) {
				irr::f32 buf[2] = { v.getX(), v.getY() };
				services->setVertexShaderConstant(name.c_str(), buf, 2);
				services->setPixelShaderConstant(name.c_str(), buf, 2);
			} else if constexpr (std::is_same_v<T, Vec3>) {
				irr::f32 buf[3] = { v.getX(), v.getY(), v.getZ() };
				services->setVertexShaderConstant(name.c_str(), buf, 3);
				services->setPixelShaderConstant(name.c_str(), buf, 3);
			} else if constexpr (std::is_same_v<T, Vec4>) {
				irr::f32 buf[4] = { v.getX(), v.getY(), v.getZ(), v.getW() };
				services->setVertexShaderConstant(name.c_str(), buf, 4);
				services->setPixelShaderConstant(name.c_str(), buf, 4);
			}
		}, val);
	}
}

void IrrShaderMaterial::setUniformFloat(const std::string& name, float v) {
	uniforms[name] = v;
}

void IrrShaderMaterial::setUniformInt(const std::string& name, int v) {
	uniforms[name] = v;
}

void IrrShaderMaterial::setUniformVec2(const std::string& name, const Vec2& v) {
	uniforms[name] = v;
}

void IrrShaderMaterial::setUniformVec3(const std::string& name, const Vec3& v) {
	uniforms[name] = v;
}

void IrrShaderMaterial::setUniformVec4(const std::string& name, const Vec4& v) {
	uniforms[name] = v;
}

void IrrShaderMaterial::setUniformMat4(const std::string& name, const irr::core::matrix4& mat, bool inverse) {
	irr::core::matrix4 m = mat;
	if (inverse) {
		irr::core::matrix4 inv;
		mat.getInverse(inv);
		m = inv;
	}

	const irr::f32* p = m.pointer();
	setUniformVec4(name + "Row0", Vec4(p[0], p[4], p[8], p[12]));
	setUniformVec4(name + "Row1", Vec4(p[1], p[5], p[9], p[13]));
	setUniformVec4(name + "Row2", Vec4(p[2], p[6], p[10], p[14]));
	setUniformVec4(name + "Row3", Vec4(p[3], p[7], p[11], p[15]));
}
