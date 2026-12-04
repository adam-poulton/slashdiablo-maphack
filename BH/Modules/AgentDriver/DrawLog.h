#pragma once
#include <string>
#include <vector>

#include "nlohmann/json.hpp"

namespace Agent {

// One thing BH drew, in window pixels: text, boxes, frames, icons and windows as
// a rectangle (top-left corner and size), lines as their two ends. An icon and a
// window are logged as well as the boxes and text they are drawn with, so that
// a scenario can find a button that has no text, or a window by its title.
struct DrawRecord {
	std::string kind;	// "text", "box", "frame", "line", "icon", "image" or "window"
	int x = 0;
	int y = 0;
	int width = 0;
	int height = 0;
	int x2 = 0;
	int y2 = 0;
	unsigned int color = 0;
	int font = -1;		// text only
	int trans = -1;		// boxes only: the BoxTrans they were drawn with
	int alpha = -1;		// lines only, and only a see-through one: D2GFX_DrawLine's alpha
	std::wstring text;
	std::string name;	// an icon's kind, an image's file, or a window's title
};

nlohmann::json ToJson(const DrawRecord& record);

// What BH draws in one frame, recorded only while asked for, from the four
// game calls everything BH draws goes through (see D2Ptrs.h). Everything is
// drawn on the game's thread, so the log is too, and the rest of the time it
// costs a test of one flag.
namespace DrawLog {
	bool Recording();
	void Begin();
	std::vector<DrawRecord> End();

	// As D2WIN_DrawText is called: from the baseline.
	void Text(int x, int baseline, int width, int font, unsigned int color, const std::wstring& text);
	// As D2GFX_DrawRectangle and D2GFX_DrawLine are called: by two corners.
	void Box(int x1, int y1, int x2, int y2, unsigned int color, int trans);
	void Line(int x1, int y1, int x2, int y2, unsigned int color, unsigned int alpha);
	// As D2CLIENT_DrawRectFrame is called, recorded as the box its art covers
	// (see FrameArt.h). A frame has no colour of its own.
	void Frame(int left, int top, int right, int bottom);
	// As Drawing::Icons::Draw is called: a mark, by its name, in its square.
	void Icon(const char* name, int x, int y, int side, unsigned int color);
	// An item's picture, by the name of its file, over what is shown of it. A
	// picture has no colour of its own.
	void Image(const std::string& name, int x, int y, int width, int height);
	// An open window, by its title, over the whole of it. A window has no
	// colour of its own.
	void Window(int x, int y, int width, int height, const std::string& title);
}

}
