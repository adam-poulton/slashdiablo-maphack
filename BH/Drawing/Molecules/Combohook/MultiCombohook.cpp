#include "MultiCombohook.h"
#include <algorithm>
#include "../Checkhook/Checkhook.h"
#include "../../Atoms/Texthook/Texthook.h"

using namespace Drawing;

MultiCombohook::MultiCombohook(HookGroup* group, unsigned int x, unsigned int y, unsigned int xSize,
		std::vector<std::string> options, std::string placeholder) :
	Combohook(group, x, y, xSize, NULL, options),
	chosen(options.size(), false),
	placeholder(placeholder),
	cursor(-1) {}

void MultiCombohook::SetOptions(const std::vector<std::string>& newOptions) {
	Lock();
	Combohook::SetOptions(newOptions);
	chosen.assign(newOptions.size(), false);
	cursor = -1;
	Unlock();
}

std::vector<unsigned int> MultiCombohook::GetChosen() {
	std::vector<unsigned int> indices;
	Lock();
	for (unsigned int index = 0; index < chosen.size(); index++) {
		if (chosen[index])
			indices.push_back(index);
	}
	Unlock();
	return indices;
}

void MultiCombohook::SetChosen(const std::vector<unsigned int>& indices) {
	Lock();
	chosen.assign(chosen.size(), false);
	for (unsigned int index : indices) {
		if (index < chosen.size())
			chosen[index] = true;
	}
	Unlock();
}

void MultiCombohook::Toggle(unsigned int index) {
	Lock();
	if (index < chosen.size())
		chosen[index] = !chosen[index];
	Unlock();
}

bool MultiCombohook::Choose(unsigned int index) {
	Toggle(index);
	return false;
}

unsigned int MultiCombohook::OptionExtra() {
	return CHECK_BOX_SIZE + MULTI_COMBO_GAP;
}

unsigned int MultiCombohook::GetNaturalXSize() {
	// A row of the list has its box, which the closed one has not.
	const unsigned int named = Combohook::GetNaturalXSize() - OptionExtra();
	const unsigned int unset = (unsigned int)Texthook::GetTextSize(placeholder, GetFont()).x +
		2 * COMBO_PADDING_X + COMBO_ARROW_ROOM + COMBO_ARROW_SIZE;
	return (std::max)(named, unset);
}

std::string MultiCombohook::Summary(unsigned int room) {
	const std::vector<std::string> options = GetOptions();
	std::string named;
	unsigned int count = 0;
	for (unsigned int index = 0; index < chosen.size() && index < options.size(); index++) {
		if (!chosen[index])
			continue;
		named += (count++ > 0 ? ", " : "") + options[index];
	}
	if (count == 0)
		return placeholder;
	if (count == 1 || (unsigned int)Texthook::GetTextSize(named, GetFont()).x <= room)
		return named;
	return std::to_string(count) + " selected";
}

void MultiCombohook::DrawValue(unsigned int x, unsigned int y, unsigned int width,
		unsigned int room, bool enabled) {
	const std::string said = Summary(room);
	const bool unset = GetChosen().empty();
	Texthook::Draw(x + COMBO_PADDING_X, y + GetTextInset(), None, GetFont(),
		!enabled ? Tokens::Text::Disabled : (unset ? Tokens::Text::Muted : Tokens::Text::Value),
		"%s", Texthook::Fit(said, room, GetFont()).c_str());
}

void MultiCombohook::DrawOption(unsigned int index, unsigned int x, unsigned int y,
		unsigned int width, unsigned int room, TextColor color) {
	const unsigned int tall = GetRowHeight();
	Checkhook::DrawBox(x + COMBO_PADDING_X, y + (tall > CHECK_BOX_SIZE ? (tall - CHECK_BOX_SIZE) / 2 : 0),
		index < chosen.size() && chosen[index], true, false);
	Texthook::Draw(x + COMBO_PADDING_X + OptionExtra(), y + GetTextInset(), None, GetFont(), color,
		"%s", GetOptions().at(index).c_str());
}

bool MultiCombohook::OnFocusKey(bool up, BYTE key) {
	const int count = (int)GetOptionCount();
	if (key == VK_UP || key == VK_DOWN) {
		if (up || count == 0)
			return true;
		if (!IsOpen())
			Hook::OnFocusKey(false, VK_RETURN);
		cursor = cursor < 0 ? 0 : (std::min)((std::max)(cursor + (key == VK_UP ? -1 : 1), 0), count - 1);
		Reveal((unsigned int)cursor);
		return true;
	}
	if ((key == VK_RETURN || key == VK_SPACE) && IsOpen() && cursor >= 0) {
		if (!up)
			Toggle((unsigned int)cursor);
		return true;
	}
	return Hook::OnFocusKey(up, key);
}
