#include "Paragraphhook.h"
#include "../Atoms/Texthook/Texthook.h"

using namespace Drawing;

#define PARAGRAPH_FONT		Tokens::Type::Body

Paragraphhook::Paragraphhook(HookGroup* group, unsigned int x, unsigned int y,
		const std::string& text, TextColor color) :
	Hook(group, x, y), text(text), color(color), width(0), firstShown(0), mostShown(~(size_t)0) {}

// On spaces, and through a word that is wider than a line by itself, as the
// tokens of a filter's line run together can be.
std::vector<std::string> Paragraphhook::Break(const std::string& text, unsigned int width) {
	std::vector<std::string> broken;
	if (text.empty() || width == 0)
		return broken;
	for (std::string line : Texthook::Wrap(text, width, PARAGRAPH_FONT)) {
		while (line.length() > 1 &&
				(unsigned int)Texthook::GetTextSize(line, PARAGRAPH_FONT).x > width) {
			size_t fits = 1, over = line.length();
			while (over - fits > 1) {
				const size_t middle = (fits + over) / 2;
				if ((unsigned int)Texthook::GetTextSize(line.substr(0, middle), PARAGRAPH_FONT).x > width)
					over = middle;
				else
					fits = middle;
			}
			broken.push_back(line.substr(0, fits));
			line.erase(0, fits);
		}
		broken.push_back(line);
	}
	return broken;
}

unsigned int Paragraphhook::HeightOf(size_t lines) {
	const unsigned int one = (unsigned int)Texthook::GetTextSize(std::string(), PARAGRAPH_FONT).y;
	return lines == 0 ? one : ((unsigned int)lines - 1) * PARAGRAPH_LINE_HEIGHT + one;
}

void Paragraphhook::SetText(const std::string& newText) {
	Lock();
	if (newText != text) {
		text = newText;
		lines = Break(text, width);
	}
	Unlock();
}

unsigned int Paragraphhook::GetHeightFor(unsigned int wide) {
	Lock();
	const unsigned int height = HeightOf(wide == width ? lines.size() : Break(text, wide).size());
	Unlock();
	return height;
}

void Paragraphhook::Resize(unsigned int newWidth, unsigned int height) {
	Lock();
	if (newWidth != width) {
		width = newWidth;
		lines = Break(text, width);
	}
	Unlock();
}

void Paragraphhook::OnDraw() {
	if (!IsActive())
		return;
	Lock();
	for (size_t i = firstShown; i < lines.size() && i - firstShown < mostShown; i++)
		Texthook::Draw(GetX(), GetY() + (unsigned int)i * PARAGRAPH_LINE_HEIGHT, None, PARAGRAPH_FONT,
			color, "%s", lines[i].c_str());
	Unlock();
}
