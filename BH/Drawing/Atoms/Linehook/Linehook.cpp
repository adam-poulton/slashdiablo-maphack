#include "Linehook.h"
#include "../../../Common.h"
#include "../../../D2Ptrs.h"

using namespace Drawing;

/* Basic Hook Initializer
 *		Used for just drawing basic lines of screen.
 */
Linehook::Linehook(HookVisibility visiblity, unsigned int x, unsigned int y, unsigned int x2, unsigned int y2) :
Hook(visiblity, x, y) {
	//Set the extra variables
	SetX2(x2);
	SetY2(y2);
	SetColor(0);
}

/* Group Hook Initializer
 *		Used in conjuction with other basic hooks to create an advanced hook.
 */
Linehook::Linehook(HookGroup* group, unsigned int x, unsigned int y, unsigned int x2, unsigned int y2) :
Hook(group, x, y) {
	//Set the extra variables
	SetX2(x2);
	SetY2(y2);
	SetColor(0);
}

/* GetColor()
 *	Returns the color of the linehook.
 */
unsigned int Linehook::GetColor() {
	return color;
}

/* SetColor(unsigned int color)
 *	Sets the color of the linehook.
 */
void Linehook::SetColor(unsigned int newColor) {
	if (newColor < 0 || newColor > 255)
		return;
	Lock();
	color = newColor;
	Unlock();
}

/* GetX2()
 *	Returns the X2 of the line hook.
 */
unsigned int Linehook::GetX2() {
	return x2;
}

/* SetX2(unsigned int newX)
 *	Sets the new X2 of the linehook.
 */
void Linehook::SetX2(unsigned int newX) {
	Lock();
	x2 = newX;
	Unlock();
}

/* GetY2()
 *	Returns the Y2 of the line hook.
 */
unsigned int Linehook::GetY2() {
	return y2;
}

/* SetY2(unsigned int y2)
 *	Sets the Y2 of the line hook.
 */
void Linehook::SetY2(unsigned int newY) {
	Lock();
	y2 = newY;
	Unlock();
}

/* Get(X/Y)Size()
 *	Used by click handlers, fuck clicking lines.
 */
unsigned int Linehook::GetXSize() { return 0; };
unsigned int Linehook::GetYSize() { return 0; };


/* OnDraw()
 *	Draws the line
 */
void Linehook::OnDraw() {
	if (!IsActive())
		return;

	Lock();
	D2GFX_DrawLine(GetX(), GetY(), GetX2(), GetY2(), GetColor(), -1);
	Unlock();
}

bool Linehook::Draw(unsigned int x, unsigned int y, unsigned int x2, unsigned int y2, unsigned int color,
		unsigned int opacity) {
	D2GFX_DrawLine(x, y, x2, y2, color, Opacity::LineAlpha(opacity));
	return true;
}

// Only the Glide renderer draws a line see-through; the others draw it opaque
// whatever its alpha (ADR 0018).
bool Linehook::DrawsAt(unsigned int opacity) {
	return opacity >= Opacity::Full || *p_D2GFX_VideoMode == VIDEO_MODE_GLIDE;
}

// Glide, as D2GL draws it, takes a line as a quad a pixel wide from corner to
// corner, so a row of width pixels is a line to the corner past its last. The
// other renderers step a line a pixel at a time with both ends in, so there a
// row that cannot be drawn see-through is drawn as a box, at the quarter nearest
// its opacity, and not as an opaque line a pixel longer.
void Linehook::DrawRows(int x, int y, unsigned int width, unsigned int height, unsigned int color,
		unsigned int opacity) {
	if (width == 0 || height == 0)
		return;
	if (opacity >= Opacity::Full || !DrawsAt(opacity)) {
		D2GFX_DrawRectangle(x, y, x + (int)width, y + (int)height, color,
			Opacity::BoxMode(opacity, BTNormal));
		return;
	}
	const DWORD alpha = Opacity::LineAlpha(opacity);
	for (int row = y; row < y + (int)height; row++)
		D2GFX_DrawLine(x, row, x + (int)width, row, color, alpha);
}