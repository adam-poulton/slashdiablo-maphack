#include "D2gl.h"
#include <Windows.h>
#include <algorithm>
#include <cstring>
#include <string>

namespace {
	// D2GLConfigId, from D2GL's d2gl.h.
	enum ConfigId { ConfigHdText = 3, ConfigMinimap = 5 };

	typedef BOOL(__stdcall* ConfigQuery)(int id);

	// Asked for only once a game is being drawn, which is after the renderer has
	// been loaded.
	bool IsOn(ConfigId id) {
		static const ConfigQuery query = [] {
			HMODULE wrapper = GetModuleHandleA("glide3x.dll");
			return wrapper ? (ConfigQuery)GetProcAddress(wrapper, "_d2glConfigQueryImpl@4") : NULL;
		}();
		return query && query(id);
	}

	// D2GL's own rule: d2gl.ini where the game was started, or d2gl_NAME.ini for
	// a game started with -config NAME.
	std::string SettingsPath() {
		char folder[MAX_PATH] = "";
		GetCurrentDirectoryA(sizeof(folder), folder);
		std::string file = "d2gl.ini";
		const char* const option = "-config ";
		if (const char* at = strstr(GetCommandLineA(), option)) {
			const std::string rest = at + strlen(option);
			const std::string name = rest.substr(0, rest.find(' '));
			if (!name.empty())
				file = "d2gl_" + name + ".ini";
		}
		return std::string(folder) + "\\" + file;
	}

	// What D2GL takes a setting that is missing to be, and the heights it allows.
	const int kDefaultHeight = 140;
	const int kMinHeight = 100;
	const int kMaxHeight = 200;

	const ULONGLONG kReadEveryMs = 1000;
}

namespace D2gl {

bool DrawsHdText() {
	return IsOn(ConfigHdText);
}

bool HasMinimap() {
	return IsOn(ConfigMinimap);
}

Minimap MinimapSetup() {
	static const std::string path = SettingsPath();
	static Minimap setup = { true, kDefaultHeight };
	static ULONGLONG readAt = 0;

	const ULONGLONG now = GetTickCount64();
	if (readAt == 0 || now - readAt >= kReadEveryMs) {
		readAt = now;
		char over[10] = "";
		GetPrivateProfileStringA("Feature", "mini_map_text_over", "true", over, sizeof(over),
			path.c_str());
		setup.textOver = strcmp(over, "true") == 0 || strcmp(over, "1") == 0;
		const int height = (int)GetPrivateProfileIntA("Feature", "mini_map_height",
			kDefaultHeight, path.c_str());
		setup.height = (std::max)(kMinHeight, (std::min)(height, kMaxHeight));
	}
	return setup;
}

}
