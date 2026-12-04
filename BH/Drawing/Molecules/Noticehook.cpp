#include "Noticehook.h"
#include "../Atoms/Boxhook/Boxhook.h"
#include "../Atoms/Icons/Icons.h"
#include "../Atoms/Texthook/Texthook.h"

using namespace Drawing;

#define NOTICE_FONT		Tokens::Type::Body

Progresshook::Progresshook(HookGroup* group, unsigned int x, unsigned int y, unsigned int length) :
	Hook(group, x, y), part(0), whole(1), length(length) {}

void Progresshook::SetProgress(unsigned int done, unsigned int outOf) {
	Lock();
	whole = outOf > 0 ? outOf : 1;
	part = done < whole ? done : whole;
	Unlock();
}

void Progresshook::OnDraw() {
	if (!IsActive())
		return;
	Lock();
	Boxhook::Draw(GetX(), GetY(), length, PROGRESS_HEIGHT, Tokens::Fill::Well, BTNormal);
	const unsigned int filled = (unsigned int)(((unsigned long long)length * part) / whole);
	if (filled > 0)
		Boxhook::Draw(GetX(), GetY(), filled, PROGRESS_HEIGHT,
			part == whole ? Tokens::Fill::Success : Tokens::Fill::Accent, BTNormal);
	Unlock();
}

Bannerhook::Bannerhook(HookGroup* group, unsigned int x, unsigned int y, std::string text,
		Tone tone) : Hook(group, x, y), text(text), tone(tone), width(0) {}

unsigned int Bannerhook::TextInset() {
	return BANNER_MARK + BANNER_PADDING + (tone == Warning ? BANNER_ICON + BANNER_PADDING : 0);
}

std::vector<std::string> Bannerhook::Lines(unsigned int across) {
	const unsigned int taken = TextInset() + BANNER_PADDING;
	if (text.empty() || across <= taken)
		return std::vector<std::string>();
	return Texthook::Wrap(text, across - taken, NOTICE_FONT);
}

unsigned int Bannerhook::GetYSize() {
	return GetHeightFor(width);
}

unsigned int Bannerhook::GetHeightFor(unsigned int across) {
	const unsigned int lines = (unsigned int)Lines(across).size();
	return lines == 0 ? 0 : lines * BANNER_LINE_HEIGHT + 2 * BANNER_PADDING;
}

void Bannerhook::OnDraw() {
	if (!IsActive())
		return;
	Lock();
	const std::vector<std::string> lines = Lines(width);
	if (!lines.empty()) {
		const unsigned int height = (unsigned int)lines.size() * BANNER_LINE_HEIGHT + 2 * BANNER_PADDING;
		Boxhook::Draw(GetX(), GetY(), width, height,
			tone == Danger ? Tokens::Fill::DangerDeep : Tokens::Fill::Raised, BTNormal);
		const int mark = tone == Danger ? Tokens::Fill::Danger :
			tone == Warning ? Tokens::Fill::Warning :
			tone == Success ? Tokens::Fill::Success : Tokens::Fill::Accent;
		Boxhook::Draw(GetX(), GetY(), BANNER_MARK, height, mark, BTNormal);
		unsigned int y = GetY() + BANNER_PADDING;
		if (tone == Warning)
			Icons::Draw(Icons::Warning, GetX() + BANNER_MARK + BANNER_PADDING, y, BANNER_ICON, mark);
		for (const std::string& line : lines) {
			Texthook::Draw(GetX() + TextInset(), y + BANNER_TEXT_DROP, None, NOTICE_FONT,
				Tokens::Text::Body, "%s", line.c_str());
			y += BANNER_LINE_HEIGHT;
		}
	}
	Unlock();
}

Emptyhook::Emptyhook(HookGroup* group, unsigned int x, unsigned int y, std::string text) :
	Hook(group, x, y), text(text), width(0), height(0) {}

void Emptyhook::OnDraw() {
	if (!IsActive() || text.empty() || width == 0)
		return;
	Lock();
	// Each line about as long as the others, since a stray last word shows in
	// text set in the middle of an empty panel.
	const std::vector<std::string> lines = Texthook::WrapBalanced(text, width, NOTICE_FONT);
	const unsigned int tall = (unsigned int)lines.size() * BANNER_LINE_HEIGHT;
	unsigned int y = GetY() + (height > tall ? (height - tall) / 2 : 0);
	for (const std::string& line : lines) {
		const unsigned int wide = (unsigned int)Texthook::GetTextSize(line, NOTICE_FONT).x;
		Texthook::Draw(GetX() + (width > wide ? (width - wide) / 2 : 0), y, None, NOTICE_FONT,
			Tokens::Text::Muted, "%s", line.c_str());
		y += BANNER_LINE_HEIGHT;
	}
	Unlock();
}
