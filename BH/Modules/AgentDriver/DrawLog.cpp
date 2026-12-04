#include "DrawLog.h"

#include "../../StringUtil.h"
#include "../../Drawing/Atoms/Framehook/FrameArt.h"
#include "../../Drawing/Atoms/Texthook/TextMetrics.h"

namespace Agent {

namespace {

bool recording = false;
std::vector<DrawRecord> records;

}  // namespace

nlohmann::json ToJson(const DrawRecord& record) {
	nlohmann::json json = {{"kind", record.kind}};
	if (record.kind != "frame" && record.kind != "window" && record.kind != "image")
		json["color"] = record.color;
	if (record.kind == "line") {
		json["from"] = {record.x, record.y};
		json["to"] = {record.x2, record.y2};
	} else {
		json["rect"] = {record.x, record.y, record.width, record.height};
	}
	if (record.font >= 0)
		json["font"] = record.font;
	if (record.trans >= 0)
		json["trans"] = record.trans;
	if (record.alpha >= 0)
		json["alpha"] = record.alpha;
	if (record.kind == "text")
		json["text"] = ToUtf8(record.text);
	if (record.kind == "icon" || record.kind == "window" || record.kind == "image")
		json[record.kind] = record.name;
	return json;
}

namespace DrawLog {

bool Recording() {
	return recording;
}

void Begin() {
	records.clear();
	recording = true;
}

std::vector<DrawRecord> End() {
	recording = false;
	std::vector<DrawRecord> taken;
	taken.swap(records);
	return taken;
}

void Text(int x, int baseline, int width, int font, unsigned int color, const std::wstring& text) {
	if (!recording)
		return;
	DrawRecord record;
	record.kind = "text";
	record.height = (int)Drawing::BaselineOffset((unsigned int)font);
	record.x = x;
	record.y = baseline - record.height;
	record.width = width;
	record.font = font;
	record.color = color;
	record.text = text;
	records.push_back(std::move(record));
}

void Box(int x1, int y1, int x2, int y2, unsigned int color, int trans) {
	if (!recording)
		return;
	DrawRecord record;
	record.kind = "box";
	record.x = x1;
	record.y = y1;
	record.width = x2 - x1;
	record.height = y2 - y1;
	record.color = color;
	record.trans = trans;
	records.push_back(std::move(record));
}

// The renderer reads the alpha's low byte, and draws 0xFF opaque. An opaque line
// is recorded without one, as every line was before lines could be see-through.
void Line(int x1, int y1, int x2, int y2, unsigned int color, unsigned int alpha) {
	if (!recording)
		return;
	DrawRecord record;
	record.kind = "line";
	record.x = x1;
	record.y = y1;
	record.x2 = x2;
	record.y2 = y2;
	record.color = color;
	if ((alpha & 0xFF) != 0xFF)
		record.alpha = (int)(alpha & 0xFF);
	records.push_back(std::move(record));
}

void Frame(int left, int top, int right, int bottom) {
	if (!recording)
		return;
	DrawRecord record;
	record.kind = "frame";
	Drawing::FrameBox box = Drawing::FrameBoxOf({left, top, right, bottom});
	record.x = box.x;
	record.y = box.y;
	record.width = box.width;
	record.height = box.height;
	records.push_back(std::move(record));
}

void Icon(const char* name, int x, int y, int side, unsigned int color) {
	if (!recording)
		return;
	DrawRecord record;
	record.kind = "icon";
	record.x = x;
	record.y = y;
	record.width = side;
	record.height = side;
	record.color = color;
	record.name = name;
	records.push_back(std::move(record));
}

void Image(const std::string& name, int x, int y, int width, int height) {
	if (!recording)
		return;
	DrawRecord record;
	record.kind = "image";
	record.x = x;
	record.y = y;
	record.width = width;
	record.height = height;
	record.name = name;
	records.push_back(std::move(record));
}

void Window(int x, int y, int width, int height, const std::string& title) {
	if (!recording)
		return;
	DrawRecord record;
	record.kind = "window";
	record.x = x;
	record.y = y;
	record.width = width;
	record.height = height;
	record.name = title;
	records.push_back(std::move(record));
}

}  // namespace DrawLog

}
