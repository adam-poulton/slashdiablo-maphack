#include "Framehook.h"
#include "../../../Common.h"
#include "../../../D2Ptrs.h"

using namespace Drawing;

void Framehook::DrawEdge(unsigned int x, unsigned int y, unsigned int xSize,
		unsigned int ySize, int color, BoxTrans trans) {
	if (xSize == 0 || ySize == 0)
		return;
	D2GFX_DrawRectangle(x, y, x + xSize, y + 1, color, trans);
	if (ySize > 1)
		D2GFX_DrawRectangle(x, y + ySize - 1, x + xSize, y + ySize, color, trans);
	if (ySize <= 2)
		return;
	D2GFX_DrawRectangle(x, y + 1, x + 1, y + ySize - 1, color, trans);
	if (xSize > 1)
		D2GFX_DrawRectangle(x + xSize - 1, y + 1, x + xSize, y + ySize - 1, color, trans);
}

/* Basic Hook Initializer
 *		Used for just drawing basic framees on screen.
 */
Framehook::Framehook(HookVisibility visiblity, unsigned int x, unsigned int y, unsigned int xSize, unsigned int ySize) :
Hook(visiblity, x, y) {
	//Set the extra variables
	SetXSize(xSize);
	SetYSize(ySize);
	SetColor(0);
	SetTransparency(BTFull);
}

/* Group Hook Initializer
 *		Used in conjuction with other basic hooks to create an advanced hook.
 */
Framehook::Framehook(HookGroup* group, unsigned int x, unsigned int y, unsigned int xSize, unsigned int ySize) :
Hook(group, x, y) {
	//Set the extra variables
	SetXSize(xSize);
	SetYSize(ySize);
	SetColor(0);
	SetTransparency(BTFull);
}

/* GetColor()
 *	Returns the color of the framehook.
 */
unsigned int Framehook::GetColor() {
	return color;
}

/* SetColor(unsigned int color)
 *	Sets the color of the framehook.
 */
void Framehook::SetColor(unsigned int newColor) {
	if (newColor < 0 || newColor > 255)
		return;
	Lock();
	color = newColor;
	Unlock();
}

/* GetXSize()
 *	Returns the width of the frame hook.
 */
unsigned int Framehook::GetXSize() {
	return xSize;
}

/* SetXSize(unsigned int newX)
 *	Sets the new width of the framehook.
 */
void Framehook::SetXSize(unsigned int newX) {
	Lock();
	xSize = newX;
	Unlock();
}

/* GetYSize()
 *	Returns the height of the frame hook.
 */
unsigned int Framehook::GetYSize() {
	return ySize;
}

/* SetYSize(unsigned int ySize)
 *	Sets the height of the frame hook.
 */
void Framehook::SetYSize(unsigned int newY) {
	Lock();
	ySize = newY;
	Unlock();
}

/* GetTransparency()
 *	Returns the transparency of the frame hook.
 */
BoxTrans Framehook::GetTransparency() {
	return transparency;
}

/* SetTransparency(BoxTrans trans)
 *	Sets the transparency of the frame hook.
 */
void Framehook::SetTransparency(BoxTrans trans) {
	Lock();
	transparency = trans;
	Unlock();
}

/* OnDraw()
 *	Draws the rectangle
 */
void Framehook::OnDraw() {
	if (!IsActive())
		return;

	Lock();
	D2GFX_DrawRectangle(GetX(), GetY(), GetX() + GetXSize(), GetY() + GetYSize(), GetColor(), GetTransparency());
	Framehook::DrawEdge(GetX(), GetY(), GetXSize(), GetYSize());
	Unlock();
}

/* OnLeftClick(bool up, unsigned int x, unsigned int y)
 *	Check if the Frame hook has been clicked on.
 */
bool Framehook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (!HasOnClick() || !InRange(x, y))
		return false;
	if (up)
		Clicked();
	return true;
}

/* OnRightClick(bool up, unsigned int x, unsigned int y)
 *	Check if the Frame hook has been clicked on.
 */
bool Framehook::OnRightClick(bool up, unsigned int x, unsigned int y) {
	if (!HasOnRightClick() || !InRange(x, y))
		return false;
	if (up)
		RightClicked();
	return true;
}

bool Framehook::Draw(unsigned int x, unsigned int y, unsigned int xSize, unsigned int ySize, unsigned int color, BoxTrans trans) {
	D2GFX_DrawRectangle(x, y, x + xSize, y + ySize, color, trans);
	Framehook::DrawEdge(x, y, xSize, ySize);
	return true;
}