#include "EditPage.h"
#include <algorithm>
#include <cstdlib>
#include "../../Common.h"
#include "../../StringUtil.h"
#include "../Tracking/RowLists.h"
#include "Race.h"
#include "RouteEdit.h"

using namespace Drawing;

namespace {
	// How often the route is read again. It changes under the page only when
	// its file is changed by another client, which need not show at once.
	const unsigned long long kRefreshEveryMs = 250;

	// Each part's top line is as tall as the run page's, so that the line under
	// it does not move as the two pages change places.
	const unsigned int kButtonHeight = Tokens::Size::ControlTall;
	const unsigned int kPartGap = Tokens::Space::XS;	// a part's top line to its list
	const unsigned int kTopPad = Tokens::Space::M;		// the title bar to each part's top line
	const unsigned int kBottomPad = Tokens::Space::S;	// the last line to the foot of the window
	const unsigned int kButtonGap = Tokens::Space::S;
	const unsigned int kMarkGap = Tokens::Space::M;		// a split to add, and what marks it

	// Rows are taken hold of, so there is more of them than of rows only read.
	const unsigned int kRowPadding = Tokens::Space::XS;

	// A list keeps a gutter for its scrollbar on its right, which already
	// stands between its rows and the line after it.
	const unsigned int kRuleGapBefore = Tokens::Space::XXS;
	const unsigned int kRuleGapAfter = Tokens::Space::M;

	// What a box is built at, before there is a window to ask how wide it is.
	const unsigned int kBoxSeed = 96;

	std::vector<ListColumn> SplitListColumns() {
		std::vector<ListColumn> columns(RaceRows::RouteSplitColumns);
		columns[RaceRows::RouteSplitName] = ListColumn("", 0, 1, 0, Tokens::Text::Action,
			Tokens::Text::Selected);
		return columns;
	}

	std::vector<ListColumn> ChoiceListColumns() {
		std::vector<ListColumn> columns(RaceRows::ChoiceColumns);
		columns[RaceRows::ChoiceName] = ListColumn("", 150, 1, 0, Tokens::Text::Action,
			Tokens::Text::Selected);
		columns[RaceRows::ChoiceMarkedBy] = ListColumn("", 60, 3, kMarkGap, Tokens::Text::Muted,
			Tokens::Text::Label);
		columns[RaceRows::ChoiceMarkedBy].carried = false;
		return columns;
	}

	Inputhook* AddBox(HookGroup* group, const char* placeholder) {
		Inputhook* box = new Inputhook(group, 0, 0, kBoxSeed, "");
		box->SetPlaceholder(placeholder);
		box->SetCompact(true);
		return box;
	}
}

EditPage::EditPage(HookGroup* group) : split(-1), choice(-1), splitPick(-1), choicePick(-1), done(false), doneClicked(false),
		hasRoute(false), editable(false), choicesMade(false), foldOwed(true), carries(false),
		refreshedAt(0), nameWasFocused(false), nameWanted(false), cancelName(false),
		escapeHeld(false), columnsGiven(false) {
	typedef Flexhook::Rule Rule;

	// Nothing is measured here: the lists' columns wait for the first draw,
	// which is on the thread allowed to ask the game how wide text is.
	root = new Flexhook(group, Flexhook::Row);
	root->SetPadding(UI_CONTENT_MARGIN, kTopPad, UI_CONTENT_MARGIN, kBottomPad);
	root->SetAlign(Flex::AlignStretch);

	// The route: its name in a box, over its splits.
	splits = root->Add(new Flexhook(root->GetContent(), Flexhook::Column), Rule::Fixed(kBoxSeed));
	splits->SetGap(kPartGap);
	Flexhook* nameLine = splits->Add(new Flexhook(splits->GetContent(), Flexhook::Row),
		Rule::Fixed(kButtonHeight));
	nameLine->SetAlign(Flex::AlignCenter);
	nameBox = nameLine->Add(AddBox(nameLine->GetContent(), "Route name"), Rule::Grow());
	nameBox->SetOnSubmit([this]() { nameSubmitted = true; });
	nameBox->SetSelectOnFocus(true);
	// What is in the box is the route's name, with the caret in it or not.
	nameBox->SetColor(Tokens::Text::Body);
	splitList = splits->Add(new Listhook(splits->GetContent(), 0, 0, 0, 0), Rule::Grow());
	splitList->SetRowPadding(kRowPadding);
	splitList->SetOnRowDropped([this](const ListDrop& drop) { SplitDropped(drop); });
	splitList->SetRowAction(Icons::Close, [this](int row) { RemoveSplit(row); });

	root->AddSpace(kRuleGapBefore);
	root->AddDivider();
	root->AddSpace(kRuleGapAfter);

	// The splits there are to add, under the box that narrows them, over the ways
	// back, which stand where the run page has its buttons.
	Flexhook* add = root->Add(new Flexhook(root->GetContent(), Flexhook::Column), Rule::Grow());
	add->SetGap(kPartGap);
	Flexhook* addLine = add->Add(new Flexhook(add->GetContent(), Flexhook::Row), Rule::Fixed(kButtonHeight));
	addLine->SetAlign(Flex::AlignCenter);
	Texthook* title = addLine->Add(new Texthook(addLine->GetContent(), 0, 0, "Available"),
		Rule::Grow());
	title->SetColor(Tokens::Text::Label);
	findBox = add->Add(AddBox(add->GetContent(), "Find a split, or type level 24"));
	choiceList = add->Add(new Listhook(add->GetContent(), 0, 0, 0, 0), Rule::Grow());
	choiceList->SetRowPadding(kRowPadding);
	choiceList->SetOnRowDropped([this](const ListDrop& drop) { AddChoice(drop.row, drop.at); });
	choiceList->SetRowAction(Icons::Plus, [this](int row) {
		AddChoice(row, (unsigned int)route.splits.size());
	});
	Flexhook* foot = add->Add(new Flexhook(add->GetContent(), Flexhook::Row), Rule::Fixed(kButtonHeight));
	foot->SetTextLine(TextInset(Tokens::Type::Body, kButtonHeight));
	foot->SetGap(kButtonGap);
	foot->AddSpace(0, 1);
	cancelButton = foot->Add(new Buttonhook(foot->GetContent(), 0, 0, kButtonHeight, "Cancel"));
	cancelButton->SetOnClick([this]() { cancelClicked = true; });
	doneButton = foot->Add(new Buttonhook(foot->GetContent(), 0, 0, kButtonHeight, "Done"));
	doneButton->SetVariant(Buttonhook::Primary);
	doneButton->SetOnClick([this]() { doneClicked = true; });
}

void EditPage::SetShown(bool show) {
	root->SetActive(show);
	refreshedAt = 0;
}

void EditPage::Begin(const std::string& id, bool made) {
	editing = id;
	hasBegan = hasEdits = false;
	split = choice = -1;
	done = false;
	doneClicked = false;
	cancelled = cancelClicked = false;
	cancelButton->SetActive(made);
	notice.clear();
	nameWanted = made;
	nameWasFocused = false;
	cancelName = false;
	if (!find.empty()) {
		findBox->SetText("%s", "");
		find.clear();
	}
	refreshedAt = 0;
}

void EditPage::Leave() {
	if (nameBox->IsFocused() || nameWasFocused)
		CommitName();
	DropName();
	findBox->SetFocused(false);
}

bool EditPage::TakeDone(bool& cancel) {
	const bool was = done;
	cancel = cancelled;
	done = cancelled = false;
	return was;
}

// Escape in either box lets go of it and leaves the window open, and in the
// name box gives up the name being typed. A box lets the key through, so it is
// held here from its press to its release.
//
// The arrows walk the list with the split that is picked, but for a name being
// typed.
bool EditPage::OnKey(bool up, BYTE key) {
	switch (key) {
		case VK_ESCAPE:
			if (!up && (nameBox->IsFocused() || findBox->IsFocused())) {
				escapeHeld = true;
				if (nameBox->IsFocused())
					cancelName = true;
				findBox->SetFocused(false);
				return true;
			}
			if (up && escapeHeld) {
				escapeHeld = false;
				return true;
			}
			return false;
		case VK_UP:
		case VK_DOWN:
		case VK_PRIOR:
		case VK_NEXT:
			if (nameBox->IsFocused() || Overlays::AnyTransient())
				return false;
			return (choice >= 0 || (split < 0 && findBox->IsFocused()) ? choiceList : splitList)->
				OnFocusKey(up, key);
		default:
			return false;
	}
}

void EditPage::Changed() {
	notice.clear();
	refreshedAt = 0;
}

void EditPage::DropName() {
	nameBox->SetFocused(false);
	nameWasFocused = false;
	nameWanted = false;
	cancelName = false;
	refreshedAt = 0;
}

// The name is kept on enter and on the caret leaving the box, wherever it goes.
void EditPage::TakeName() {
	if (cancelName) {
		DropName();
		return;
	}
	const bool submitted = nameSubmitted;
	nameSubmitted = false;
	const bool focused = nameBox->IsFocused();
	if (submitted || (nameWasFocused && !focused)) {
		CommitName();
		DropName();
		return;
	}
	nameWasFocused = focused;
}

void EditPage::CommitName() {
	const std::string typed = Trim(nameBox->GetText());
	if (!hasRoute || typed.empty() || typed == route.name)
		return;

	bool renamed = false;
	const std::string id = route.id;
	const bool written = Race::EditRoutes([&](std::vector<Splits::Route>& routes) {
		renamed = RouteEdit::Rename(routes, id, typed);
	});
	Changed();
	if (written && !renamed)
		notice = "Another route is called " + typed;
}

// The splits to add are narrowed as the box over them is typed in.
void EditPage::TakeFind() {
	const std::string typed = Trim(findBox->GetText());
	if (typed == find)
		return;
	find = typed;
	Changed();
}

// What is picked is read from the lists' own selections, which a click and the
// arrow keys change. Picking in one lets go of the other.
void EditPage::TakePicks() {
	const int inSplits = splitList->GetSelectedRow(), inChoices = choiceList->GetSelectedRow();
	if (inSplits != splitPick) {
		split = inSplits;
		choice = -1;
		Changed();
	} else if (inChoices != choicePick) {
		choice = inChoices;
		split = -1;
		Changed();
	}
}

void EditPage::TakeButtons() {
	if (cancelClicked) {
		cancelClicked = false;
		// The name being typed goes with the route.
		DropName();
		done = cancelled = true;
		return;
	}
	if (!doneClicked)
		return;
	doneClicked = false;
	Leave();
	done = true;
}

bool EditPage::EditRoute(const std::function<void(Splits::Route&)>& change) {
	bool made = false;
	const bool kept = Race::EditRoutes([&](std::vector<Splits::Route>& routes) {
		for (Splits::Route& each : routes) {
			if (each.id == editing && Splits::Write({ each }) == Splits::Write({ route })) {
				change(each);
				made = true;
			}
		}
	});
	Changed();
	if (kept && !made) {
		// The place picked may hold another split now.
		Pick(-1);
		notice = "This route was changed elsewhere. Try again";
	}
	return kept && made;
}

// A split carried within the route moves, and one carried out of it is removed.
void EditPage::SplitDropped(const ListDrop& drop) {
	if (drop.to != splitList) {
		RemoveSplit(drop.row);
		return;
	}
	if (!editable || drop.row < 0)
		return;
	if (EditRoute([&](Splits::Route& each) {
		RouteEdit::MoveSplit(each, (unsigned int)drop.row, drop.at);
	}))
		Pick((int)drop.at);
}

// What is picked after it is the next one, for removing several.
void EditPage::RemoveSplit(int row) {
	if (!editable || row < 0 || (size_t)row >= route.splits.size())
		return;
	if (EditRoute([&](Splits::Route& each) { RouteEdit::RemoveSplit(each, (unsigned int)row); }))
		Pick((std::min)(row, (int)route.splits.size() - 2));
}

void EditPage::AddChoice(int row, unsigned int at) {
	std::string what;
	if (!hasRoute || !editable || row < 0 || (size_t)row >= choiceRows.size() ||
			!ListRows::KeyRest(choiceRows[row].key, RaceRows::RouteKeys::kAdd, what))
		return;

	Splits::Split added;
	if (what == "level") {
		if (!RouteEdit::LevelSplit(find, added))
			return;
	} else {
		const size_t index = (size_t)atoi(what.c_str());
		if (index >= RouteEdit::Catalogue().size())
			return;
		added = RouteEdit::Catalogue()[index];
	}

	int place = -1;
	if (EditRoute([&](Splits::Route& each) { place = (int)RouteEdit::AddSplit(each, added, at); }))
		Pick(place);
}

void EditPage::Revert() {
	if (!hasBegan || !editable)
		return;
	DropName();
	Race::EditRoutes([&](std::vector<Splits::Route>& routes) {
		for (Splits::Route& each : routes) {
			if (each.id == editing)
				each = began;
		}
	});
	Changed();
	Pick(-1);
}

void EditPage::Pick(int newSplit) {
	split = newSplit;
	choice = -1;
}

void EditPage::Refresh() {
	bool found = false;
	Race::Read([&](const Race::View& view) {
		for (const Splits::Route& each : view.routes) {
			if (each.id == editing) {
				found = true;
				route = each;
			}
		}
		editable = view.editable;
		problem = view.routesProblem;
	});

	hasRoute = found;
	if (hasRoute && !hasBegan) {
		began = route;
		hasBegan = true;
	}
	hasEdits = hasRoute && Splits::Write({ route }) != Splits::Write({ began });
	if (!hasRoute) {
		// The route has gone from under the page, which has nothing left to change.
		route = Splits::Route();
		split = -1;
		done = true;
	}
	if (split >= (int)route.splits.size())
		split = -1;

	cancelButton->SetEnabled(editable);

	const bool canCarry = hasRoute && editable;
	if (canCarry != carries) {
		carries = canCarry;
		splitList->SetDrops(carries ? Listhook::DropsInOrder : Listhook::DropsNothing);
		choiceList->SetDrops(carries ? Listhook::DropsAnywhere : Listhook::DropsNothing);
		splitList->SetRowActionOffered(carries);
		choiceList->SetRowActionOffered(carries);
	}
	RowLists::Push(splitList, splitRows, RaceRows::RouteSplits(route));
	RefreshChoices();
}

// The splits there are to add are the same until what is typed over them changes.
void EditPage::RefreshChoices() {
	if (choicesMade && find == choicesFor)
		return;
	choicesMade = true;
	choicesFor = find;

	// A search shows what it found, under whichever difficulty that is.
	choiceList->SetFoldingSuspended(!find.empty());
	if (RowLists::Push(choiceList, choiceRows, RaceRows::SplitChoices(find))) {
		choiceList->SetScrollTop(0);
		choice = -1;
	}

	// Once, the first time they are listed whole: three difficulties of the same
	// splits open at once is a long way to scroll for the two played least.
	if (foldOwed && find.empty()) {
		foldOwed = false;
		bool first = true;
		for (size_t i = 0; i < choiceRows.size(); i++) {
			if (!choiceRows[i].heading)
				continue;
			if (!first)
				choiceList->SetGroupFolded((int)i, true);
			first = false;
		}
	}
}

// What each part says of the route as it was last read.
void EditPage::UpdateTexts() {
	// The name is the route's until the caret is in it.
	if (!nameBox->IsFocused() && nameBox->GetText() != route.name) {
		nameBox->SetText("%s", route.name.c_str());
		nameBox->SetTextPos(0);
		nameBox->ResetSelection();
		nameBox->SetCursorPosition((unsigned int)route.name.length());
	}
	if (nameWanted && hasRoute) {
		nameWanted = false;
		nameBox->SetFocused(true);
		nameBox->SelectAll();
		nameWasFocused = true;
	}

	if (!problem.empty()) {
		status = problem;
	} else if (!notice.empty()) {
		status = notice;
	} else if (!find.empty()) {
		size_t matching = 0;
		for (const RaceRows::Row& row : choiceRows) {
			if (!row.heading)
				matching++;
		}
		status = (matching == 0 ? "No split matches \"" :
			std::to_string(matching) + (matching == 1 ? " split matches \"" : " splits match \"")) +
			find + "\"";
	} else {
		status.clear();
	}
}

// Giving a list rows lets go of what was selected in it.
void EditPage::KeepPicks() {
	splitPick = split;
	choicePick = choice;
	if (splitList->GetSelectedRow() != splitPick)
		splitList->SetSelectedRow(splitPick);
	if (choiceList->GetSelectedRow() != choicePick)
		choiceList->SetSelectedRow(choicePick);
}

void EditPage::Draw(unsigned int width, unsigned int height, unsigned int splitsWidth) {
	if (!columnsGiven) {
		splitList->SetColumns(SplitListColumns());
		choiceList->SetColumns(ChoiceListColumns());
		splitList->SetDropsTo({ choiceList });
		choiceList->SetDropsTo({ splitList });
		columnsGiven = true;
	}
	TakeName();
	TakeFind();
	TakePicks();
	TakeButtons();

	const unsigned long long tick = BHGetTickCount();
	const bool due = refreshedAt == 0 || tick - refreshedAt >= kRefreshEveryMs;
	if (due) {
		refreshedAt = tick;
		Refresh();
	}
	if (due)
		UpdateTexts();
	root->SetRule(splits, Flexhook::Rule::Fixed(splitsWidth));
	root->Resize(width, height);
	KeepPicks();
}
