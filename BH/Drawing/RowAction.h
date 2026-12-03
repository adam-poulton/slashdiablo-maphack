#pragma once
#include "Atoms/Icons/Icons.h"
#include "Tokens/Tokens.h"

namespace Drawing {
	// The mark at the end of a list's selected row that does one thing to it, such
	// as a cross to take it out: the same size and in the same place in every list
	// that has one.
	namespace RowAction {
		const unsigned int Size = 7;
		const unsigned int Padding = Tokens::Space::S;

		// What it takes of the end of a row. All of that, the whole height of the
		// row, answers the mouse, so that it is easier to hit than the mark is large.
		const unsigned int Width = Size + 2 * Padding;

		inline void Draw(Icons::Kind icon, unsigned int rowRight, unsigned int rowY,
				unsigned int rowHeight, bool lit) {
			Icons::Draw(icon, rowRight - Padding - Size, rowY + (rowHeight - Size) / 2, Size,
				lit ? Tokens::Fill::Lit : Tokens::Fill::Mark);
		}
	}
}
