#include "RenderHelper.h"
#include <fstream>
#include <stdexcept>
#include "irrlicht.h"
#include "sol/sol.hpp"

#include "DebugConsole.h"

#include "Objects/Vec2.h"
#include "Objects/Vec3.h"
#include "Objects/Vec4.h"
#include "Objects/Texture.h"
#include "Objects/Mesh.h"
#include "Objects/HitResult.h"

#include "External/CGUIColoredText.h"
#include "External/CTextAnchorSceneNode.h"

static DebugConsole* d = nullptr;
static sol::state* luaState = nullptr;

void RenderHelper::Init(irr::IrrlichtDevice* device) {
	i_device = device;

	i_smgr = i_device->getSceneManager();
	i_driver = i_device->getVideoDriver();
	i_gui = i_device->getGUIEnvironment();
	i_gpu = i_driver->getGPUProgrammingServices();
}

void RenderHelper::SetLuaState(sol::state* s) {
	luaState = s;
}

RenderHelper::RenderHelper(DebugConsole* debug) {
	d = debug;
}

bool RenderHelper::guardRenderingCheck(std::string msg) {
	if (!i_device || !i_smgr) {
		std::string out = "Interaction with renderable components is forbidden until the Lime window has been created.";
		if (!msg.empty()) out = msg;
		d->PostError(out, true, true);
		return false;
	}
	return true;
}

irr::video::IImage* texToImg(irr::video::IVideoDriver* driver, irr::video::ITexture* tex) {
	if (!tex) return nullptr;

	irr::core::dimension2d<u32> texSize = tex->getSize();
	irr::video::ECOLOR_FORMAT format = tex->getColorFormat();
	void* pixelData = tex->lock();
	if (!pixelData) return nullptr;

	irr::video::IImage* image = driver->createImageFromData(format, texSize, pixelData);
	tex->unlock();

	return image;
}

irr::scene::IBillboardSceneNode* RenderHelper::createDebugNode(DEBUG3D_TYPE t) {
	if (!i_device) return nullptr;

	irr::video::SMaterial o;
	o.Lighting = false;
	o.MaterialType = irr::video::E_MATERIAL_TYPE::EMT_TRANSPARENT_ALPHA_CHANNEL_REF;
	o.FogEnable = false;
	o.ZWriteEnable = true;
	o.ZBuffer = irr::video::E_COMPARISON_FUNC::ECFN_ALWAYS;
	o.setFlag(irr::video::E_MATERIAL_FLAG::EMF_BILINEAR_FILTER, false);

	irr::video::ITexture* tex = nullptr;

	switch (t) {
	case DEBUG3D_TYPE::CAMERA:
		tex = i_driver->getTexture("icons/debug_camera.png");
		break;
	case DEBUG3D_TYPE::LIGHT:
		tex = i_driver->getTexture("icons/debug_light.png");
		break;
	case DEBUG3D_TYPE::SKYDOME:
		tex = i_driver->getTexture("icons/debug_skydome.png");
		break;
	case DEBUG3D_TYPE::TEXT:
		tex = i_driver->getTexture("icons/debug_text.png");
		break;
	case DEBUG3D_TYPE::PARTICLES:
		tex = i_driver->getTexture("icons/debug_pfx.png");
		break;
	default:
		tex = i_driver->getTexture("icons/debug_pfx.png"); // Make ? icon?
		break;
	}

	if (!tex) return nullptr;

	o.setTexture(0, tex);
	irr::scene::IBillboardSceneNode* out = i_smgr->addBillboardSceneNode();
	out->getMaterial(0) = o;
	out->setSize(irr::core::dimension2df(1.0f, 1.0f));

	return out;
}

irr::video::ITexture* RenderHelper::createTexture(int w, int h, const std::string& name) {
	if (!guardRenderingCheck()) return nullptr;

	std::string outName = name;
	if (name.empty()) {
		outName = "tex_" + std::to_string(customTexCount);
		customTexCount++;
	}

	const irr::video::E_TEXTURE_CREATION_FLAG fmtFlags[] = {
		irr::video::ETCF_ALWAYS_16_BIT, irr::video::ETCF_ALWAYS_32_BIT,
		irr::video::ETCF_OPTIMIZED_FOR_QUALITY, irr::video::ETCF_OPTIMIZED_FOR_SPEED
	};
	bool was[4];
	for (int i = 0; i < 4; i++) was[i] = i_driver->getTextureCreationFlag(fmtFlags[i]);
	i_driver->setTextureCreationFlag(irr::video::ETCF_ALWAYS_32_BIT, true);
	irr::video::ITexture* tex = i_driver->addTexture(irr::core::dimension2du(w, h), outName.c_str());
	i_driver->setTextureCreationFlag(irr::video::ETCF_ALWAYS_32_BIT, false);
	for (int i = 0; i < 4; i++) if (was[i]) i_driver->setTextureCreationFlag(fmtFlags[i], true);


	if (!tex) {
		d->Warn("Could not create texture " + outName + " of size " + std::to_string(w) + "x" + std::to_string(h));
		return nullptr;
	}

	return tex;
}

irr::video::ITexture* RenderHelper::createTexture(const std::string& path) {
	if (!guardRenderingCheck()) return nullptr;

	irr::video::ITexture* tex = i_driver->getTexture(path.c_str());
	if (!tex) {
		d->Warn("Could not create texture from " + path);
		return nullptr;
	}
	// tex->grab();

	return tex;
}

irr::video::ITexture* RenderHelper::cropTexture(irr::video::ITexture* tex, const Vec2& pos, const Vec2& dim) {
	if (!guardRenderingCheck()) return nullptr;

	irr::video::IImage* img = i_driver->createImage(tex, irr::core::vector2di(pos.getX(), pos.getY()), irr::core::dimension2du(dim.getX(), dim.getY()));
	std::string name = "cropped_";
	name += tex->getName().getInternalName().c_str();
	irr::video::ITexture* out = i_driver->addTexture(name.c_str(), img);

	return out;
}

irr::video::ITexture* RenderHelper::appendTexture(irr::video::ITexture* tex, irr::video::ITexture* toAppend, const Vec2& pos) {
	if (!guardRenderingCheck()) return nullptr;

	irr::video::IImage* srcBase = texToImg(i_driver, tex);
	irr::video::IImage* appendBase = texToImg(i_driver, toAppend);

	appendBase->copyTo(srcBase, irr::core::vector2di(pos.getX(), pos.getY()));
	std::string op = "appended_";
	op += tex->getName().getInternalName().c_str();

	irr::video::ITexture* out = i_driver->addTexture(op.c_str(), srcBase);
	srcBase->drop();
	appendBase->drop();

	return out;
}

static u32 bytesPerPixel(irr::video::ECOLOR_FORMAT fmt) {
	return irr::video::IImage::getBitsPerPixelFromFormat(fmt) / 8;
}

Vec4 RenderHelper::getColor(irr::video::ITexture* tex, const Vec2& pos) {
	if (!guardRenderingCheck()) return Vec4();

	irr::video::IImage* img = texToImg(i_driver, tex);
	irr::video::SColor pCol = img->getPixel(pos.getX(), pos.getY());
	img->drop();

	return Vec4(pCol.getRed(), pCol.getGreen(), pCol.getBlue(), pCol.getAlpha());
}

bool RenderHelper::setColor(irr::video::ITexture* tex, const Vec2& pos, const Vec4& color) {
	if (!guardRenderingCheck()) return false;
	if (!tex) return false;

	int x = (int)pos.getX();
	int y = (int)pos.getY();
	u32 w = tex->getSize().Width;
	u32 h = tex->getSize().Height;

	if (x < 0 || y < 0 || x >= w || y >= h) {
		return false;
	}

	void* pixels = tex->lock(irr::video::ETLM_WRITE_ONLY);
	if (!pixels) return false;

	irr::video::ECOLOR_FORMAT fmt = tex->getColorFormat();
	u32 bpp = bytesPerPixel(fmt);
	u32 pitch = tex->getPitch();

	irr::video::SColor col((u32)color.getW(), (u32)color.getX(), (u32)color.getY(), (u32)color.getZ());
	col.getData((u8*)pixels + y * pitch + x * bpp, fmt);

	tex->unlock();
	return true;
}

bool RenderHelper::setColorRect(irr::video::ITexture* tex, const Vec2& tl, const Vec2& br, const Vec4& color) {
	if (!guardRenderingCheck()) return false;
	if (!tex) return false;

	u32 w = tex->getSize().Width;
	u32 h = tex->getSize().Height;

	if (tl.getX() >= w || tl.getY() >= h || br.getX() < 0 || br.getY() < 0) {
		return false;
	}

	void* pixels = tex->lock(irr::video::ETLM_WRITE_ONLY);
	if (!pixels) return false;

	u32 x0 = (u32)std::clamp((int)tl.getX(), 0, (int)w - 1);
	u32 y0 = (u32)std::clamp((int)tl.getY(), 0, (int)h - 1);
	u32 x1 = (u32)std::clamp((int)br.getX(), 0, (int)w - 1);
	u32 y1 = (u32)std::clamp((int)br.getY(), 0, (int)h - 1);

	irr::video::ECOLOR_FORMAT fmt = tex->getColorFormat();
	u32 bpp = bytesPerPixel(fmt);
	u32 pitch = tex->getPitch();

	irr::video::SColor col((u32)color.getW(), (u32)color.getX(), (u32)color.getY(), (u32)color.getZ());

	for (u32 y = y0; y <= y1; y++) {
		u8* row = (u8*)pixels + y * pitch;
		for (u32 x = x0; x <= x1; x++) {
			col.getData(row + x * bpp, fmt);
		}
	}

	tex->unlock();
	return true;
}

bool RenderHelper::keyColor(irr::video::ITexture* tex, const Vec4& color) {
	if (!guardRenderingCheck()) return false;

	i_driver->makeColorKeyTexture(tex, irr::video::SColor(color.getW(), color.getX(), color.getY(), color.getZ()));
	return true;
}

void RenderHelper::clearTextureWithColor(irr::video::ITexture* tex, const Vec4& color) {
	if (!guardRenderingCheck()) return;
	if (!tex) return;

	void* pixels = tex->lock(irr::video::ETLM_WRITE_ONLY);
	if (!pixels) return;

	u32 w = tex->getSize().Width;
	u32 h = tex->getSize().Height;
	
	irr::video::ECOLOR_FORMAT fmt = tex->getColorFormat();
	u32 bpp = bytesPerPixel(fmt);
	u32 pitch = tex->getPitch();

	irr::video::SColor col((u32)color.getW(), (u32)color.getX(), (u32)color.getY(), (u32)color.getZ());
	for (u32 y = 0; y < h; y++) {
		u8* row = (u8*)pixels + y * pitch;
		for (u32 x = 0; x < w; x++)
			col.getData(row + x * bpp, fmt);
	}

	tex->unlock();
}

bool RenderHelper::setVertexColor(irr::scene::IAnimatedMeshSceneNode* m, const Vec4& color) {
	if (!guardRenderingCheck()) return false;

	irr::scene::IMeshManipulator* meshManipulator = i_smgr->getMeshManipulator();
	irr::scene::IAnimatedMesh* animMesh = m->getMesh();
	irr::video::SColor col(color.getW(), color.getX(), color.getY(), color.getZ());
	
	for (u32 i = 0; i < animMesh->getFrameCount(); i++) {
		meshManipulator->setVertexColors(animMesh->getMesh(i), col);
	}

	return m;
}

irr::scene::ISceneNode* RenderHelper::createEmptyNode() {
	if (!guardRenderingCheck()) return nullptr;
	return i_smgr->addEmptySceneNode();
}

irr::scene::ISceneNode* RenderHelper::createSkydomeNode(irr::video::ITexture* tex) {
	if (!guardRenderingCheck()) return nullptr;
	return i_smgr->addSkyDomeSceneNode(tex, 32, 16, 1.0, 2.0, 200.0);
}

irr::scene::IBillboardSceneNode* RenderHelper::createBillboardNode() {
	if (!guardRenderingCheck()) return nullptr;
	return i_smgr->addBillboardSceneNode();
}

irr::scene::CTextAnchorSceneNode* RenderHelper::createText3DNode(irr::gui::CGUIColoredText* src) {
	if (!guardRenderingCheck()) return nullptr;
	return new CTextAnchorSceneNode(i_smgr->getRootSceneNode(), i_smgr, i_gui, src);
}

irr::scene::ILightSceneNode* RenderHelper::createLight() {
	if (!guardRenderingCheck()) return nullptr;
	return i_smgr->addLightSceneNode(i_smgr->getRootSceneNode());
}

irr::scene::IParticleSystemSceneNode* RenderHelper::createParticleSystem() {
	if (!guardRenderingCheck()) return nullptr;
	return i_smgr->addParticleSystemSceneNode(i_smgr->getRootSceneNode());
}

irr::scene::ITriangleSelector* RenderHelper::createTriangleSelector(irr::scene::IAnimatedMeshSceneNode* m) {
	if (!m) return nullptr;

	return i_smgr->createOctreeTriangleSelector(m->getMesh(), m, 32);
}

static bool isValidFilePath(irr::IrrlichtDevice* dev, const std::string& path) {
	if (!dev) return false;
	irr::io::IFileSystem* fs = dev->getFileSystem();
	return fs->existFile(path.c_str());
}

irr::scene::IAnimatedMesh* RenderHelper::createMesh(const std::string& path) {
	if (!guardRenderingCheck()) return nullptr;

	if (!isValidFilePath(i_device, path)) {
		d->Warn("Could not load Mesh from path " + path + ": file does not exist.");
		return nullptr;
	}

	irr::scene::IAnimatedMesh* out = i_smgr->getMesh(path.c_str());
	if (!out) {
		d->Warn("Could not load Mesh from path " + path + ": Mesh could not be created from file.");
	}
	
	return out;
}

irr::scene::IAnimatedMeshSceneNode* RenderHelper::createEmptyMesh() {
	if (!guardRenderingCheck()) return nullptr;
	return i_smgr->addAnimatedMeshSceneNode(nullptr, 0, -1,
		   irr::core::vector3df(),
		   irr::core::vector3df(),
		   irr::core::vector3df(1.f),
		   true
		);
}

irr::scene::IAnimatedMeshSceneNode* RenderHelper::createAnimatedMesh(irr::scene::IAnimatedMesh* m) {
	if (!guardRenderingCheck()) return nullptr;
	if (!m) {
		irr::scene::IAnimatedMeshSceneNode* err = i_smgr->addAnimatedMeshSceneNode(i_smgr->getMesh("meshes/error.obj"));
		irr::video::SMaterial mat = irr::video::SMaterial();
		mat.Lighting = false;
		mat.AmbientColor = irr::video::SColor(255);
		mat.setTexture(0, i_driver->getTexture("error"));
		mat.setFlag(irr::video::E_MATERIAL_FLAG::EMF_BILINEAR_FILTER, false);
		mat.UseMipMaps = false;
		err->getMaterial(0) = mat;
		return err;
	}

	irr::scene::IAnimatedMeshSceneNode* out = i_smgr->addAnimatedMeshSceneNode(m);

	return out;
}

irr::scene::IMeshSceneNode* RenderHelper::createOctreeMesh(irr::scene::IAnimatedMeshSceneNode* m) {
	if (!guardRenderingCheck()) return nullptr;

	irr::scene::IMesh* sm = m->getMesh()->getMesh(0);
	return i_smgr->addOctreeSceneNode(sm);
}

Mesh RenderHelper::createCubeMesh(const Vec3& size) {
	if (!guardRenderingCheck()) return Mesh();
	const irr::scene::IGeometryCreator* g = i_smgr->getGeometryCreator();
	irr::scene::IMesh* out = g->createCubeMesh(irr::core::vector3df(size.getX(), size.getY(), size.getZ()));
	Mesh o = Mesh(out);
	out->drop();
	return o;
}

Mesh RenderHelper::createSphereMesh(float r, int polyCount) {
	if (!guardRenderingCheck()) return Mesh();
	const irr::scene::IGeometryCreator* g = i_smgr->getGeometryCreator();
	irr::scene::IMesh* out = g->createSphereMesh(r, polyCount, polyCount);
	Mesh o = Mesh(out);
	out->drop();
	return o;
}

Mesh RenderHelper::createCylinderMesh(float r, float l, int polyCount, bool closed) {
	if (!guardRenderingCheck()) return Mesh();
	const irr::scene::IGeometryCreator* g = i_smgr->getGeometryCreator();
	irr::scene::IMesh* out = g->createCylinderMesh(r, l, polyCount, irr::video::SColor(255), closed);
	Mesh o = Mesh(out);
	out->drop();
	return o;
}

Mesh RenderHelper::createPlaneMesh(const Vec2& tileSize, const Vec2& tileCount, const Vec2& texRepeat) {
	if (!guardRenderingCheck()) return Mesh();
	const irr::scene::IGeometryCreator* g = i_smgr->getGeometryCreator();
	irr::scene::IMesh* out = g->createPlaneMesh(irr::core::dimension2df(tileSize.getX(), tileSize.getY()), irr::core::dimension2du(tileCount.getX(), tileCount.getY()), 0, irr::core::dimension2df(texRepeat.getX(), texRepeat.getY()));
	Mesh o = Mesh(out);
	out->drop();
	return o;
}

Mesh RenderHelper::createTangentMesh(const std::string& path) {
	if (!guardRenderingCheck()) return Mesh();

	if (!isValidFilePath(i_device, path)) {
		d->Warn("Could not create Mesh from path " + path + ": file does not exist.");
		return nullptr;
	}

	irr::scene::IAnimatedMesh* src = i_smgr->getMesh(path.c_str());
	if (!src || src->getFrameCount() == 0) {
		d->Warn("Could not load Mesh from path " + path + ": Mesh could not be created from file.");
		return Mesh();
	}

	irr::scene::IMesh* tang = i_smgr->getMeshManipulator()->createMeshWithTangents(src->getMesh(0), false, false, false, true);
	if (!tang) {
		d->Warn("Could not load Mesh from path " + path + ": Mesh could not be created from file.");
		return Mesh();
	}

	irr::scene::SAnimatedMesh* out = new irr::scene::SAnimatedMesh(tang);
	tang->drop();
	out->recalculateBoundingBox();

	Mesh res(out);
	out->drop();
	return res;
}

#include "Objects/DebugRaycastNode.h"
HitResult RenderHelper::fireRaycast(const Vec3& start, const Vec3& end, bool includeMaterial, float life) {
	if (!guardRenderingCheck()) return HitResult();

	scene::ISceneCollisionManager* collisionManager = i_smgr->getSceneCollisionManager();
	core::line3d<f32> ray(core::vector3df(start.getX(), start.getY(), start.getZ()), core::vector3df(end.getX(), end.getY(), end.getZ()));

	core::vector3df hitPosition;
	core::triangle3df hitTriangle;
	scene::ISceneNode* pickedNode = collisionManager->getSceneNodeAndCollisionPointFromRay(ray, hitPosition, hitTriangle, false);

	HitResult out;
	out.startPos = start;
	out.endPos = end;
	out.attr = sol::nil;

	if (pickedNode) {
		out.hit = true;
		out.attr = getAttributes(pickedNode);
		out.objID = pickedNode->getID();
		out.endPos = Vec3(hitPosition.X, hitPosition.Y, hitPosition.Z);
		irr::core::vector3df n = hitTriangle.getNormal().normalize();
		out.normal = Vec3(n.X, n.Y, n.Z);

		if (pickedNode->getMaterialCount() <= 1)
			out.matID = pickedNode->getMaterial(0).ID;
		else if (includeMaterial && pickedNode->getTriangleSelector()) {
			auto* node = static_cast<irr::scene::IAnimatedMeshSceneNode*>(pickedNode);
			irr::scene::IMesh* m = node->getMesh();

			const irr::core::matrix4& toWorld = pickedNode->getAbsoluteTransformation();
			irr::core::matrix4 toLocal;

			if (m && toWorld.getInverse(toLocal)) {
				irr::core::vector3df localHit = hitPosition;
				toLocal.transformVect(localHit);

				const irr::core::vector3df pad(0.01f);
				const irr::core::aabbox3df area(localHit - pad, localHit + pad);

				for (u32 b = 0; b < m->getMeshBufferCount(); ++b) {
					irr::scene::IMeshBuffer* buf = m->getMeshBuffer(b);
					if (buf->getIndexType() != irr::video::EIT_16BIT) continue;

					const u16* ind = buf->getIndices();
					for (u32 i = 0; i + 2 < buf->getIndexCount(); i += 3) {
						irr::core::triangle3df tri(
							buf->getPosition(ind[i]),
							buf->getPosition(ind[i + 1]),
							buf->getPosition(ind[i + 2])
						);

						if (tri.isTotalOutsideBox(area)) continue;

						toWorld.transformVect(tri.pointA);
						toWorld.transformVect(tri.pointB);
						toWorld.transformVect(tri.pointC);

						if (tri == hitTriangle) {
							out.matID = pickedNode->getMaterial(b).ID;
							goto found;
						}
					}
				}
			}

		found:;
		}
	}
	
	if (life > 0) {
		RaycastVisualSceneNode* deb = new RaycastVisualSceneNode(i_smgr->getRootSceneNode(), i_smgr);
		deb->start = ray.start;
		deb->end = pickedNode ? hitPosition : ray.end;
		deb->hit = pickedNode;
		deb->life = life;
		deb->drop();
	}

	return out;
}

HitResult RenderHelper::fireScreenRaycast(const Vec2& start, float len, bool includeMaterial, float life) {
	if (!guardRenderingCheck()) return HitResult();
	irr::scene::ICameraSceneNode* c = i_smgr->getActiveCamera();
	if (!c) return HitResult();

	float w = targetW;
	float h = targetH;
	if (w <= 0 || h <= 0) {
		w = (float)i_driver->getViewPort().getWidth();
		h = (float)i_driver->getViewPort().getHeight();
	}

	const irr::scene::SViewFrustum* f = c->getViewFrustum();
	irr::core::vector3df farLeftUp = f->getFarLeftUp();
	irr::core::vector3df leftToRight = f->getFarRightUp() - farLeftUp;
	irr::core::vector3df upToDown = f->getFarLeftDown() - farLeftUp;

	float dx = start.getX() / w;
	float dy = start.getY() / h;

	irr::core::line3df ray;
	if (c->isOrthogonal())
		ray.start = f->cameraPosition + leftToRight * (dx - 0.5f) + upToDown * (dy - 0.5f);
	else
		ray.start = f->cameraPosition;
	ray.end = farLeftUp + leftToRight * dx + upToDown * dy;

	irr::core::vector3df dir = ray.getVector().normalize();
	Vec3 startPos(ray.start.X, ray.start.Y, ray.start.Z);
	Vec3 endPos(ray.start.X + dir.X * len, ray.start.Y + dir.Y * len, ray.start.Z + dir.Z * len);

	return fireRaycast(startPos, endPos, includeMaterial, life);
}

#include <map>
bool RenderHelper::combineChildMeshes(irr::scene::IAnimatedMeshSceneNode* node) {
	if (!guardRenderingCheck()) return false;
	if (!node || !node->getMesh() || node->getChildren().getSize() == 0) return false;

	std::map<void*, std::pair<irr::scene::SMeshBuffer*, u32>> slots;
	std::vector<void*> slotOrder;

	auto getSlot = [&](irr::scene::IMeshBuffer* src, irr::scene::IAnimatedMeshSceneNode* srcNode, u32 bufIdx) -> std::pair<irr::scene::SMeshBuffer*, u32>& {
		irr::video::SMaterial mat = srcNode->getMaterial(bufIdx);

		for (auto& key : slotOrder) {
			auto& [buf, offset] = slots[key];
			if (buf->Material == mat) return slots[key];
		}

		void* key = (void*)src;
		auto* buf = new irr::scene::SMeshBuffer();
		buf->Material = mat;
		slots[key] = { buf, 0 };
		slotOrder.push_back(key);
		return slots[key];
	};

	auto extractVertex = [](irr::scene::IMeshBuffer* buf, u32 idx) -> irr::video::S3DVertex {
		switch (buf->getVertexType()) {
		case irr::video::EVT_STANDARD:
			return ((irr::video::S3DVertex*)buf->getVertices())[idx];
		case irr::video::EVT_2TCOORDS: {
			auto& v = ((irr::video::S3DVertex2TCoords*)buf->getVertices())[idx];
			return irr::video::S3DVertex(v.Pos, v.Normal, v.Color, v.TCoords);
		}
		case irr::video::EVT_TANGENTS: {
			auto& v = ((irr::video::S3DVertexTangents*)buf->getVertices())[idx];
			return irr::video::S3DVertex(v.Pos, v.Normal, v.Color, v.TCoords);
		}
		default:
			return irr::video::S3DVertex();
		}
	};

	auto appendMesh = [&](irr::scene::IMesh* mesh, irr::scene::IAnimatedMeshSceneNode* srcNode, const irr::core::matrix4& transform) {
		if (!mesh) return;
		for (u32 i = 0; i < mesh->getMeshBufferCount(); i++) {
			auto* src = mesh->getMeshBuffer(i);
			auto& [dst, vertOffset] = getSlot(src, srcNode, i);

			auto* verts = (irr::video::S3DVertex*)src->getVertices();
			for (u32 j = 0; j < src->getVertexCount(); j++) {
				irr::video::S3DVertex vert = extractVertex(src, j);
				transform.transformVect(vert.Pos);
				transform.rotateVect(vert.Normal);
				dst->Vertices.push_back(vert);
			}

			u16* idx = (u16*)src->getIndices();
			for (u32 k = 0; k < src->getIndexCount(); k++) {
				dst->Indices.push_back(idx[k] + (u16)vertOffset);
			}

			vertOffset += src->getVertexCount();
		}
	};

	std::function<void(irr::scene::ISceneNode*, const irr::core::matrix4&)> walk;
	walk = [&](irr::scene::ISceneNode* n, const irr::core::matrix4& parentTransform) {
		auto* child = dynamic_cast<irr::scene::IAnimatedMeshSceneNode*>(n);
		if (child && child->getMesh()) {
			irr::core::matrix4 world = parentTransform * child->getRelativeTransformation();
			appendMesh(child->getMesh()->getMesh(child->getFrameNr()), child, world);
			for (auto it = child->getChildren().begin(); it != child->getChildren().end(); ++it) {
				walk(*it, world);
			}
		}
	};

	appendMesh(node->getMesh()->getMesh(node->getFrameNr()), node, irr::core::matrix4());

	for (auto it = node->getChildren().begin(); it != node->getChildren().end(); ++it) {
		walk(*it, irr::core::matrix4());
	}

	std::vector<irr::video::SMaterial> matList;

	auto* result = new irr::scene::SMesh();
	for (auto& key : slotOrder) {
		auto& [buf, offset] = slots[key];
		buf->recalculateBoundingBox();
		matList.push_back(buf->Material);
		result->addMeshBuffer(buf);
		buf->drop();
	}
	result->recalculateBoundingBox();

	auto* outMesh = new irr::scene::SAnimatedMesh(result);
	result->drop();
	node->setMesh(outMesh); // Destroy old mesh?
	outMesh->drop();

	for (u32 i = 0; i < matList.size(); i++) {
		node->getMaterial(i) = matList[i];
	}

	return true;
}

Vec2 RenderHelper::toScreenPos(const Vec3& pos) {
	if (!guardRenderingCheck()) return Vec2();
	irr::scene::ICameraSceneNode* c = i_smgr->getActiveCamera();
	if (!c) return Vec2();

	float w = targetW;
	float h = targetH;

	if (w <= 0 || h <= 0) {
		w = (float)i_driver->getViewPort().getWidth();
		h = (float)i_driver->getViewPort().getHeight();
	}

	irr::core::matrix4 trans = c->getProjectionMatrix();
	trans *= c->getViewMatrix();

	irr::f32 p[4] = { pos.getX(), pos.getY(), pos.getZ(), 1.0f };
	trans.multiplyWith1x4Matrix(p);
	if (p[3] < 0) return Vec2();

	float zDiv = p[3] == 0.0f ? 1.0f : 1.0f / p[3];
	float hw = w * 0.5f;
	float hh = h * 0.5f;
	return Vec2(hw + hw * p[0] * zDiv, hh - hh * p[1] * zDiv);
}

int RenderHelper::getCurrentTime() {
	return i_device ? i_device->getTimer()->getTime() : 0;
}

irr::scene::ISceneNodeAnimator* RenderHelper::createDestroyAnimator(int ms) {
	return i_device ? i_smgr->createDeleteAnimator(ms) : nullptr;
}

irr::scene::ISceneNodeAnimator* RenderHelper::createFlyStraightAnimator(const Vec3& start, const Vec3& end, int ms, bool loops, bool pingPong) {
	return i_device ? i_smgr->createFlyStraightAnimator(irr::core::vector3df(start.getX(), start.getY(), start.getZ()), irr::core::vector3df(end.getX(), end.getY(), end.getZ()), ms, loops, pingPong) : nullptr;
}

irr::scene::ISceneNodeAnimator* RenderHelper::createRotationAnimator(const Vec3& rot) {
	const float mult = 10.0f / 1000.0f;
	return i_device ? i_smgr->createRotationAnimator(irr::core::vector3df(rot.getX() * mult, rot.getY() * mult, rot.getZ() * mult)) : nullptr;
}

irr::scene::ICameraSceneNode* RenderHelper::createCameraNode() {
	if (!guardRenderingCheck()) return nullptr;
	irr::scene::ICameraSceneNode* cur = i_smgr->getActiveCamera();
	irr::scene::ICameraSceneNode* out = i_smgr->addCameraSceneNode();
	if (cur) i_smgr->setActiveCamera(cur);

	return out;
}

void RenderHelper::updateCameraMatrix(irr::scene::ICameraSceneNode* c, float w, float h) {
	if (!c || w <= 0 || h <= 0) return;
	float aspect = w / h;

	if (c->isTrulyOrthogonal) {
		irr::core::matrix4 orthoMat;
		const float viewH = std::max(c->getFOV() * irr::core::RADTODEG / 5.0f, 0.001f);
		orthoMat.buildProjectionMatrixOrthoLH(viewH * aspect, viewH, c->getNearValue(), c->getFarValue());
		c->setProjectionMatrix(orthoMat, true);
	} else {
		c->setAspectRatio(w / h);
		c->setProjectionMatrix(c->getProjectionMatrix(), false);
	}
}

void RenderHelper::setActiveCamera(irr::scene::ICameraSceneNode* c, irr::scene::ISceneNode* l, irr::scene::ISceneNode* f) {
	if (!guardRenderingCheck()) return;
	i_smgr->setActiveCamera(c);
	cleft = l;
	cforward = f;
}

irr::scene::ICameraSceneNode* RenderHelper::getActiveCamera() {
	if (!guardRenderingCheck()) return nullptr;
	return i_smgr->getActiveCamera();
}

irr::gui::CGUIColoredText* RenderHelper::createColoredText2D() {
	if (!guardRenderingCheck()) return nullptr;

	irr::core::rect<irr::s32> r(0, 0, 128, 64);
	irr::gui::CGUIColoredText* out = new irr::gui::CGUIColoredText(i_gui, i_gui->getRootGUIElement(), -1, r);
	out->drop();
	return out;
}

irr::gui::IGUIStaticText* RenderHelper::createStaticText() {
	if (!guardRenderingCheck()) return nullptr;

	return i_gui->addStaticText(L"", irr::core::recti(0, 0, 64, 64), false, true, i_gui->getRootGUIElement());
}

irr::gui::IGUIImage* RenderHelper::createGUIImage() {
	if (!guardRenderingCheck()) return nullptr;

	irr::gui::IGUIImage* img = i_gui->addImage(irr::core::recti(0, 0, 64, 64), i_gui->getRootGUIElement());
	img->setImage(i_driver->getTexture("blank"));

	return img;
}

irr::gui::IGUIButton* RenderHelper::createButton() {
	if (!guardRenderingCheck()) return nullptr;
	irr::gui::IGUIButton* out = i_gui->addButton(irr::core::recti(5,5,5,5));
	out->setDrawBorder(false);

	return out;
}

irr::gui::IGUIElement* RenderHelper::getGUIRoot() {
	return i_gui ? i_gui->getRootGUIElement() : nullptr;
}

irr::gui::IGUIEditBox* RenderHelper::createEditBox() {
	if (!guardRenderingCheck()) return nullptr;

	return i_gui->addEditBox(L"", irr::core::recti(0, 0, 100, 36), true, i_gui->getRootGUIElement());
}

sol::object RenderHelper::getAttribute(irr::scene::ISceneNode* node, sol::object key) {
	auto it = attributes.find(node);
	if (it == attributes.end()) return sol::nil;
	return it->second.get<sol::object>(key);
}

void RenderHelper::setAttribute(irr::scene::ISceneNode* node, sol::object key, sol::object value) {
	if (attributes.find(node) == attributes.end())
		attributes[node] = luaState->create_table();
	attributes[node].set(key, value);
}

sol::table RenderHelper::getAttributes(irr::scene::ISceneNode* node) {
	auto it = attributes.find(node);
	if (it == attributes.end()) return sol::nil;
	return it->second;
}

void RenderHelper::clearAttributes(irr::scene::ISceneNode* node) {
	attributes.erase(node);
}