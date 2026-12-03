#include "HudPanel.h"
#include <algorithm>
#include "../../Common.h"
#include "../../Drawing/Molecules/Togglehook/Togglehook.h"
#include "../Forge/ForgeControls.h"
#include "../Tracking/HudStyle.h"
#include "../Tracking/PlacedHud.h"
#include "../Tracking/RowLists.h"
#include "Session.h"

using namespace Drawing;

namespace {
	// How often the figures are read again. The fastest is a clock showing
	// seconds.
	const unsigned long long kRefreshEveryMs = 250;

	const unsigned int kHeadGap = Tokens::Space::S;
	const unsigned int kPartGap = Tokens::Space::XS;	// a list to what is over it and under it
	const unsigned int kColumnGap = Tokens::Space::M;
	const unsigned int kBottomPad = Tokens::Space::XS;

	// A list keeps a gutter for its scrollbar on its right, which already
	// stands between its rows and the line after it.
	const unsigned int kRuleGapBefore = Tokens::Space::XXS;
	const unsigned int kRuleGapAfter = Tokens::Space::M;

	const unsigned int kLookRow = Tokens::Size::RowForm;
	const unsigned int kLookRows = 4;
	const unsigned int kLookGap = Tokens::Space::M;		// a name to its control
	const unsigned int kPreviewGap = Tokens::Space::L;
	const unsigned int kPreviewPad = Tokens::Space::M;

	// What widths are built at, before there is a window to measure text in.
	const unsigned int kSeed = 120;

	const unsigned int kOtherMin = 300;

	// Rows are taken hold of, so there is more of them than of rows only read.
	const unsigned int kRowPadding = Tokens::Space::XS;
	const unsigned int kListMin = 110;

	// Gold is what can be clicked, and white on a band is the one picked. Names are
	// as wide as the widest there is, so nothing moves as figures come and go.
	ListColumn NameColumn() {
		unsigned int width = 0;
		for (int each = 0; each < HudLayout::FigureCount; each++)
			width = (std::max)(width, (unsigned int)Texthook::GetTextSize(
				HudLayout::NameOf((HudLayout::Figure)each), Tokens::Type::Body).x);
		return ListColumn("", width, 0, 0, Tokens::Text::Action, Tokens::Text::Selected);
	}

	int PlaceOf(const HudLayout::Choice& figures, HudLayout::Figure figure) {
		const auto found = std::find(figures.begin(), figures.end(), figure);
		return found == figures.end() ? -1 : (int)(found - figures.begin());
	}

	ListRows::Row RowOf(const std::vector<std::string>& cells) {
		ListRows::Row row = { cells, false, false };
		row.key = cells[0];
		return row;
	}
}

// The HUD as it is drawn over the game, in a box lighter than the HUD's own
// background, so that how much of it shows through can be seen.
class HudPreview : public Hook {
	private:
		HudBlock::Block block;
		HudStyle::Style style;
		unsigned int xSize, ySize;

	public:
		explicit HudPreview(HookGroup* group) : Hook(group, 0, 0), block(), style(),
			xSize(0), ySize(0) {}

		// Measures text, so from the draw thread.
		void Show(const std::vector<HudBlock::Section>& sections, const HudStyle::Style& drawnIn) {
			const HudBlock::Block arranged = PlacedHud::Arrange(sections, drawnIn);
			Lock();
			block = arranged;
			style = drawnIn;
			Unlock();
		}

		unsigned int GetXSize() { return xSize; }
		unsigned int GetYSize() { return ySize; }
		unsigned int GetNaturalXSize() { return 0; }
		unsigned int GetNaturalYSize() {
			return (std::max)(kLookRows * kLookRow, block.size.height + 2 * kPreviewPad);
		}
		void Resize(unsigned int width, unsigned int height) {
			Lock();
			xSize = width;
			ySize = height;
			Unlock();
		}

		void OnDraw() {
			if (!IsActive() || xSize == 0 || ySize == 0)
				return;
			Lock();
			const int left = (int)GetX(), top = (int)GetY();
			Framehook::Draw(left, top, xSize, ySize, Tokens::Fill::Band, BTNormal);
			if (block.size.width + 2 <= (int)xSize && block.size.height + 2 <= (int)ySize) {
				PlacedHud::DrawBlock(block, left + ((int)xSize - block.size.width) / 2,
					top + ((int)ySize - block.size.height) / 2, style);
			} else {
				Texthook::Draw(left + (int)xSize / 2,
					top + TextInset(Tokens::Type::Body, ySize), Center, Tokens::Type::Body,
					Tokens::Text::Body, "Too wide to preview here");
			}
			Unlock();
		}
};

HudPanel::HudPanel(UI* ui) : UIPanel("HUD", ui), view(HudLayout::ViewCount),
		picked(HudLayout::FigureCount), shownPick(-1), otherPick(-1), refreshedAt(0), measured(false) {
	typedef Flexhook::Rule Rule;

	root = new Flexhook(tab, Flexhook::Column);
	root->SetPadding(UI_CONTENT_MARGIN, 0, UI_CONTENT_MARGIN, kBottomPad);

	// The view being changed, and whether and where the HUD is.
	Flexhook* head = root->Add(new Flexhook(root->GetContent(), Flexhook::Row));
	head->SetGap(kHeadGap);
	std::vector<std::string> views;
	for (int each = 0; each < HudLayout::ViewCount; each++)
		views.push_back(HudLayout::NameOf((HudLayout::View)each));
	head->Add(new Segmentedhook(head->GetContent(), 0, 0, Session::HudViewInUse(), views));
	head->AddSpace(0, 1);
	Texthook* switchLabel = head->Add(new Texthook(head->GetContent(), 0, 0, "Show HUD"));
	switchLabel->SetColor(Tokens::Text::Label);
	head->Add(new Togglehook(head->GetContent(), 0, 0, Session::HudSwitch()));
	head->AddSpace(kPartGap);
	position = head->Add(new Buttonhook(head->GetContent(), 0, 0, Tokens::Size::ControlTall,
		std::string("Position HUD")));
	position->SetOnClick([]() { Session::RequestHudPlacing(true); });
	root->AddSpace(kHeadGap);

	lists = root->Add(new Flexhook(root->GetContent(), Flexhook::Row),
		Rule::Grow(1, kListMin));
	lists->SetAlign(Flex::AlignStretch);

	shown = lists->Add(new Flexhook(lists->GetContent(), Flexhook::Column), Rule::Fixed(kSeed));
	shownList = AddList(shown, "Shown");
	shownList->SetDrops(Listhook::DropsInOrder);
	shownList->SetOnRowDropped([this](const ListDrop& drop) { Dropped(choice, drop); });
	shownList->SetRowAction(Icons::Close, [this](int row) { Remove(row); });

	lists->AddSpace(kRuleGapBefore);
	lists->AddDivider();
	lists->AddSpace(kRuleGapAfter);

	Flexhook* other = lists->Add(new Flexhook(lists->GetContent(), Flexhook::Column),
		Rule::Grow(1, kOtherMin));
	otherList = AddList(other, "Available");
	otherList->SetDrops(Listhook::DropsAnywhere);
	otherList->SetDropsTo({ shownList });
	otherList->SetOnRowDropped([this](const ListDrop& drop) { Dropped(others, drop); });
	otherList->SetRowAction(Icons::Plus, [this](int row) { Add(row); });

	root->AddSpace(kPartGap);
	root->AddDivider();
	root->AddSpace(kPartGap);

	// What the HUD is drawn in, beside what that comes to.
	HudStyle::Style& style = Session::HudStyleInUse();
	bottom = root->Add(new Flexhook(root->GetContent(), Flexhook::Row));
	bottom->SetAlign(Flex::AlignStretch);
	look = bottom->Add(new Flexhook(bottom->GetContent(), Flexhook::Column), Rule::Fixed(kSeed));
	auto combo = [&](const char* text, unsigned int* value, const std::vector<std::string>& options) {
		Flexhook* line = AddLook(text);
		Combohook* made = line->Add(new Combohook(line->GetContent(), 0, 0, kSeed, value, options),
			Rule::Grow());
		made->SetMaxVisible(ForgeControls::ComboRows);
		return made;
	};
	sizeBox = combo("Text size", &style.textSize, HudStyle::SizeNames());
	nameBox = combo("Name color", &style.labelColor, HudStyle::ColorNames());
	nameBox->SetOptionColors(HudStyle::OptionColors());
	figureBox = combo("Figure color", &style.valueColor, HudStyle::ColorNames());
	figureBox->SetOptionColors(HudStyle::OptionColors());
	Flexhook* line = AddLook("Background");
	line->Add(new Sliderhook(line->GetContent(), 0, 0, kSeed, &style.background, 0, 100, 25, "%"),
		Rule::Grow());
	bottom->AddSpace(kPreviewGap);
	preview = bottom->Add(new HudPreview(bottom->GetContent()), Rule::Grow());
}

Listhook* HudPanel::AddList(Flexhook* column, const char* title) {
	column->SetGap(kPartGap);
	Texthook* label = column->Add(new Texthook(column->GetContent(), 0, 0, "%s", title));
	label->SetColor(Tokens::Text::Label);
	Listhook* list = column->Add(new Listhook(column->GetContent(), 0, 0, 0, 0),
		Flexhook::Rule::Grow());
	list->SetRowPadding(kRowPadding);
	return list;
}

Flexhook* HudPanel::AddLook(const char* text) {
	Flexhook* line = look->Add(new Flexhook(look->GetContent(), Flexhook::Row),
		Flexhook::Rule::Fixed(kLookRow));
	line->SetGap(kLookGap);
	Texthook* label = line->Add(new Texthook(line->GetContent(), 0, 0, "%s", text),
		Flexhook::Rule::Fixed(kSeed));
	label->SetColor(Tokens::Text::Label);
	lookLines.push_back({ line, label });
	return line;
}

unsigned int HudPanel::GetMinWidth() {
	return measured ? root->GetMinXSize() : 0;
}

unsigned int HudPanel::GetMinHeight() {
	return measured ? root->GetMinYSize() : 0;
}

void HudPanel::OnOpen() {
	picked = HudLayout::FigureCount;
	refreshedAt = 0;
}

// The arrows walk the list the picked figure is in, wherever in the window the
// keyboard is, but for a control that has a use for them itself.
bool HudPanel::OnKey(bool up, BYTE key) {
	if (Overlays::AnyTransient())
		return false;
	switch (key) {
		case VK_UP:
		case VK_DOWN:
		case VK_PRIOR:
		case VK_NEXT:
			return (otherList->GetSelectedRow() >= 0 ? otherList : shownList)->OnFocusKey(up, key);
		default:
			return false;
	}
}

void HudPanel::Search(const std::string& text) {
	if (text == search)
		return;
	search = text;
	otherList->SetScrollTop(0);
	refreshedAt = 0;
}

// What is as wide as its text asks, which only the draw thread can measure.
void HudPanel::Measure() {
	const ListColumn name = NameColumn();
	shownList->SetColumns({ name });
	otherList->SetColumns({ name, ListColumn("", 0, 1, kColumnGap, Tokens::Text::Muted,
		Tokens::Text::Label) });
	lists->SetRule(shown, Flexhook::Rule::Fixed(shownList->GetWidthFor(name.minWidth + kColumnGap)));

	unsigned int labels = 0;
	for (const LookLine& one : lookLines)
		labels = (std::max)(labels, one.label->GetNaturalXSize());
	for (const LookLine& one : lookLines)
		one.line->SetRule(one.label, Flexhook::Rule::Fixed(labels));
	const unsigned int boxes = (std::max)(ForgeControls::ComboWidth(HudStyle::SizeNames()),
		ForgeControls::ComboWidth(HudStyle::ColorNames()));
	bottom->SetRule(look, Flexhook::Rule::Fixed(labels + kLookGap + boxes));
	measured = true;
}

// A figure carried within the view moves, one carried into it is added where it
// was let go, and one carried out of it is taken out.
void HudPanel::Dropped(const HudLayout::Choice& from, const ListDrop& drop) {
	if (drop.row < 0 || (size_t)drop.row >= from.size())
		return;
	const HudLayout::Figure figure = from[drop.row];
	if (drop.to == shownList)
		HudLayout::Put(choice, figure, (int)drop.at);
	else if (!HudLayout::Remove(choice, figure))
		return;
	picked = figure;
	Keep();
}

// What is picked after either is the next one, for doing the same to several.
void HudPanel::Add(int row) {
	if (row < 0 || (size_t)row >= others.size())
		return;
	const HudLayout::Figure figure = others[row];
	picked = (size_t)row + 1 < others.size() ? others[row + 1] :
		row > 0 ? others[row - 1] : HudLayout::FigureCount;
	HudLayout::Put(choice, figure, (int)choice.size());
	Keep();
}

void HudPanel::Remove(int row) {
	if (row < 0 || (size_t)row >= choice.size() || !HudLayout::Remove(choice, choice[row]))
		return;
	picked = choice[(std::min)((size_t)row, choice.size() - 1)];
	Keep();
}

void HudPanel::Keep() {
	Session::SetHudChoice(view, choice);
	refreshedAt = 0;
}

void HudPanel::Refresh() {
	std::vector<ListRows::Row> shownNow, othersNow;
	for (HudLayout::Figure figure : choice)
		shownNow.push_back(RowOf({ HudLayout::NameOf(figure) }));
	others.clear();
	for (HudLayout::Figure figure : HudLayout::Others(choice)) {
		const ListRows::Row row = RowOf({ HudLayout::NameOf(figure), HudLayout::AboutOf(figure) });
		if (!search.empty() && ListRows::Matching({ row }, search).empty())
			continue;
		othersNow.push_back(row);
		others.push_back(figure);
	}
	RowLists::Push(shownList, shownRows, shownNow);
	RowLists::Push(otherList, otherRows, othersNow);

	// A view always shows something, so its last figure stays.
	const bool removable = choice.size() > 1;
	shownList->SetRowActionOffered(removable);
	shownList->SetDropsTo(removable ? std::vector<Listhook*>{ otherList } : std::vector<Listhook*>());

	status = others.empty() && !search.empty() ? "Nothing matches \"" + search + "\"" : "";
	preview->Show(HudLayout::Sections(view, choice, Session::HudFigures()), Session::HudStyleInUse());
}

// What is picked is read from the lists' own selections, which a click and the
// arrow keys change. Picking in one lets go of the other.
void HudPanel::ReadPick() {
	const int inShown = shownList->GetSelectedRow(), inOthers = otherList->GetSelectedRow();
	if (inShown != shownPick)
		picked = inShown >= 0 && (size_t)inShown < choice.size() ? choice[inShown] : HudLayout::FigureCount;
	else if (inOthers != otherPick)
		picked = inOthers >= 0 && (size_t)inOthers < others.size() ? others[inOthers] : HudLayout::FigureCount;
}

void HudPanel::ShowPick() {
	shownPick = PlaceOf(choice, picked);
	otherPick = PlaceOf(others, picked);
	if (shownList->GetSelectedRow() != shownPick)
		shownList->SetSelectedRow(shownPick);
	if (otherList->GetSelectedRow() != otherPick)
		otherList->SetSelectedRow(otherPick);
}

void HudPanel::OnDraw() {
	if (!IsActive())
		return;
	if (!measured)
		Measure();
	ReadPick();

	// The view is changed here, and by the hotkey, the wheel and the command.
	// Its figures are changed here, and by a reload or a revert of the settings.
	const HudLayout::View now = (HudLayout::View)*Session::HudViewInUse();
	const HudLayout::Choice held = Session::HudChoice(now);
	if (now != view || held != choice) {
		if (now != view)
			picked = HudLayout::FigureCount;
		view = now;
		choice = held;
		refreshedAt = 0;
	}
	position->SetEnabled(Session::IsEnabled());

	const unsigned long long tick = BHGetTickCount();
	if (refreshedAt == 0 || tick - refreshedAt >= kRefreshEveryMs) {
		refreshedAt = tick;
		Refresh();
	}
	// Giving a list rows lets go of what was selected in it.
	ShowPick();
	root->Resize(tab->GetXSize(), tab->GetYSize());
}
