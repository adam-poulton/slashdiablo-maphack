#include "UnitMarks.h"
#include "../../Drawing.h"

namespace UnitMarks {
	// The line first, so the icon sits on the end of it. A marker that is only an
	// outline can be drawn at any opacity, and not just at the nearest quarter.
	void Draw(const MapIconStyle& style, int x, int y, int playerX, int playerY) {
		if (style.line)
			Drawing::Linehook::Draw(playerX, playerY, x, y, style.lineColor, style.lineOpacity);
		if (IsOutlineOnly(style))
			MapIcon::DrawOutline(style.Icon(), style.size, x, y, style.borderColor,
				style.borderOpacity);
		else
			MapIcon::Draw(style.Icon(), style.size, x, y, style.Look());
	}
}
