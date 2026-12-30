#pragma once

extern "C" {
	#include "lua.h"
	#include "lualib.h"
	#include "lauxlib.h"
}

#include <string>
#include <sol/sol.hpp>
#include <unordered_map>
#include <memory>
#include <vector>

class Window;
class DebugConsole;
class Renderer;
class Event;
class Receiver;
class FrameLimiter;
class RenderHelper;
class GUIManager;
class SoundManager;
class PhysicsManager;
class NetworkManager;
class WebManager;

struct WindowConfig {
	int driverType = 0;
	std::vector<int> windowSize{ 640, 480 };
	std::vector<int> renderSize{ 640, 480 };
	int frameRate = 60;
	bool vSync = false;
	std::string title = "Lime App";
	bool maximizable = true;
	bool resizable = true;
	bool fullscreen = false;
	bool scaleRenderToWindow = true;
	bool keepAspectRatio = false;
	bool stencil = false;
	bool headless = false;
};

class Application {
public:
	Application() = default;
	~Application() = default;

	std::shared_ptr<Event> LimeInit = nullptr;
	std::shared_ptr<Event> LimeStart = nullptr;
	std::shared_ptr<Event> LimePostStart = nullptr;
	std::shared_ptr<Event> LimeUpdate = nullptr;
	std::shared_ptr<Event> LimeEnd = nullptr;
	bool didPostStart = false;

	bool Init(const void* data, size_t size, int argc, const char** argv);
	bool Run();
	void EndApp();

	// Do not use to end from user! This is used by Lime.
	bool Stop();

	DebugConsole* GetDebugConsole() { return console; }
	Renderer* GetRenderer() { return renderer; }
	RenderHelper* GetRenderHelper();
	GUIManager* GetGUIManager();
	Window* GetWindow() { return window; }
	Receiver* GetReceiver() { return receiver; }
	bool IsRunning() { return running; }
	sol::state& GetLuaState() { return *lua; }
	SoundManager* GetSoundManager() { return soundManager; }
	NetworkManager* GetNetworkManager() { return network; }
	PhysicsManager* GetPhysicsManager();
	WebManager* GetWebManager() { return web; }
	
	std::string GetLuaLocation();

	WindowConfig GetConfig() { return windowCfg; }
	void SetConfig(WindowConfig cfg) { windowCfg = cfg; didInitCfg = true; }

	void setTargetFrameRate(int fps);
	int getFrameRate();
	void updateFrameRate();
	void setVSync(bool on);
	bool getVSync();
	void setDebugConfig(bool on, bool write = false, bool suppress = false);
	int getMemoryUsage();
	void parseCommandLine(int argc, const char** argv);
	sol::object getCommandLineValue(const std::string& key);
	void displayMessage(const std::string& title, const std::string message, int img = 0);
	bool addArchive(const std::string& path);

	void warnGarbageCollection(const std::string& path);

private:
	bool CreateWindows();
	void DoLuaBinding();
	bool RunEntry();
	uint16_t LoadPackage(const void* data, size_t size);
	static int LuaPackageFinder(lua_State* l);
	void InstallPackageFinder();
	void InstallExternalFinder();
	sol::object FindExternalModule(const std::string& name);
	std::string externalModuleRoot = ".";

	// Lua
	std::unique_ptr<sol::state> lua;
	std::string entryModuleName;
	std::unordered_map<std::string, std::string> modules;
	void setSandboxFileIO();

	// Debug console
	struct DebugConfig { bool on, write, suppress; };
	DebugConfig debugCfg{};
	DebugConsole* console = nullptr;

	// Sound
	SoundManager* soundManager = nullptr;

	// Window & Renderer
	Window* window = nullptr;
	Renderer* renderer = nullptr;
	FrameLimiter* limiter = nullptr;
	int curFps = 0;

	// Window parameters
	WindowConfig windowCfg;
	bool didInitCfg = false;
	bool running = false;
	bool initSuccess = true;

	// Input
	Receiver* receiver = nullptr;

	// Cmd
	std::unordered_map<std::string, std::string> cmd;

	// Networking
	NetworkManager* network = nullptr;

	// Web
	WebManager* web = nullptr;
};