#include <Windows.h>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <filesystem>
namespace fs = std::filesystem;

typedef void* (*FUNC_Lime_Create)();
typedef int (*FUNC_Lime_Run)(void* handle, int argc, const char** argv, const void* data, size_t size);
typedef void (*FUNC_Lime_End)(void* handle);

struct Footer {
	uint64_t offset;
	uint64_t size;
	char magic[8];
};

static bool LoadPkg(std::vector<char>& outData) {
	char path[MAX_PATH];
	DWORD len = GetModuleFileNameA(nullptr, path, MAX_PATH);
	if (len == 0 || len >= MAX_PATH) return false;

	std::ifstream f(path, std::ios::binary | std::ios::ate);
	if (!f.is_open()) return false;

	std::streamoff fileSize = f.tellg();
	if (fileSize < (std::streamoff)sizeof(Footer)) return false;

	f.seekg(fileSize - (std::streamoff)sizeof(Footer), std::ios::beg);

	Footer foot{};
	f.read(reinterpret_cast<char*>(&foot), sizeof(foot));
	if (!f.good()) return false;

	const char expected[8] = { 'L', 'I', 'M', 'E', 'P', 'K', 'G', '\0' };
	if (std::memcmp(foot.magic, expected, 8) != 0) return false;

	outData.resize((size_t)foot.size);
	f.seekg((std::streamoff)foot.offset, std::ios::beg);
	f.read(outData.data(), (std::streamsize)foot.size);
	if (!f.good()) return false;

	return true;
}

static void writeStr(std::vector<char>& out, const std::string& s) {
	uint32_t len = (uint32_t)s.size();
	const char* p = (const char*)&len;
	out.insert(out.end(), p, p + sizeof(len));
	out.insert(out.end(), s.begin(), s.end());
}

static bool LoadProject(const fs::path& root, std::vector<char>& outData) {
	std::string entryName = "";
	std::vector<char> body;
	uint32_t count = 0;

	for (auto it = fs::recursive_directory_iterator(root); it != fs::recursive_directory_iterator(); ++it) {
		if (it->is_directory()) {
			std::string dirName = it->path().filename().string();
			if (dirName == ".git" || (it.depth() == 0 && dirName == "bin"))
				it.disable_recursion_pending();
			continue;
		}
		if (it->path().extension() != ".lua") continue;

		std::ifstream f(it->path(), std::ios::binary);
		std::string code((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
		if (code.empty()) continue;
		if (code.substr(0, code.find('\n')).find("---@ignore") != std::string::npos) continue;

		std::string name = fs::relative(it->path(), root).generic_string();
		name.erase(name.size() - 4);
		std::replace(name.begin(), name.end(), '/', '.');

		if (it->path().filename() == "main.lua") entryName = name;
		writeStr(body, name);
		writeStr(body, code);
		count++;
	}

	if (entryName.empty()) return false;

	outData.clear();
	writeStr(outData, entryName);
	const char* p = (const char*)&count;
	outData.insert(outData.end(), p, p + sizeof(count));
	outData.insert(outData.end(), body.begin(), body.end());
	return true;
}

int WINAPI WinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance, _In_ LPSTR lpCmdLine, _In_ int nShowCmd) {
	char exePath[MAX_PATH];
	GetModuleFileNameA(nullptr, exePath, MAX_PATH);
	std::string dir(exePath);
	dir = dir.substr(0, dir.find_last_of("\\/"));

	// Embedded package is used (if embedded, packaged) otherwise read lua files (dev)
	std::vector<char> pkg;
	bool embedded = LoadPkg(pkg);
	bool dev = !embedded && __argc >= 3 && strcmp(__argv[1], "--project") == 0;
	if (dev) {
		dir = __argv[2];

		// dlls
		std::vector<char> oldPath(32768);
		GetEnvironmentVariableA("PATH", oldPath.data(), (DWORD)oldPath.size());
		SetEnvironmentVariableA("PATH", (dir + ";" + oldPath.data()).c_str());
	}

	SetCurrentDirectoryA(dir.c_str());

	std::string libPath = dir + "\\lib";
	SetDllDirectoryA(libPath.c_str());

	HMODULE engine = LoadLibraryA("LimeEngine.dll");

	if (!engine) {
		MessageBoxA(NULL, "Missing LimeEngine.dll or associated app .dll files", "LimePlayer", MB_ICONERROR);
		return 1;
	}

	FUNC_Lime_Create Lime_Create = (FUNC_Lime_Create)GetProcAddress(engine, "Lime_Create");
	FUNC_Lime_Run Lime_Run = (FUNC_Lime_Run)GetProcAddress(engine, "Lime_Run");
	FUNC_Lime_End Lime_End = (FUNC_Lime_End)GetProcAddress(engine, "Lime_End");

	if (!Lime_Create || !Lime_Run || !Lime_End) {
		MessageBoxA(NULL, "LimeEngine.dll is missing required exports", "LimePlayer", MB_ICONERROR);
		return 1;
	}

	//
	if (dev) {
		try {
			if (!LoadProject(dir, pkg)) {
				MessageBoxA(NULL, "No main.lua found", "LimePlayer", MB_ICONERROR);
				return 1;
			}
		} catch (const std::exception& e) {
			MessageBoxA(NULL, e.what(), "LimePlayer", MB_ICONERROR);
			return 1;
		}
	} else if (!embedded) {
		MessageBoxA(NULL, "Embedded Lime package was not found or is invalid", "LimePlayer", MB_ICONERROR);
		return 1;
	}

	void* handle = Lime_Create();
	if (!handle) {
		MessageBoxA(NULL, "Engine creation failed", "LimePlayer", MB_ICONERROR);
		return 1;
	}

	int argc = 0;
	LPWSTR* argvW = CommandLineToArgvW(GetCommandLineW(), &argc);
	if (!argvW) {
		MessageBoxA(NULL, "Failed to parse command line", "LimePlayer", MB_ICONERROR);
		FreeLibrary(engine);
		return 1;
	}

	std::vector<std::string> argvStrings;
	std::vector<const char*> argv;

	argvStrings.reserve(argc);
	argv.reserve(argc);

	for (int i = 0; i < argc; ++i) {
		if (dev && (i == 1 || i == 2)) continue;
		int needed = WideCharToMultiByte(CP_UTF8, 0, argvW[i], -1, nullptr, 0, nullptr, nullptr);
		if (needed <= 0) {
			LocalFree(argvW);
			FreeLibrary(engine);
			MessageBoxA(NULL, "Failed to convert command line argument", "LimePlayer", MB_ICONERROR);
			return 1;
		}

		std::string s;
		s.resize((size_t)needed);

		int written = WideCharToMultiByte(CP_UTF8, 0, argvW[i], -1, &s[0], needed, nullptr, nullptr);

		if (written <= 0) {
			LocalFree(argvW);
			FreeLibrary(engine);
			MessageBoxA(NULL, "Failed to convert command line argument", "LimePlayer", MB_ICONERROR);
			return 1;
		}

		if (!s.empty() && s.back() == '\0')
			s.pop_back();

		argvStrings.push_back(std::move(s));
		argv.push_back(argvStrings.back().c_str());
	}

	LocalFree(argvW);

	int result = Lime_Run(handle, (int)argv.size(), argv.data(), pkg.data(), pkg.size());

	Lime_End(handle);

	return result;
}