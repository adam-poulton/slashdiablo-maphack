#include "../../Atoms/Icons/Icons.h"
#include "../../Atoms/Boxhook/Boxhook.h"
#include "Checkhook.h"
#include "../../../Common.h"
#include "../../../D2Ptrs.h"
#include "../../Atoms/Framehook/Framehook.h"

using namespace Drawing;

// Between the box's top left edges and the tick drawn in it. The tick is 6
// wide and 5 tall, so it is centred across the 12 pixel box and a pixel nearer
// the top edge than the bottom.
#define CHECK_MARK_INSET	3
#define CHECK_MARK_SIZE		6

/* DrawBox()
 *	The box and the mark in it, at the given corner.
 */
// Empty, the box is its edge. Ticked, it is filled in the accent with the tick
// drawn out of it, so that which boxes are ticked reads down a panel at a
// glance. Under the mouse both are a step brighter.
void Checkhook::DrawBox(unsigned int x, unsigned int y, bool checked, bool enabled,
		bool lit) {
	if (!checked) {
		Boxhook::Draw(x, y, CHECK_BOX_SIZE, CHECK_BOX_SIZE, Tokens::Fill::Base, BTNormal);
		Framehook::DrawEdge(x, y, CHECK_BOX_SIZE, CHECK_BOX_SIZE,
			!enabled ? Tokens::Fill::Rule : (lit ? Tokens::Fill::Mark : Tokens::Fill::Edge));
		return;
	}
	Boxhook::Draw(x, y, CHECK_BOX_SIZE, CHECK_BOX_SIZE,
		!enabled ? Tokens::Fill::Band : (lit ? Tokens::Fill::AccentLit : Tokens::Fill::Accent), BTNormal);
	Icons::Draw(Icons::Check, x + CHECK_MARK_INSET, y + CHECK_MARK_INSET,
		CHECK_MARK_SIZE, enabled ? Tokens::Fill::Base : Tokens::Fill::Mark);
}

/* Basic Hook Initializer
 *		Used for drawing a checkbox on screen.
 */
Checkhook::Checkhook(HookVisibility visibility, unsigned int x, unsigned int y, bool* checked, std::string formatString, ...) :
Hook(visibility, x, y) {
	//Correctly format the string from the given arguments.
	SetTextColor(Tokens::Text::Body);
	state = checked;
	SetHoverColor(Disabled);
	SetDisabledColor(Tokens::Text::Disabled);
	char buffer[4096];
	va_list arg;
	va_start(arg, formatString);
	vsprintf_s(buffer, 4096, formatString.c_str(), arg);
	va_end(arg);
	text = buffer;
}

/* Group Hook Initializer
 *		Used in conjuction with other basic hooks to create an advanced hook.
 */
Checkhook::Checkhook(HookGroup* group, unsigned int x, unsigned int y, bool* checked, std::string formatString, ...) :
Hook(group, x, y) {
	//Correctly format the string from the given arguments.
	SetTextColor(Tokens::Text::Action);
	state = checked;
	SetHoverColor(Tokens::Text::ActionHover);
	SetDisabledColor(Tokens::Text::Disabled);
	char buffer[4096];
	va_list arg;
	va_start(arg, formatString);
	vsprintf_s(buffer, 4096, formatString.c_str(), arg);
	va_end(arg);
	text = buffer;
}

/* GetColor()
 *	Returns what color the text will be drawn.
 */
TextColor Checkhook::GetTextColor() {
	return color;
}

/* SetColor()
 *	Sets what color the text will be drawn in.
 */
void Checkhook::SetTextColor(TextColor newColor) {
	Lock();
	color = newColor;
	Unlock();
}

/* GetHoverColor()
 *	Return what color the text will be when hovered.
 */
TextColor Checkhook::GetHoverColor() {
	return hoverColor;
}

/* SetHoverColor()
 *	Sets what color to draw when hovered.
 */
void Checkhook::SetHoverColor(TextColor newHoverColor) {
	Lock();
	hoverColor = newHoverColor;
	Unlock();
}

/* GetDisabledColor()
 *	Returns the color drawn while switched off.
 */
TextColor Checkhook::GetDisabledColor() {
	return disabledColor;
}

/* SetDisabledColor()
 *	Sets the color to draw while switched off.
 */
void Checkhook::SetDisabledColor(TextColor newColor) {
	Lock();
	disabledColor = newColor;
	Unlock();
}

/* GetCheck()
 *	Returns what text will be drawn.
 */
std::string Checkhook::GetText() {
	return text;
}

/* SetCheck(string formaString, ...)
 *	Sets a new formatted string as the text
 */
void Checkhook::SetText(std::string formatString, ...) {
	char buffer[4096];
	va_list arg;
	va_start(arg, formatString);
	vsprintf_s(buffer, 4096, formatString.c_str(), arg);
	va_end(arg);
	text = buffer;
}

/* GetXSize()
 *	The box and its label together, which is what the hook draws and so what
 *	it should answer for when it is clicked or measured.
 */
unsigned int Checkhook::GetXSize() {
	if (text.length() == 0)
		return CHECK_BOX_SIZE;

	DWORD width, fileNo;
	wchar_t* wString = AnsiToUnicode(text.c_str());
	DWORD oldFont = D2WIN_SetTextSize(0);
	D2WIN_GetTextWidthFileNo(wString, &width, &fileNo);
	D2WIN_SetTextSize(oldFont);
	delete[] wString;
	// Exactly the box, the gap and the label, which is what is drawn.
	return width + CHECK_BOX_SIZE + CHECK_LABEL_GAP;
}

/* GetXSize()
 *	Returns how tall the text is.
 */
unsigned int Checkhook::GetYSize() {
	return CHECK_BOX_SIZE;
}

unsigned int Checkhook::GetTextInset() {
	return CHECK_LABEL_TOP;
}

/* IsChecked()
 *	Returns if the check is checked
 */
bool Checkhook::IsChecked() {
	return *state;
}

/* SetState()
 *	Sets the state of the check box.
 */
void Checkhook::SetState(bool checked) {
	Lock();
	*state = checked;
	Unlock();
}

/* Draw()
 *	Draws the text, must be called inside a Draw Patch
 */
void Checkhook::OnDraw() {
	if (!IsActive())
		return;

	Lock();

	const bool enabled = IsEnabled();
	const bool hovered = enabled && GetHoverColor() != Disabled && IsHovered();
	unsigned int drawColor = !enabled ? disabledColor : (hovered ? hoverColor : color);

	DrawBox(GetX(), GetY(), IsChecked(), enabled, hovered);

	Texthook::Draw(GetX() + CHECK_BOX_SIZE + CHECK_LABEL_GAP,
		GetY() + CHECK_LABEL_TOP, false, Tokens::Type::Body, (TextColor)drawColor, "%s", text.c_str());
	Unlock();
}

/* OnLeftClick(bool up, unsigned int x, unsigned int y)
 *	Check if the text hook has been clicked on.
 */
bool Checkhook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (InRange(x,y)) {
		Lock();
		if (up)
			SetState(!IsChecked());
		if (up)
			Clicked();
		Unlock();
		return true;
	}
	return false;
}

/* OnRightClick(bool up, unsigned int x, unsigned int y)
 *	Check if the text hook has been clicked on.
 */
bool Checkhook::OnRightClick(bool up, unsigned int x, unsigned int y) {
	if (!HasOnRightClick() || !InRange(x, y))
		return false;
	if (up)
		RightClicked();
	return true;
}