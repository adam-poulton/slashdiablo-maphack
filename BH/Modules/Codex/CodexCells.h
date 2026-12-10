#pragma once
#include <algorithm>
#include <string>
#include "../../Catalogue/Source.h"
#include "../../Drawing.h"
#include "../../ItemDescription.h"

// What the tables of the codex's panels say alike in a cell.
namespace CodexCells {

	// The level a character has to be to use what a source is: the higher of
	// what it asks for itself and what the base it is made on asks for.
	inline int RequiredLevel(const Catalogue::Source& source) {
		const ItemDescription::Base* base = source.baseCode.empty() ? NULL :
			ItemDescription::FindBase(source.baseCode);
		return (std::max)(source.requiredLevel, base ? base->requirements.level : 0);
	}

	// A figure, which its column sorts by its size, and nothing where there is
	// none to say: such a cell is read after every one that has a figure.
	inline Drawing::TableCell Figure(int value) {
		return value > 0 ? Drawing::TableCell(std::to_string(value)).Numbered(value) :
			Drawing::TableCell();
	}

	// A column of such figures under a heading, no wider than the heading.
	inline Drawing::TableColumn FigureColumn(const std::string& header) {
		return Drawing::TableColumn(header, 0, 0, Drawing::Tokens::Text::Value)
			.Aligned(Drawing::Right).Sorting();
	}

}
