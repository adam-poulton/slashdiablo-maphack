#pragma once
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>
#include "../../Drawing/Atoms/Texthook/Texthook.h"
#include "../../Drawing/Layout/Flexhook.h"
#include "../../Drawing/Molecules/Checkhook/Checkhook.h"
#include "../../Drawing/Molecules/Combohook/Combohook.h"
#include "../../Drawing/Molecules/Inputhook/Inputhook.h"

// The controls a Forge editor is put together from, made the one way: a label in
// the labels' colour, a line of text that is clicked, a box, a tick, a dropdown
// as wide as its widest option. Each starts put away, for whoever lays the
// editor out to bring forward.
namespace ForgeControls {
	// Kept between a dropdown's longest option and its arrow, and how many
	// options it shows before it scrolls.
	const unsigned int ArrowRoom = 6;
	const unsigned int ComboRows = 9;

	inline Drawing::Texthook* FieldLabel(Drawing::HookGroup* group, const char* text) {
		Drawing::Texthook* label = new Drawing::Texthook(group, 0, 0, text);
		label->SetColor(Drawing::Tokens::Text::Label);
		label->SetActive(false);
		return label;
	}

	inline Drawing::Texthook* Link(Drawing::HookGroup* group, const char* text,
			std::function<void()> clicked) {
		Drawing::Texthook* link = new Drawing::Texthook(group, 0, 0, text);
		link->SetColor(Drawing::Tokens::Text::Action);
		link->SetHoverColor(Drawing::Tokens::Text::ActionHover);
		link->SetOnClick(clicked);
		link->SetActive(false);
		return link;
	}

	inline Drawing::Inputhook* Box(Drawing::HookGroup* group, unsigned int width,
			const char* placeholder) {
		Drawing::Inputhook* box = new Drawing::Inputhook(group, 0, 0, width, "");
		box->SetCompact(true);
		box->SetPlaceholder(placeholder);
		// Grey is what a box's hint is drawn in, so what is in the box is drawn
		// brighter than that whether or not it is being typed in.
		box->SetColor(Drawing::Tokens::Text::Value);
		box->SetActive(false);
		return box;
	}

	inline Drawing::Checkhook* Check(Drawing::HookGroup* group, bool* value, const char* text) {
		Drawing::Checkhook* check = new Drawing::Checkhook(group, 0, 0, value, text);
		check->SetTextColor(Drawing::Tokens::Text::Action);
		check->SetHoverColor(Drawing::Tokens::Text::ActionHover);
		check->SetActive(false);
		return check;
	}

	inline unsigned int ComboWidth(const std::vector<std::string>& options) {
		unsigned int widest = 0;
		for (const std::string& option : options)
			widest = (std::max)(widest,
				(unsigned int)Drawing::Texthook::GetTextSize(option, Drawing::Tokens::Type::Body).x);
		return 2 * COMBO_PADDING_X + widest + ArrowRoom +
			(unsigned int)Drawing::Texthook::GetTextSize("v", Drawing::Tokens::Type::Body).x;
	}

	inline Drawing::Combohook* Combo(Drawing::HookGroup* group, unsigned int width,
			unsigned int* index, const std::vector<std::string>& options) {
		Drawing::Combohook* combo = new Drawing::Combohook(group, 0, 0, width, index, options);
		combo->SetMaxVisible(ComboRows);
		combo->SetActive(false);
		return combo;
	}

	inline void FillBox(Drawing::Inputhook* box, const std::string& text) {
		box->SetText("%s", text.c_str());
		box->SetTextPos(0);
	}

	// A line cut to a width, as Texthook::Fit() cuts it, without leaving half of
	// one of the game's colour codes at the cut.
	inline std::string FitColoured(const std::string& text, unsigned int width) {
		std::string cut = Drawing::Texthook::Fit(text, width, Drawing::Tokens::Type::Body);
		const size_t dots = sizeof(TEXT_ELLIPSIS) - 1;
		if (cut == text || cut.length() < dots)
			return cut;
		std::string kept = cut.substr(0, cut.length() - dots);
		if (kept.length() >= 2 && kept.compare(kept.length() - 2, 2, "\377c") == 0)
			kept.erase(kept.length() - 2);
		else if (!kept.empty() && kept.back() == '\377')
			kept.erase(kept.length() - 1);
		return kept + TEXT_ELLIPSIS;
	}

	// Puts text in a box that is not being typed in, where it holds other text.
	inline void ShowText(Drawing::Inputhook* box, const std::string& text) {
		if (box->IsFocused() || box->GetText() == text)
			return;
		FillBox(box, text);
	}

	// A whole number as typed: digits, and no more of them than it is allowed.
	// Whatever else was typed is taken back out of the box. An empty box is the
	// number given for none.
	inline int ReadNumber(Drawing::Inputhook* box, unsigned int digits, int none) {
		std::string text = box->GetText(), kept;
		for (char c : text)
			if (std::isdigit((unsigned char)c) && kept.size() < digits)
				kept += c;
		if (kept != text)
			box->SetText("%s", kept.c_str());
		return kept.empty() ? none : std::atoi(kept.c_str());
	}

	inline void WriteNumber(Drawing::Inputhook* box, int value, int none) {
		if (value == none)
			box->Clear();
		else
			box->SetText("%d", value);
	}

	// The width a box for a number of so many digits is made, wide enough for
	// its hint as well.
	inline unsigned int NumberWidth(unsigned int digits, const char* hint) {
		return 2 * INPUT_PADDING_X + 4 + (std::max)(
			(unsigned int)Drawing::Texthook::GetTextSize(std::string(digits, '9'),
				Drawing::Tokens::Type::Body).x,
			(unsigned int)Drawing::Texthook::GetTextSize(hint, Drawing::Tokens::Type::Body).x);
	}
}
