#include "Flexhook.h"
#include <algorithm>
#include "../Atoms/Dividerhook.h"
#include "../Atoms/Framehook/Framehook.h"

using namespace Drawing;

unsigned int FlexContent::GetX() {
	return box->GetX();
}

unsigned int FlexContent::GetY() {
	return box->GetY();
}

unsigned int FlexContent::GetXSize() {
	return box->GetXSize();
}

unsigned int FlexContent::GetYSize() {
	return box->GetYSize();
}

bool FlexContent::IsActive() {
	return box->IsActive();
}

HookVisibility FlexContent::GetVisibility() {
	return box->GetScreen();
}

bool FlexContent::IsCoveredAt(unsigned int x, unsigned int y) {
	return box->IsCoveredAt(x, y);
}

HookGroup* FlexContent::GetWindow() {
	return box->GetGroup() ? box->GetGroup()->GetWindow() : NULL;
}

Flexhook::Flexhook(HookGroup* group, Direction direction) :
	Hook(group, 0, 0), direction(direction), xSize(0), ySize(0), sized(false), gap(0),
	padLeft(0), padTop(0), padRight(0), padBottom(0),
	align(direction == Row ? Flex::AlignText : Flex::AlignStretch),
	justify(Flex::JustifyStart), surfaceFill(-1), surfaceEdge(-1), textLine(0) {
	content = new FlexContent(this);
}

Flexhook::~Flexhook() {
	Clear();
	delete content;
	content = NULL;
}

// Each hook takes itself out of the group's list as it goes, so the list is
// walked from the front rather than iterated.
void Flexhook::Clear() {
	Lock();
	children.clear();
	while (!content->Hooks.empty())
		delete content->Hooks.front();
	Unlock();
}

void Flexhook::AddChild(Hook* child, Rule rule) {
	Lock();
	children.push_back({ child, rule });
	Unlock();
}

void Flexhook::SetRule(Hook* child, Rule rule) {
	Lock();
	for (Child& each : children)
		if (each.hook == child)
			each.rule = rule;
	Unlock();
}

void Flexhook::AddSpace(int size, int grow) {
	Rule rule = Rule::Fixed(size);
	rule.grow = grow;
	AddChild(NULL, rule);
}

void Flexhook::AddDivider() {
	AddChild(new Dividerhook(content, direction == Row), Rule().Aligned(Flex::AlignStretch));
}

void Flexhook::SetPadding(int left, int top, int right, int bottom) {
	Lock();
	padLeft = left;
	padTop = top;
	padRight = right;
	padBottom = bottom;
	Unlock();
}

void Flexhook::Resize(unsigned int width, unsigned int height) {
	Lock();
	xSize = width;
	ySize = height;
	sized = true;
	Unlock();
}

unsigned int Flexhook::GetXSize() {
	return sized ? xSize : GetNaturalXSize();
}

unsigned int Flexhook::GetYSize() {
	return sized ? ySize : GetNaturalYSize();
}

// Space is always laid. A hook is laid while it is itself set to be drawn,
// whatever the container is doing.
bool Flexhook::Lays(const Child& child) const {
	return !child.hook || child.hook->IsShown();
}

Flex::Align Flexhook::AlignOf(const Child& child) const {
	Flex::Align across = child.rule.align >= 0 ? (Flex::Align)child.rule.align : align;
	// Only a row has a line of text for its children to share.
	if (across == Flex::AlignText && direction != Row)
		across = Flex::AlignStart;
	return across;
}

// The item the solver is given for a child along one axis. A child with no
// basis of its own is as long as it measures; one that gives room up and names
// no least can be drawn down to the least it says it can.
Flex::Item Flexhook::ItemFor(const Child& child, bool wide) const {
	int own = 0, least = 0;
	if (child.hook && child.rule.basis == Rule::AsItIs) {
		own = least = (int)(wide ? child.hook->GetXSize() : child.hook->GetYSize());
	} else if (child.hook) {
		own = (int)(wide ? child.hook->GetNaturalXSize() : child.hook->GetNaturalYSize());
		least = (int)(wide ? child.hook->GetMinXSize() : child.hook->GetMinYSize());
	}
	const int basis = child.rule.basis >= 0 ? child.rule.basis : own;
	int floor = child.rule.least;
	if (floor < 0)
		floor = child.rule.shrink > 0 ? least : (child.rule.grow > 0 ? 0 : basis);
	return Flex::Item(basis, child.rule.grow, child.rule.shrink, floor, child.rule.most);
}

int Flexhook::TextLine() const {
	int line = textLine;
	for (const Child& child : children) {
		if (child.hook && Lays(child) && AlignOf(child) == Flex::AlignText)
			line = (std::max)(line, (int)child.hook->GetTextInset());
	}
	return line;
}

// Along the axis the children are laid on: what the solver makes of them.
unsigned int Flexhook::Along(bool wide, bool least) const {
	std::vector<Flex::Item> items;
	for (const Child& child : children)
		if (Lays(child))
			items.push_back(ItemFor(child, wide));
	const int size = least ? Flex::MinimumSize(items, gap) : Flex::NaturalSize(items, gap);
	return size > 0 ? (unsigned int)size : 0;
}

// Across it: as far as the child that reaches furthest, which for one aligned
// by its text is from the top of the row to its own foot.
unsigned int Flexhook::Over(bool wide, bool least) const {
	const int line = TextLine();
	int most = 0;
	for (const Child& child : children) {
		if (!child.hook || !Lays(child))
			continue;
		int size = (int)(wide ? (least ? child.hook->GetMinXSize() : child.hook->GetNaturalXSize()) :
			(least ? child.hook->GetMinYSize() : child.hook->GetNaturalYSize()));
		if (AlignOf(child) == Flex::AlignText)
			size += line - (int)child.hook->GetTextInset();
		most = (std::max)(most, size);
	}
	return (unsigned int)most;
}

unsigned int Flexhook::Extent(bool wide, bool least) {
	Lock();
	const bool along = direction != Stack && (wide == (direction == Row));
	const unsigned int inside = along ? Along(wide, least) : Over(wide, least);
	const unsigned int padding = (unsigned int)(wide ? padLeft + padRight : padTop + padBottom);
	Unlock();
	return inside + padding;
}

// Tells each child the room it has, and puts it there. A child that keeps to a
// size of its own is still told, and is then placed by what it turned out to be.
void Flexhook::Arrange() {
	const bool row = direction == Row;
	const int insideWidth = (std::max)(0, (int)GetXSize() - padLeft - padRight);
	const int insideHeight = (std::max)(0, (int)GetYSize() - padTop - padBottom);
	const int along = row ? insideWidth : insideHeight;
	const int across = row ? insideHeight : insideWidth;

	std::vector<const Child*> laid;
	std::vector<Flex::Item> items;
	for (const Child& child : children) {
		if (!Lays(child))
			continue;
		laid.push_back(&child);
		items.push_back(ItemFor(child, row));
	}

	if (direction == Stack) {
		for (const Child* child : laid) {
			if (!child->hook)
				continue;
			const Flex::Align place = AlignOf(*child);
			const Flex::Span wide = Flex::Across((int)child->hook->GetNaturalXSize(), insideWidth, place);
			const Flex::Span tall = Flex::Across((int)child->hook->GetNaturalYSize(), insideHeight, place);
			child->hook->Resize((unsigned int)wide.size, (unsigned int)tall.size);
			child->hook->SetBaseX((unsigned int)(padLeft + wide.at));
			child->hook->SetBaseY((unsigned int)(padTop + tall.at));
		}
		return;
	}

	const std::vector<Flex::Span> spans = Flex::Distribute(items, along, gap, justify);
	const int line = TextLine();
	for (size_t i = 0; i < laid.size(); i++) {
		Hook* hook = laid[i]->hook;
		if (!hook)
			continue;
		const Flex::Align place = AlignOf(*laid[i]);
		const int own = (int)(row ? hook->GetNaturalYSize() : hook->GetNaturalXSize());
		Flex::Span over = Flex::Across(own, across, place, (int)hook->GetTextInset(), line);
		hook->Resize((unsigned int)(row ? spans[i].size : over.size),
			(unsigned int)(row ? over.size : spans[i].size));
		hook->SetBaseX((unsigned int)(padLeft + (row ? spans[i].at : over.at)));
		hook->SetBaseY((unsigned int)(padTop + (row ? over.at : spans[i].at)));
	}
}

void Flexhook::LayOut() {
	Lock();
	Arrange();
	for (const Child& child : children)
		if (child.hook && Lays(child))
			child.hook->LayOut();
	Unlock();
}

void Flexhook::OnDraw() {
	if (!IsActive())
		return;
	Lock();
	Arrange();
	if (surfaceFill >= 0)
		Boxhook::Draw(GetX(), GetY(), GetXSize(), GetYSize(), surfaceFill, BTNormal);
	if (surfaceEdge >= 0)
		Framehook::DrawEdge(GetX(), GetY(), GetXSize(), GetYSize(), surfaceEdge);
	// Every hook built into the content, laid by a rule or placed by hand.
	for (std::list<Hook*>::iterator it = content->Hooks.begin(); it != content->Hooks.end(); ++it)
		(*it)->OnDraw();
	Unlock();
}
