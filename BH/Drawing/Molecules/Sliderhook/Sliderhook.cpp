#include "Sliderhook.h"
#include <stdio.h>
#include "../../Atoms/Boxhook/Boxhook.h"
#include "../../Atoms/Texthook/Texthook.h"
#include "../../Atoms/Texthook/TextMetrics.h"
#include "../../../D2Ptrs.h"

using namespace Drawing;

// What the two constructors share. The range is not part of it: it has no default
// of its own, so each constructor builds it in its initialiser list.
void Sliderhook::Init(unsigned int width, unsigned int* target,
		const std::string& suffix) {
	xSize = width;
	value = target;
	onOff = NULL;
	unit = suffix;
	dragging = false;
	SetFont(Tokens::Type::Body);
	Snap();
}

Sliderhook::Sliderhook(HookVisibility visibility, unsigned int x, unsigned int y,
		unsigned int xSize, unsigned int* value, unsigned int min,
		unsigned int max, unsigned int step, std::string unit)
	: Hook(visibility, x, y), range(min, max, step) {
		Init(xSize, value, unit);
}

Sliderhook::Sliderhook(HookGroup* group, unsigned int x, unsigned int y,
		unsigned int xSize, unsigned int* value, unsigned int min,
		unsigned int max, unsigned int step, std::string unit)
	: Hook(group, x, y), range(min, max, step) {
		Init(xSize, value, unit);
}

void Sliderhook::SetSwitch(bool* state) {
	Lock();
	onOff = state;
	Unlock();
}

void Sliderhook::Flip() {
	if (!onOff)
		return;
	Lock();
	*onOff = !*onOff;
	Unlock();
}

void Sliderhook::Snap() {
	if (!value)
		return;
	Lock();
	*value = range.Snap(*value);
	Unlock();
}

void Sliderhook::Step(int steps) {
	// A switched off slider has no value in force to move, and moving one behind
	// the switch would change a number nobody can see.
	if (!value || steps == 0 || !IsOn())
		return;
	Lock();
	int at = (int)range.IndexForValue(*value) + steps;
	if (at < 0)
		at = 0;
	if (at > (int)range.StepCount())
		at = (int)range.StepCount();
	*value = range.ValueForIndex((unsigned int)at);
	Unlock();
}

std::string Sliderhook::Readout(unsigned int raw) const {
	char text[32];
	sprintf_s(text, sizeof(text), "%u%s", raw, unit.c_str());
	return std::string(text);
}

// The widest thing the readout will ever say, so the rail keeps its width as the
// thumb is dragged along it and as the switch is flipped.
unsigned int Sliderhook::ReadoutWidth() {
	unsigned int number =
		(unsigned int)Texthook::GetTextSize(Readout(range.max), GetFont()).x;
	if (!HasSwitch())
		return number;
	unsigned int off =
		(unsigned int)Texthook::GetTextSize(SLIDER_OFF_TEXT, GetFont()).x;
	return (off > number) ? off : number;
}

unsigned int SliderLayout::RailWidth() const {
	unsigned int taken = readoutWidth + SLIDER_READOUT_GAP;
	// A slider too narrow for both keeps a rail wide enough to hold the thumb: a
	// rail shorter than its own thumb has nowhere to draw it.
	if (width <= taken + SLIDER_THUMB_WIDTH)
		return SLIDER_THUMB_WIDTH;
	return width - taken;
}

// Centred on the slider, so the rail sits on the line of text rather than above
// or below it however tall the row turned out.
unsigned int SliderLayout::RailTop() const {
	return y + ((height - SLIDER_RAIL_HEIGHT) / 2);
}

unsigned int SliderLayout::Travel() const {
	unsigned int rail = RailWidth();
	return (rail > SLIDER_THUMB_WIDTH) ? (rail - SLIDER_THUMB_WIDTH) : 0;
}

unsigned int SliderLayout::ThumbLeft(const SliderRange& range, unsigned int value) const {
	unsigned int steps = range.StepCount();
	if (steps == 0)
		return x;
	return x + ((Travel() * range.IndexForValue(value)) / steps);
}

unsigned int SliderLayout::ThumbTop() const {
	return y + ((height - SLIDER_THUMB_HEIGHT) / 2);
}

bool SliderLayout::Contains(unsigned int px, unsigned int py) const {
	unsigned int top = ThumbTop();
	return px >= x && px < x + RailWidth() && py >= top && py < top + SLIDER_THUMB_HEIGHT;
}

unsigned int SliderLayout::ValueAt(const SliderRange& range, unsigned int mouseX) const {
	int along = (int)mouseX - (int)x - (int)(SLIDER_THUMB_WIDTH / 2);
	return range.ValueForIndex(range.IndexForTravel(along, Travel()));
}

unsigned int Sliderhook::HeightFor(unsigned int font) {
	unsigned int text = BaselineOffset(font) + SLIDER_PADDING_TOP + SLIDER_PADDING_BOTTOM;
	return (text > SLIDER_THUMB_HEIGHT) ? text : SLIDER_THUMB_HEIGHT;
}

void Sliderhook::Paint(const SliderLayout& at, const SliderRange& range,
		unsigned int value, const std::string& readout, unsigned int font,
		bool live, bool lit) {
	unsigned int railTop = at.RailTop();
	unsigned int thumbLeft = at.ThumbLeft(range, value);
	Boxhook::Draw(at.x, railTop, at.RailWidth(), SLIDER_RAIL_HEIGHT,
		SLIDER_RAIL_COLOR, BTNormal);
	// Filled up to the far edge of the thumb, so how far along the rail the value
	// sits reads without having to read the number after it - and so the rail is
	// exactly full at the maximum and exactly a thumb's worth at the minimum.
	if (live) {
		unsigned int filled = (thumbLeft - at.x) + SLIDER_THUMB_WIDTH;
		Boxhook::Draw(at.x, railTop, filled, SLIDER_RAIL_HEIGHT,
			SLIDER_FILL_COLOR, BTNormal);
	}
	Boxhook::Draw(thumbLeft, at.ThumbTop(), SLIDER_THUMB_WIDTH, SLIDER_THUMB_HEIGHT,
		live && lit ? SLIDER_THUMB_LIT : SLIDER_THUMB_COLOR, BTNormal);

	// Against the right edge, so the number stays in its column whatever it says
	// and however wide the row is.
	Texthook::Draw(at.x + at.width, at.y + SLIDER_PADDING_TOP, Right, font,
		live ? Tokens::Text::Value : Tokens::Text::Disabled, "%s", readout.c_str());
}

SliderLayout Sliderhook::Layout() {
	return SliderLayout(GetX(), GetY(), xSize, GetYSize(), ReadoutWidth());
}

unsigned int Sliderhook::GetYSize() {
	return HeightFor(GetFont());
}

unsigned int Sliderhook::RailWidth() {
	return Layout().RailWidth();
}

unsigned int Sliderhook::RailTop() {
	return Layout().RailTop();
}

unsigned int Sliderhook::Travel() {
	return Layout().Travel();
}

unsigned int Sliderhook::ThumbLeft() {
	return Layout().ThumbLeft(range, GetValue());
}

unsigned int Sliderhook::ThumbTop() {
	return Layout().ThumbTop();
}

bool Sliderhook::InHook(unsigned int nx, unsigned int ny) {
	return Layout().Contains(nx, ny);
}

void Sliderhook::DragTo(unsigned int mouseX) {
	if (!value)
		return;
	unsigned int dragged = Layout().ValueAt(range, mouseX);
	Lock();
	*value = dragged;
	Unlock();
}

bool Sliderhook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (!IsActive())
		return false;

	// Let go wherever the button comes up, since a drag usually ends with the
	// cursor away from the rail it started on.
	if (up && dragging) {
		Lock();
		dragging = false;
		Unlock();
		return true;
	}

	// A rail that is switched off still takes the click rather than letting it
	// through to the row behind it: it is drawn, so a click on it has landed on
	// something, and what that something does is nothing until the switch is on.
	if (!IsOn())
		return InHook(x, y);

	if (InHook(x, y)) {
		if (!up) {
			Lock();
			dragging = true;
			Unlock();
			// Anywhere on the rail takes the thumb there, so a value a few steps
			// off can be reached with one click rather than a drag.
			DragTo(x);
		}
		return true;
	}
	return false;
}

void Sliderhook::OnDraw() {
	// A slider that has stopped being drawn cannot be being dragged either: the
	// row it was on may have been scrolled away or filtered out mid-gesture.
	if (!IsActive()) {
		dragging = false;
		return;
	}

	Lock();
	// A switch flipped off mid-drag - from the keyboard, or by a revert - ends the
	// drag, since there is no longer a value being dragged.
	if (!IsOn())
		dragging = false;
	// There is no mouse move event to hang a drag off, so the thumb catches up
	// with the cursor here, once per frame.
	if (dragging)
		DragTo((*p_D2CLIENT_MouseX));
	// The value belongs to a module, which a reload or a revert can put anything
	// behind the rail through between one frame and the next.
	Snap();

	SliderLayout at = Layout();
	// A slider its switch has turned off is as inert as one the panel has greyed
	// out, and is drawn the same way.
	bool live = IsEnabled() && IsOn();
	bool lit = dragging || at.Contains((*p_D2CLIENT_MouseX), (*p_D2CLIENT_MouseY));
	Paint(at, range, GetValue(), IsOn() ? Readout(GetValue()) : std::string(SLIDER_OFF_TEXT),
		GetFont(), live, lit);
	Unlock();
}

bool Sliderhook::OnFocusKey(bool up, BYTE key) {
	if (key != VK_LEFT && key != VK_RIGHT)
		return false;
	if (!up)
		Step(key == VK_LEFT ? -1 : 1);
	return true;
}
