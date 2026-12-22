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

bool FlexContent::IsEnabled() {
	return box->IsEnabled();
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
	justify(Flex::JustifyStart), surfaceFill(-1), surfaceEdge(-1), textLine(0), wraps(false),
	lineLeast(0) {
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

int Flexhook::NaturalOf(const Child& child, bool wide) const {
	if (!child.hook)
		return 0;
	if (child.rule.basis == Rule::AsItIs)
		return (int)(wide ? child.hook->GetXSize() : child.hook->GetYSize());
	return (int)(wide ? child.hook->GetNaturalXSize() : child.hook->GetNaturalYSize());
}

int Flexhook::LeastOf(const Child& child, bool wide) const {
	if (!child.hook || child.rule.basis == Rule::AsItIs)
		return NaturalOf(child, wide);
	return (int)(wide ? child.hook->GetMinXSize() : child.hook->GetMinYSize());
}

// The item the solver is given for a child along one axis.
Flex::Item Flexhook::ItemFor(const Child& child, bool wide) const {
	const Rule& rule = child.rule;
	return Flex::Measured(rule.basis, rule.grow, rule.shrink, rule.least, rule.most,
		[&]() { return NaturalOf(child, wide); }, [&]() { return LeastOf(child, wide); });
}

// The item the solver is given for a child of a column. One as tall as it
// measures is measured at the width the column gives it, since a row that wraps
// is taller the narrower it is.
Flex::Item Flexhook::TallItem(const Child& child, int inside) const {
	if (!child.hook || child.rule.basis != -1)
		return ItemFor(child, false);
	const Rule& rule = child.rule;
	return Flex::Measured(rule.basis, rule.grow, rule.shrink, rule.least, rule.most,
		[&]() {
			const int wide = AlignOf(child) == Flex::AlignStretch ? inside :
				(int)child.hook->GetNaturalXSize();
			return (int)child.hook->GetHeightFor((unsigned int)wide);
		},
		[&]() { return LeastOf(child, false); });
}

// Where a child sits across the room there is, which one that is stretched
// takes the whole of whatever it measures.
Flex::Span Flexhook::AcrossFor(const Child& child, bool wide, int room) const {
	const Flex::Align place = AlignOf(child);
	const int natural = place == Flex::AlignStretch ? room :
		(int)(wide ? child.hook->GetNaturalXSize() : child.hook->GetNaturalYSize());
	return Flex::Across(natural, room, place);
}

int Flexhook::TextLine() const {
	int line = textLine;
	for (const Child& child : children) {
		if (child.hook && Lays(child) && AlignOf(child) == Flex::AlignText)
			line = (std::max)(line, (int)child.hook->GetTextInset());
	}
	return line;
}

int Flexhook::TextLine(const Line& line) const {
	int down = textLine;
	for (const Child* child : line.laid) {
		if (child->hook && AlignOf(*child) == Flex::AlignText)
			down = (std::max)(down, (int)child->hook->GetTextInset());
	}
	return down;
}

std::vector<Flexhook::Line> Flexhook::Lines(int inside) const {
	Line all;
	for (const Child& child : children) {
		if (!Lays(child))
			continue;
		all.laid.push_back(&child);
		all.items.push_back(ItemFor(child, true));
	}
	std::vector<Line> lines;
	if (!wraps) {
		lines.push_back(all);
		return lines;
	}
	size_t at = 0;
	for (int count : Flex::Wrap(all.items, inside, gap)) {
		Line line;
		line.laid.assign(all.laid.begin() + at, all.laid.begin() + at + count);
		line.items.assign(all.items.begin() + at, all.items.begin() + at + count);
		lines.push_back(line);
		at += count;
	}
	if (lines.empty())
		lines.push_back(all);
	return lines;
}

int Flexhook::LineHeight(const Line& line, const std::vector<Flex::Span>& spans) const {
	const int down = TextLine(line);
	int most = wraps ? lineLeast : 0;
	for (size_t i = 0; i < line.laid.size(); i++) {
		Hook* hook = line.laid[i]->hook;
		if (!hook)
			continue;
		int size = (int)hook->GetHeightFor((unsigned int)spans[i].size);
		if (AlignOf(*line.laid[i]) == Flex::AlignText)
			size += down - (int)hook->GetTextInset();
		most = (std::max)(most, size);
	}
	return most;
}

unsigned int Flexhook::GetHeightFor(unsigned int width) {
	Lock();
	const int inside = (std::max)(0, (int)width - padLeft - padRight);
	int height = 0;
	if (direction == Row) {
		const std::vector<Line> lines = Lines(inside);
		for (size_t i = 0; i < lines.size(); i++) {
			height += LineHeight(lines[i], Flex::Distribute(lines[i].items, inside, gap, justify));
		}
	} else {
		int count = 0;
		for (const Child& child : children) {
			if (!Lays(child))
				continue;
			const Flex::Item item = TallItem(child, inside);
			const int size = Flex::Bounded(item, item.basis);
			if (direction == Stack)
				height = (std::max)(height, size);
			else
				height += size + (count > 0 ? gap : 0);
			count++;
		}
	}
	height += padTop + padBottom;
	Unlock();
	return (unsigned int)height;
}

// Along the axis the children are laid on: what the solver makes of them. The
// least a row that wraps can be is its longest child, on a line of its own.
unsigned int Flexhook::Along(bool wide, bool least) const {
	std::vector<Flex::Item> items;
	for (const Child& child : children)
		if (Lays(child))
			items.push_back(ItemFor(child, wide));
	if (wraps && wide && least) {
		int longest = 0;
		for (const Flex::Item& item : items)
			longest = (std::max)(longest, item.shrink > 0 ? item.least : Flex::Bounded(item, item.basis));
		return (unsigned int)longest;
	}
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
	const int insideWidth = (std::max)(0, (int)GetXSize() - padLeft - padRight);
	const int insideHeight = (std::max)(0, (int)GetYSize() - padTop - padBottom);

	if (direction == Stack) {
		for (const Child& child : children) {
			if (!child.hook || !Lays(child))
				continue;
			const Flex::Span wide = AcrossFor(child, true, insideWidth);
			const Flex::Span tall = AcrossFor(child, false, insideHeight);
			child.hook->Resize((unsigned int)wide.size, (unsigned int)tall.size);
			child.hook->SetBaseX((unsigned int)(padLeft + wide.at));
			child.hook->SetBaseY((unsigned int)(padTop + tall.at));
		}
		return;
	}

	// A row on one line has the whole of the row's height. One that wraps has
	// each line as tall as what is on it, one under another.
	if (direction == Row) {
		const std::vector<Line> lines = Lines(insideWidth);
		int top = 0;
		for (const Line& each : lines) {
			const std::vector<Flex::Span> spans = Flex::Distribute(each.items, insideWidth, gap, justify);
			const int height = lines.size() == 1 ? insideHeight : LineHeight(each, spans);
			const int down = TextLine(each);
			for (size_t i = 0; i < each.laid.size(); i++) {
				Hook* hook = each.laid[i]->hook;
				if (!hook)
					continue;
				const int own = (int)hook->GetHeightFor((unsigned int)spans[i].size);
				const Flex::Span over = Flex::Across(own, height, AlignOf(*each.laid[i]),
					(int)hook->GetTextInset(), down);
				hook->Resize((unsigned int)spans[i].size, (unsigned int)over.size);
				hook->SetBaseX((unsigned int)(padLeft + spans[i].at));
				hook->SetBaseY((unsigned int)(padTop + top + over.at));
			}
			top += height;
		}
		return;
	}

	std::vector<const Child*> laid;
	std::vector<Flex::Item> items;
	for (const Child& child : children) {
		if (!Lays(child))
			continue;
		laid.push_back(&child);
		items.push_back(TallItem(child, insideWidth));
	}
	const std::vector<Flex::Span> spans = Flex::Distribute(items, insideHeight, gap, justify);
	for (size_t i = 0; i < laid.size(); i++) {
		Hook* hook = laid[i]->hook;
		if (!hook)
			continue;
		const Flex::Span over = AcrossFor(*laid[i], true, insideWidth);
		hook->Resize((unsigned int)over.size, (unsigned int)spans[i].size);
		hook->SetBaseX((unsigned int)(padLeft + over.at));
		hook->SetBaseY((unsigned int)(padTop + spans[i].at));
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

void Flexhook::ShowTo(int height) {
	if (direction != Column) {
		Hook::ShowTo(height);
		return;
	}
	Lock();
	for (const Child& child : children)
		if (child.hook && Lays(child))
			child.hook->ShowTo(height - (int)child.hook->GetBaseY());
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
