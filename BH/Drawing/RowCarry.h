#pragma once
#include <algorithm>
#include <cstdlib>
#include <string>
#include "Hook.h"
#include "Atoms/Boxhook/Boxhook.h"
#include "Atoms/Framehook/Framehook.h"
#include "Atoms/Icons/Icons.h"
#include "Atoms/Texthook/Texthook.h"
#include "Atoms/Texthook/TextMetrics.h"
#include "Tokens/Tokens.h"

namespace Drawing {
	// What a row that can be held and carried to another place looks and feels
	// like, shared by every list that has them: a handle ahead of it, which is
	// there to be seen rather than to be hit, and the row in the mouse's hand.
	namespace RowCarry {
		// The handle is kept off the near edge of a selected row.
		const unsigned int HandleInset = 2;
		const unsigned int HandleSize = 8;

		// How far the mouse moves with a row held before it is carried rather
		// than clicked, how far off a list's ends it can be and still be over it,
		// in rows, and how long a list being carried past its end takes over each
		// row it scrolls.
		const int Threshold = 4;
		const int Reach = 2;
		const unsigned long long ScrollMs = 80;

		inline bool HasMoved(int x, int y, int fromX, int fromY) {
			return std::abs(x - fromX) >= Threshold || std::abs(y - fromY) >= Threshold;
		}

		inline void DrawHandle(unsigned int x, unsigned int rowY, unsigned int rowHeight, int color) {
			Icons::Draw(Icons::Handle, x + HandleInset, rowY + (rowHeight - HandleSize) / 2,
				HandleSize, color);
		}

		// The handle and the name of the row being carried, with nameX from one to
		// the other, under the mouse where it was taken hold of. A row held by
		// something further along than its name is held by the end of it.
		inline void DrawRow(const std::string& name, unsigned int font, unsigned int nameX,
				unsigned int rowHeight, int grabX, int grabY) {
			const int pad = (int)Tokens::Space::XS, end = (int)Tokens::Space::S;
			const int width = (int)(nameX + Texthook::GetTextSize(name, font).x) + 2 * end;
			const int grab = (std::max)(0, (std::min)(grabX, width - end));
			const int x = (std::max)(0, (int)Hook::GetMouseX() - grab - pad);
			const int y = (std::max)(0, (int)Hook::GetMouseY() - grabY);
			Boxhook::Draw(x, y, width, rowHeight, Tokens::Fill::Band, BTNormal);
			Framehook::DrawEdge(x, y, width, rowHeight, Tokens::Fill::Mark);
			DrawHandle(x + pad, y, rowHeight, Tokens::Fill::Lit);
			Texthook::Draw(x + pad + nameX, y + TextInset(font, rowHeight), None, font,
				Tokens::Text::Selected, "%s", name.c_str());
		}
	}
}
