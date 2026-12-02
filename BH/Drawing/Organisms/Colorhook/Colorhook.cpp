#include "../../../D2Ptrs.h"
#include "../../../Common.h"
#include "Colorhook.h"
#include "../../Atoms/Boxhook/Boxhook.h"
#include "../../Atoms/Framehook/Framehook.h"
#include "../../Atoms/Texthook/Texthook.h"
#include "../../Atoms/Texthook/TextMetrics.h"
#include "../../Molecules/Buttonhook/Buttonhook.h"
#include "../../Molecules/Checkhook/Checkhook.h"

using namespace Drawing;

// The swatch, and where the label starts after it: where a checkbox's starts, with
// the swatch centred where a checkbox's box is, so a colour stacked among
// checkboxes reads as one column with them.
//
// The swatch is drawn about a centre, and a shape is drawn at the size that
// keeps the widest of them, the X, within the checkbox's box.
#define COLOR_SWATCH_CENTRE_X		(CHECK_BOX_SIZE / 2)
#define COLOR_SWATCH_HALF_HEIGHT	4
#define COLOR_SWATCH_WIDTH			(CHECK_BOX_SIZE + CHECK_LABEL_GAP)
#define COLOR_SWATCH_ROW_ICON_SIZE	3

// A swatch that is a shape is drawn in the picker's bar at the size that fills
// its height.
#define COLOR_SWATCH_ICON_SIZE		4

// How far below the top of the line the swatch is centred. Font 0 stands its
// letters on a baseline above the bottom of its line, so what reads of the label
// is centred here, which is also where a checkbox's middle sits beside its label.
#define COLOR_SWATCH_CENTRE_Y		4

// The filled square's rim, in the grey every other control's edge is drawn in, so a
// dark colour still reads as a square against the panel.
#define COLOR_SWATCH_EDGE			Tokens::Fill::Edge

// A swatch whose colour is not in use: a square shown through, so the colour is
// still there to see but plainly not live, and a shape in the rim's grey, as a
// control that is switched off is drawn. Either way at the same strength whatever
// the colour's opacity, so a muted swatch never reads as a live one.
#define COLOR_SWATCH_MUTED			BTOneHalf

// No colour, wherever it is shown: a slash, in red, as a "no" is drawn the world
// over, from the bottom left corner to the top right.
#define COLOR_NONE_SLASH			Tokens::Fill::Danger

// The picker: a frame centred on the screen holding the palette as a grid, the
// colour as it would be chosen in a bar under it, its opacity where it has one,
// and the buttons that keep or drop the choice. Nothing is drawn beside the
// text, which a text scaling mod widens past what the game measures it as.
//
// Where no colour can be chosen it is a cell of its own at the start of the
// bar's row, as tall as the bar, and the bar is shortened to make room for it.
#define PICKER_WIDTH			180
#define PICKER_INSET			10
#define PICKER_GRID_TOP			20
#define PICKER_CELL				10
#define PICKER_COLUMNS			16
#define PICKER_ENTRIES			MapIcon::PaletteSize
#define PICKER_GRID_WIDTH		(PICKER_COLUMNS * PICKER_CELL)
#define PICKER_PREVIEW_TOP		186
#define PICKER_PREVIEW_HEIGHT	14
#define PICKER_NONE_SIZE		PICKER_PREVIEW_HEIGHT
#define PICKER_NONE_GAP			Tokens::Space::XS
#define PICKER_NONE_TEXT		"No color"
#define PICKER_FONT				Tokens::Type::Body

// Under the bar, the opacity, named on the left with its slider running to the
// grid's right edge; then the buttons, against that edge as a dialog's are, and
// the picker's inset below them.
#define PICKER_OPACITY_GAP		Tokens::Space::M
#define PICKER_OPACITY_LABEL	"Opacity"
#define PICKER_LABEL_GAP		Tokens::Space::M
#define PICKER_BUTTONS_GAP		Tokens::Space::L
#define PICKER_BUTTON_BETWEEN	Tokens::Space::S

// What the hovered entry and the one already chosen are outlined in.
#define PICKER_HOVER_EDGE		Tokens::Fill::Lit
#define PICKER_CHOSEN_EDGE		Tokens::Fill::Mark

static const char* const ButtonLabels[] = { "Cancel", "Done" };


static std::string OpacityReadout(unsigned int percent) {
	char text[16];
	sprintf_s(text, sizeof(text), "%u%%", percent);
	return std::string(text);
}

// A one pixel rim around the given extent, inside it. The sides stop short of the
// top and bottom rows, so a see-through rim is not drawn twice at its corners.
static void DrawEdges(int x, int y, int width, int height, unsigned int color,
		BoxTrans trans = BTNormal) {
	D2GFX_DrawRectangle(x, y, x + width, y + 1, color, trans);
	D2GFX_DrawRectangle(x, y + height - 1, x + width, y + height, color, trans);
	D2GFX_DrawRectangle(x, y + 1, x + 1, y + height - 1, color, trans);
	D2GFX_DrawRectangle(x + width - 1, y + 1, x + width, y + height - 1, color, trans);
}

// A pixel at a time, so a muted slash can be drawn see-through as the rim is.
static void DrawSlash(int x, int y, int side, BoxTrans trans) {
	for (int i = 0; i < side; i++)
		D2GFX_DrawRectangle(x + i, y + side - 1 - i, x + i + 1, y + side - i,
			COLOR_NONE_SLASH, trans);
}

// A box filled with a colour as it will be drawn. A box is drawn only at the
// rectangle's quarters, so a colour chosen finer than that is filled a row at a
// time with lines, which take any opacity. A line includes both its ends.
static void FillAt(int x, int y, int width, int height, unsigned int color,
		unsigned int opacity, Opacity::Steps steps) {
	if (steps == Opacity::Quarters || opacity >= Opacity::Full) {
		D2GFX_DrawRectangle(x, y, x + width, y + height, color,
			Opacity::BoxMode(opacity, BTNormal));
		return;
	}
	DWORD alpha = Opacity::LineAlpha(opacity);
	for (int row = y; row < y + height; row++)
		D2GFX_DrawLine(x, row, x + width - 1, row, color, alpha);
}

// The bar under the palette: filled with the colour, or the shape the colour is
// drawn as in it, or no colour said in words, which a slash across a bar this
// shape would not say as plainly.
static void DrawPreview(MapIcon::Icon swatch, int x, int y, int width, unsigned int color,
		unsigned int opacity, Opacity::Steps steps) {
	int height = PICKER_PREVIEW_HEIGHT;
	DrawEdges(x, y, width, height, COLOR_SWATCH_EDGE);
	if (color == MapIcon::NoColor)
		Texthook::Draw(x + width / 2, y + (height - BodyTextHeight) / 2, Center,
			PICKER_FONT, Tokens::Text::Muted, PICKER_NONE_TEXT);
	else if (swatch == MapIcon::Square)
		FillAt(x + 1, y + 1, width - 2, height - 2, color, opacity, steps);
	else
		MapIcon::DrawOutline(swatch, COLOR_SWATCH_ICON_SIZE, x + width / 2,
			y + height / 2, color, opacity);
}

// Outlines what the entry is chosen with: its cell of the palette, or the cell
// that stands for no colour.
static void DrawChoiceEdge(unsigned int entry, unsigned int color, bool allowNone,
		int left, int top) {
	if (entry == MapIcon::NoColor) {
		if (allowNone)
			DrawEdges(left + PICKER_INSET, top + PICKER_PREVIEW_TOP, PICKER_NONE_SIZE,
				PICKER_NONE_SIZE, color);
		return;
	}
	if (entry >= PICKER_ENTRIES)
		return;
	int x = left + PICKER_INSET + (int)(entry % PICKER_COLUMNS) * PICKER_CELL;
	int y = top + PICKER_GRID_TOP + (int)(entry / PICKER_COLUMNS) * PICKER_CELL;
	DrawEdges(x, y, PICKER_CELL, PICKER_CELL, color);
}

void Colorhook::Init(unsigned int* color, const char* formatted) {
	currentColor = color;
	currentOpacity = NULL;
	opacitySteps = Opacity::Smooth;
	draftColor = *color;
	draftOpacity = Opacity::Full;
	draggingOpacity = false;
	pressedButton = NoButton;
	placed = false;
	pickerLeft = pickerTop = 0;
	buttonLeft[0] = buttonLeft[1] = 0;
	buttonWidth[0] = buttonWidth[1] = 0;
	buttonTop = 0;
	textColor = Tokens::Text::Action;
	hoverColor = Tokens::Text::ActionHover;
	disabledColor = Tokens::Text::Disabled;
	swatch = MapIcon::Square;
	allowNone = false;
	text = formatted;
}

/* Basic Hook Initializer
 *		Used for just drawing basics.
 */
Colorhook::Colorhook(HookVisibility visibility, unsigned int x, unsigned int y, unsigned int* color, std::string formatString, ...) :
Hook(visibility, x, y) {
	char buffer[4096];
	va_list arg;
	va_start(arg, formatString);
	vsprintf_s(buffer, 4096, formatString.c_str(), arg);
	va_end(arg);
	Init(color, buffer);
}

/* Group Hook Initializer
 *		Used in conjuction with other basic hooks to create an advanced hook.
 */
Colorhook::Colorhook(HookGroup *group, unsigned int x, unsigned int y, unsigned int* color, std::string formatString, ...) :
Hook(group, x, y) {
	char buffer[4096];
	va_list arg;
	va_start(arg, formatString);
	vsprintf_s(buffer, 4096, formatString.c_str(), arg);
	va_end(arg);
	Init(color, buffer);
}

void Colorhook::SetText(std::string newText) {
	Lock();
	text = newText;
	Unlock();
}

void Colorhook::SetTextColor(TextColor newColor) {
	Lock();
	textColor = newColor;
	Unlock();
}

void Colorhook::SetHoverColor(TextColor newColor) {
	Lock();
	hoverColor = newColor;
	Unlock();
}

void Colorhook::SetDisabledColor(TextColor newColor) {
	Lock();
	disabledColor = newColor;
	Unlock();
}

void Colorhook::SetSwatch(MapIcon::Icon newSwatch) {
	Lock();
	swatch = newSwatch;
	Unlock();
}

void Colorhook::SetColor(unsigned int newColor) {
	if (newColor >= PICKER_ENTRIES && !(allowNone && newColor == MapIcon::NoColor))
		return;
	Lock();
	*currentColor = newColor;
	Unlock();
}

void Colorhook::SetOpacity(unsigned int* percent, Opacity::Steps steps) {
	Lock();
	currentOpacity = percent;
	opacitySteps = steps;
	Unlock();
}

unsigned int Colorhook::PickerHeight() {
	unsigned int bottom = PICKER_PREVIEW_TOP + PICKER_PREVIEW_HEIGHT;
	if (currentOpacity)
		bottom += PICKER_OPACITY_GAP + Sliderhook::HeightFor(PICKER_FONT);
	return bottom + PICKER_BUTTONS_GAP + Tokens::Size::ControlTall + PICKER_INSET;
}

void Colorhook::Place() {
	pickerLeft = ((int)Hook::GetScreenWidth() - PICKER_WIDTH) / 2;
	pickerTop = ((int)Hook::GetScreenHeight() - (int)PickerHeight()) / 2;
	const unsigned int right = pickerLeft + PICKER_INSET + PICKER_GRID_WIDTH;
	unsigned int y = pickerTop + PICKER_PREVIEW_TOP + PICKER_PREVIEW_HEIGHT;
	if (currentOpacity) {
		y += PICKER_OPACITY_GAP;
		const unsigned int label =
			(unsigned int)Texthook::GetTextSize(PICKER_OPACITY_LABEL, PICKER_FONT).x;
		const unsigned int readout = (unsigned int)Texthook::GetTextSize(
			OpacityReadout(Opacity::Full), PICKER_FONT).x;
		const unsigned int sliderLeft = pickerLeft + PICKER_INSET + label + PICKER_LABEL_GAP;
		opacityAt = SliderLayout(sliderLeft, y, right - sliderLeft,
			Sliderhook::HeightFor(PICKER_FONT), readout);
		y += opacityAt.height;
	}
	buttonTop = y + PICKER_BUTTONS_GAP;
	for (int button = CancelButton; button <= DoneButton; button++)
		buttonWidth[button] = (unsigned int)Texthook::GetTextSize(ButtonLabels[button],
			PICKER_FONT).x + 2 * Tokens::Size::PadButton;
	buttonLeft[DoneButton] = right - buttonWidth[DoneButton];
	buttonLeft[CancelButton] = buttonLeft[DoneButton] - PICKER_BUTTON_BETWEEN -
		buttonWidth[CancelButton];
	placed = true;
}

int Colorhook::PaletteAt(int x, int y) {
	if (!placed)
		return -1;
	const int noneLeft = pickerLeft + PICKER_INSET, noneTop = pickerTop + PICKER_PREVIEW_TOP;
	if (allowNone && x >= noneLeft && y >= noneTop &&
			x < noneLeft + PICKER_NONE_SIZE && y < noneTop + PICKER_NONE_SIZE)
		return (int)MapIcon::NoColor;
	int left = pickerLeft + PICKER_INSET;
	int top = pickerTop + PICKER_GRID_TOP;
	if (x < left || y < top)
		return -1;
	int column = (x - left) / PICKER_CELL;
	int row = (y - top) / PICKER_CELL;
	if (column >= PICKER_COLUMNS || row >= (int)(PICKER_ENTRIES / PICKER_COLUMNS))
		return -1;
	return row * PICKER_COLUMNS + column;
}

Colorhook::PickerButton Colorhook::ButtonAt(int x, int y) {
	if (!placed || y < (int)buttonTop || y >= (int)buttonTop + Tokens::Size::ControlTall)
		return NoButton;
	for (int button = CancelButton; button <= DoneButton; button++) {
		if (x >= (int)buttonLeft[button] && x < (int)(buttonLeft[button] + buttonWidth[button]))
			return (PickerButton)button;
	}
	return NoButton;
}

void Colorhook::Open() {
	Lock();
	draftColor = *currentColor;
	draftOpacity = currentOpacity ? Opacity::Snap(*currentOpacity, opacitySteps) :
		Opacity::Full;
	draggingOpacity = false;
	pressedButton = NoButton;
	placed = false;
	Unlock();
	Overlays::Open(this);
}

void Colorhook::Done() {
	Lock();
	*currentColor = draftColor;
	if (currentOpacity)
		*currentOpacity = draftOpacity;
	draggingOpacity = false;
	pressedButton = NoButton;
	Unlock();
	Overlays::Close(this);
}

void Colorhook::Cancel() {
	Lock();
	draggingOpacity = false;
	pressedButton = NoButton;
	Unlock();
	Overlays::Close(this);
}

// No colour has nothing to show through, so its opacity cannot be moved.
void Colorhook::StepOpacity(int steps) {
	Lock();
	if (currentOpacity && draftColor != MapIcon::NoColor) {
		SliderRange range = Opacity::Range(opacitySteps);
		int at = (int)range.IndexForValue(draftOpacity) + steps;
		if (at < 0)
			at = 0;
		if (at > (int)range.StepCount())
			at = (int)range.StepCount();
		draftOpacity = range.ValueForIndex((unsigned int)at);
	}
	Unlock();
}

/* A palette entry is the one under the release, wherever the pointer was last
 * seen before it, unless the press was on a button. A button acts only when it
 * is pressed and let go of, as a dialog's does, and a press on the opacity's
 * rail takes the thumb there and drags it until the button comes up.
 */
bool Colorhook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (Overlays::IsOpen(this)) {
		PickerButton acted = NoButton;
		Lock();
		if (!up) {
			pressedButton = ButtonAt((int)x, (int)y);
			if (pressedButton == NoButton && currentOpacity && placed &&
					draftColor != MapIcon::NoColor && opacityAt.Contains(x, y)) {
				draggingOpacity = true;
				draftOpacity = opacityAt.ValueAt(Opacity::Range(opacitySteps), x);
			}
		} else if (draggingOpacity) {
			draggingOpacity = false;
		} else {
			PickerButton released = ButtonAt((int)x, (int)y);
			if (released != NoButton && released == pressedButton) {
				acted = released;
			} else if (pressedButton == NoButton) {
				int entry = PaletteAt((int)x, (int)y);
				if (entry >= 0)
					draftColor = (unsigned int)entry;
			}
			pressedButton = NoButton;
		}
		Unlock();
		if (acted == DoneButton)
			Done();
		else if (acted == CancelButton)
			Cancel();
		return true;
	}
	if (InRange(x, y)) {
		if (up)
			Open();
		return true;
	}
	return false;
}

bool Colorhook::OnRightClick(bool up, unsigned int x, unsigned int y) {
	if (Overlays::IsOpen(this)) {
		Cancel();
		return true;
	}
	return false;
}

/* Enter keeps the choice on its press rather than its release: the keyboard
 * opens the picker on a press of Enter, whose release then lands here. The
 * arrows move the opacity a step.
 */
bool Colorhook::OnKey(bool up, BYTE key, LPARAM lParam) {
	if (!Overlays::IsOpen(this))
		return false;
	if (key == VK_RETURN) {
		if (!up)
			Done();
		return true;
	}
	if ((key == VK_LEFT || key == VK_RIGHT) && currentOpacity) {
		if (!up)
			StepOpacity(key == VK_LEFT ? -1 : 1);
		return true;
	}
	return false;
}

/* GetXSize()
 *	Returns how long the text is.
 */
unsigned int Colorhook::GetXSize() {
	DWORD width, fileNo;
	wchar_t* wString = AnsiToUnicode(GetText().c_str());
	DWORD oldFont = D2WIN_SetTextSize(0);
	D2WIN_GetTextWidthFileNo(wString, &width, &fileNo);
	D2WIN_SetTextSize(oldFont);
	delete[] wString;
	return width + COLOR_SWATCH_WIDTH;
}

/* GetYSize()
 *	Returns how tall the text is.
 */
unsigned int Colorhook::GetYSize() {
	return 10;
}

/* DrawSwatch()
 *	The colour as the given shape, centred on a point, as it will be drawn: a
 *	filled square at its opacity, with a rim, and a shape as the map draws it.
 *	No colour is the square's rim with a slash through it, whatever the shape.
 */
void Colorhook::DrawSwatch(MapIcon::Icon swatch, int x, int y, unsigned int color,
		unsigned int opacity, Opacity::Steps steps, bool muted) {
	bool none = (color == MapIcon::NoColor);
	if (swatch != MapIcon::Square && !none) {
		MapIcon::DrawOutline(swatch, COLOR_SWATCH_ROW_ICON_SIZE, x, y,
			muted ? COLOR_SWATCH_EDGE : color, muted ? Opacity::Full : opacity);
		return;
	}
	int half = COLOR_SWATCH_HALF_HEIGHT;
	int side = 2 * half + 1;
	BoxTrans trans = muted ? COLOR_SWATCH_MUTED : BTNormal;
	DrawEdges(x - half, y - half, side, side, COLOR_SWATCH_EDGE, trans);
	if (none)
		DrawSlash(x - half + 1, y - half + 1, side - 2, trans);
	else if (muted)
		D2GFX_DrawRectangle(x - half + 1, y - half + 1, x + half, y + half, color, trans);
	else
		FillAt(x - half + 1, y - half + 1, side - 2, side - 2, color, opacity, steps);
}

void Colorhook::DrawOverlay() {
	Lock();
	{
		Place();
		const int left = pickerLeft, top = pickerTop;
		const int mouseX = Hook::GetMouseX(), mouseY = Hook::GetMouseY();
		const SliderRange range = Opacity::Range(opacitySteps);
		// There is no mouse move event to hang a drag off, so the thumb catches up
		// with the cursor here, once per frame.
		if (draggingOpacity)
			draftOpacity = opacityAt.ValueAt(range, (unsigned int)mouseX);

		//Draw the shaded background
		Boxhook::Draw(0, 0, Hook::GetScreenWidth(), Hook::GetScreenHeight(), 0, BTOneHalf);
		Framehook::Draw(left, top, PICKER_WIDTH, PickerHeight(), Tokens::Fill::Raised, BTNormal);
		Texthook::Draw(left + PICKER_WIDTH / 2, top + 6, Center, PICKER_FONT,
			Tokens::Text::Title, "Choose color");
		for (unsigned int n = 0; n < PICKER_ENTRIES; n++) {
			int x = left + PICKER_INSET + (int)(n % PICKER_COLUMNS) * PICKER_CELL;
			int y = top + PICKER_GRID_TOP + (int)(n / PICKER_COLUMNS) * PICKER_CELL;
			D2GFX_DrawRectangle(x, y, x + PICKER_CELL, y + PICKER_CELL, n, BTNormal);
		}
		int previewLeft = left + PICKER_INSET;
		if (allowNone) {
			DrawSlash(previewLeft, top + PICKER_PREVIEW_TOP, PICKER_NONE_SIZE, BTNormal);
			previewLeft += PICKER_NONE_SIZE + PICKER_NONE_GAP;
		}
		int hovered = PaletteAt(mouseX, mouseY);
		DrawChoiceEdge(draftColor, PICKER_CHOSEN_EDGE, allowNone, left, top);
		if (hovered >= 0)
			DrawChoiceEdge((unsigned int)hovered, PICKER_HOVER_EDGE, allowNone, left, top);
		// What a click would choose, or what is chosen while the pointer is off
		// the palette, at the opacity it would be drawn at.
		DrawPreview(swatch, previewLeft, top + PICKER_PREVIEW_TOP,
			left + PICKER_INSET + PICKER_GRID_WIDTH - previewLeft,
			hovered >= 0 ? (unsigned int)hovered : draftColor,
			currentOpacity ? draftOpacity : Opacity::Full, opacitySteps);

		if (currentOpacity) {
			bool live = draftColor != MapIcon::NoColor;
			Texthook::Draw(left + PICKER_INSET, opacityAt.y + SLIDER_PADDING_TOP, None,
				PICKER_FONT, live ? Tokens::Text::Label : Tokens::Text::Disabled,
				PICKER_OPACITY_LABEL);
			Sliderhook::Paint(opacityAt, range, draftOpacity, OpacityReadout(draftOpacity),
				PICKER_FONT, live, draggingOpacity ||
					opacityAt.Contains((unsigned int)mouseX, (unsigned int)mouseY));
		}

		PickerButton over = ButtonAt(mouseX, mouseY);
		for (int button = CancelButton; button <= DoneButton; button++)
			Buttonhook::Paint(buttonLeft[button], buttonTop, buttonWidth[button],
				Tokens::Size::ControlTall, ButtonLabels[button],
				button == DoneButton ? Buttonhook::Primary : Buttonhook::Secondary,
				over == button, pressedButton == button && over == button);
	}
	Unlock();
}

void Colorhook::OnDraw() {
	if (!IsActive())
		return;
	Lock();
	{
		DWORD size = D2WIN_SetTextSize(0);
		wchar_t* wText = AnsiToUnicode(GetText().c_str());
		unsigned int drawColor = IsEnabled() ?
			(IsHovered() ?
				hoverColor : textColor) :
			disabledColor;
		D2WIN_DrawText(wText, GetX() + COLOR_SWATCH_WIDTH, GetY() + GetYSize(),
			drawColor, 0);
		delete[] wText;
		D2WIN_SetTextSize(size);
		DrawSwatch(swatch, GetX() + COLOR_SWATCH_CENTRE_X,
			GetY() + COLOR_SWATCH_CENTRE_Y, GetColor(), GetOpacity(), opacitySteps,
			!IsEnabled());
	}
	Unlock();
}
