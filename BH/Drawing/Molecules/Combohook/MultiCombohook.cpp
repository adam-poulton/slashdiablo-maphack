#include "MultiCombohook.h"
#include <algorithm>
#include "../Checkhook/Checkhook.h"
#include "../../Atoms/Texthook/Texthook.h"
#include "../../ListTree.h"

using namespace Drawing;

// What the list says where a search finds none of its options.
#define MULTI_COMBO_NONE	"No matches"

unsigned int MultiComboContent::GetX() {
	return box->GetListX();
}

unsigned int MultiComboContent::GetY() {
	return box->GetListY();
}

unsigned int MultiComboContent::GetXSize() {
	return box->GetListWidth();
}

unsigned int MultiComboContent::GetYSize() {
	return box->GetListHeight();
}

bool MultiComboContent::IsActive() {
	return box->IsActive() && box->IsListOpen();
}

bool MultiComboContent::IsEnabled() {
	return box->IsEnabled();
}

HookVisibility MultiComboContent::GetVisibility() {
	return box->GetScreen();
}

HookGroup* MultiComboContent::GetWindow() {
	return box->GetGroup() ? box->GetGroup()->GetWindow() : NULL;
}

MultiCombohook::MultiCombohook(HookGroup* group, unsigned int x, unsigned int y, unsigned int xSize,
		std::vector<std::string> options, std::string placeholder) :
	Combohook(group, x, y, xSize, NULL, options),
	chosen(options.size(), false),
	placeholder(placeholder),
	cursor(-1),
	content(NULL),
	search(NULL),
	pressedSearch(false),
	wasMarked(false) {}

MultiCombohook::~MultiCombohook() {
	delete search;
	delete content;
}

void MultiCombohook::SetSearchable() {
	if (search)
		return;
	content = new MultiComboContent(this);
	search = new Inputhook(content, MULTI_COMBO_SEARCH_PAD, MULTI_COMBO_SEARCH_PAD, 0, "");
	search->SetPlaceholder("Search");
}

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

// What was searched for is left selected, so that typing starts the next search.
bool MultiCombohook::Choose(unsigned int index) {
	Toggle(index);
	if (search)
		search->SelectAll();
	return false;
}

bool MultiCombohook::IsMarked(unsigned int index) {
	return cursor >= 0 && cursor < (int)RowCount() && OptionOfRow(cursor) == index;
}

unsigned int MultiCombohook::HeaderHeight() {
	return search ? search->GetYSize() + 2 * MULTI_COMBO_SEARCH_PAD : 0;
}

void MultiCombohook::OnOpened() {
	cursor = -1;
	if (!search)
		return;
	order = GetChosen();
	for (unsigned int index = 0; index < chosen.size(); index++) {
		if (!chosen[index])
			order.push_back(index);
	}
	pressedSearch = false;
	wasMarked = IsFocusMarked();
	search->SetXSize(GetListWidth() - 2 * MULTI_COMBO_SEARCH_PAD);
	search->Clear();
	search->SetFocused(true);
	Find();
}

// The keyboard goes back to the box, unless it has already gone elsewhere.
void MultiCombohook::OnShut() {
	cursor = -1;
	if (search && search->IsFocused())
		Hook::SetFocus(this, wasMarked);
}

// With something typed, the keyboard is on the first option it finds.
void MultiCombohook::Find() {
	needle = ListTree::Needle(search->GetText());
	std::vector<unsigned int> found;
	for (unsigned int index : order) {
		if (index < GetOptionCount() && ListTree::Finds(OptionText(index), needle))
			found.push_back(index);
	}
	List(found);
	cursor = needle.empty() || found.empty() ? -1 : 0;
}

void MultiCombohook::StepCursor(int step) {
	const int count = (int)RowCount();
	if (count == 0)
		return;
	cursor = cursor < 0 ? 0 : (std::min)((std::max)(cursor + step, 0), count - 1);
	Reveal((unsigned int)cursor);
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
	std::string named;
	unsigned int count = 0;
	for (unsigned int index = 0; index < chosen.size() && index < GetOptionCount(); index++) {
		if (!chosen[index])
			continue;
		named += (count++ > 0 ? ", " : "") + OptionText(index);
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
		"%s", OptionText(index).c_str());
}

bool MultiCombohook::OnFocusKey(bool up, BYTE key) {
	if (key == VK_UP || key == VK_DOWN) {
		if (up || GetOptionCount() == 0)
			return true;
		if (!IsOpen())
			Hook::OnFocusKey(false, VK_RETURN);
		StepCursor(key == VK_UP ? -1 : 1);
		return true;
	}
	if ((key == VK_RETURN || key == VK_SPACE) && IsOpen() && cursor >= 0) {
		if (!up)
			Choose(OptionOfRow(cursor));
		return true;
	}
	return Hook::OnFocusKey(up, key);
}

bool MultiCombohook::OnKey(bool up, BYTE key, LPARAM lParam) {
	if (!search || !IsOpen())
		return false;
	switch (key) {
		// Moves on from the box itself, so the list shuts first.
		case VK_TAB:
			if (!up)
				DismissOverlay();
			return false;
		case VK_UP:
		case VK_DOWN:
			if (!up)
				StepCursor(key == VK_UP ? -1 : 1);
			return true;
		case VK_RETURN:
			if (!up && cursor >= 0)
				Choose(OptionOfRow(cursor));
			return true;
		default:
			break;
	}
	const bool typed = search->OnKey(up, key, lParam);
	if (ListTree::Needle(search->GetText()) != needle)
		Find();
	// An empty box has no use for these, and nor has anything behind the list.
	return typed || key == VK_LEFT || key == VK_RIGHT;
}

bool MultiCombohook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (search && IsOpen()) {
		if (!up)
			pressedSearch = search->InRange(x, y);
		if (pressedSearch) {
			search->OnLeftClick(up, x, y);
			if (up)
				pressedSearch = false;
			return true;
		}
	}
	return Combohook::OnLeftClick(up, x, y);
}

void MultiCombohook::DrawOverlay() {
	Combohook::DrawOverlay();
	if (!search || !IsOpen())
		return;
	search->OnDraw();
	if (RowCount() == 0)
		Texthook::Draw(GetListX() + COMBO_PADDING_X, GetListY() + HeaderHeight() + GetTextInset(), None,
			GetFont(), Tokens::Text::Muted, "%s", MULTI_COMBO_NONE);
}
