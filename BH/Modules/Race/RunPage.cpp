#include "RunPage.h"
#include <algorithm>
#include "../../Common.h"
#include "../Tracking/RowLists.h"
#include "Race.h"
#include "RouteEdit.h"

using namespace Drawing;

namespace {
	// How often the routes and the run are read again. The fastest figure is a
	// clock showing seconds.
	const unsigned long long kRefreshEveryMs = 250;

	// Each part's top and bottom lines are as tall as the buttons, so that the
	// two lists are level.
	const unsigned int kButtonHeight = Tokens::Size::ControlTall;
	const unsigned int kButtonGap = Tokens::Space::S;	// one button to the next, and the least from the box to them
	const unsigned int kPartGap = Tokens::Space::XS;	// a part's top line to its list, and the list to what is under it
	const unsigned int kTopPad = Tokens::Space::M;		// the title bar to each part's top line
	const unsigned int kBottomPad = Tokens::Space::S;	// the last line to the foot of the window
	const unsigned int kActionGap = Tokens::Space::M;	// between two actions on a line
	const unsigned int kNoteGap = 6;		// a route's name to what is said after it
	const unsigned int kRowPad = 6;			// what is said after a name to the band's end
	const unsigned int kColumnGap = Tokens::Space::M;

	// A list keeps a gutter for its scrollbar on its right, which already
	// stands between its rows and the rule after it.
	const unsigned int kRuleGapBefore = Tokens::Space::XXS;
	const unsigned int kRuleGapAfter = Tokens::Space::M;
	const unsigned int kRuleSpan = kRuleGapBefore + 1 + kRuleGapAfter;

	// The routes are as wide as their names, and the route picked has the rest.
	const unsigned int kRoutesMin = 130;
	const unsigned int kRoutesMax = 200;
	const unsigned int kDetailMin = 432;
	const unsigned int kMinHeight = 230;

	unsigned int Within(unsigned int value, unsigned int least, unsigned int most) {
		return (std::max)(least, (std::min)(value, most));
	}

	unsigned int WidthOf(const std::string& text) {
		return (unsigned int)Texthook::GetTextSize(text, Tokens::Type::Body).x;
	}

	// Gold is what can be clicked, and white on a band is the one picked, as in
	// the Forge.
	std::vector<ListColumn> RouteListColumns() {
		std::vector<ListColumn> columns(RaceRows::RouteColumns);
		columns[RaceRows::RouteName] = ListColumn("", 0, 1, 0, Tokens::Text::Action,
			Tokens::Text::Selected);
		columns[RaceRows::RouteNote] = ListColumn("", 0, 0, kNoteGap, Tokens::Text::Muted,
			Tokens::Text::Label, true);
		return columns;
	}

	std::vector<ListColumn> TableColumns() {
		std::vector<ListColumn> columns(RaceRows::SplitColumns);
		// The figures spread with the names, so that in a wide window a split's
		// are not all at the far side from its name.
		columns[RaceRows::SplitName] = ListColumn("", 120, 3, 0, Tokens::Text::Body);
		columns[RaceRows::SplitTime] = ListColumn("Time", 50, 1, kColumnGap, Tokens::Text::Body);
		columns[RaceRows::SplitDelta] = ListColumn("+/-", 46, 1, kColumnGap, Tokens::Text::Muted);
		columns[RaceRows::SplitBest] = ListColumn("Best run", 56, 1, kColumnGap, Tokens::Text::Muted);
		columns[RaceRows::SplitSegment] = ListColumn("Best split", 60, 1, kColumnGap, Tokens::Text::Muted);
		columns[RaceRows::SplitLevel] = ListColumn("Level", 34, 0, kColumnGap, Tokens::Text::Muted);
		return columns;
	}
}

RunPage::RunPage(HookGroup* group) : shown(true), deleting(false), hasRoute(false),
		editable(false), routeCount(0), presetsMissing(false), pickedRow(-1), autoTicked(false),
		autoClicked(false), asked(ActNone), refreshedAt(0), wantsEdit(false), wantsMade(false),
		columnsGiven(false), routesWidth(kRoutesMin) {
	for (int action = 0; action < ActCount; action++)
		actions[action] = NULL;
	// On the screen rather than in the window, which it is drawn over.
	confirm = new Dialoghook(InGame);

	typedef Flexhook::Rule Rule;

	// Nothing is measured here: the lists' columns wait for the first draw,
	// which is on the thread allowed to ask the game how wide text is.
	root = new Flexhook(group, Flexhook::Row);
	root->SetPadding(UI_CONTENT_MARGIN, kTopPad, UI_CONTENT_MARGIN, kBottomPad);
	root->SetAlign(Flex::AlignStretch);

	// The routes, over what is done to the list of them. Putting the presets
	// back is offered on a line of its own, only while one is missing.
	routes = root->Add(new Flexhook(root->GetContent(), Flexhook::Column), Rule::Fixed(routesWidth));
	routes->SetGap(kPartGap);
	Flexhook* routesHead = routes->Add(new Flexhook(routes->GetContent(), Flexhook::Row),
		Rule::Fixed(kButtonHeight));
	routesHead->SetAlign(Flex::AlignCenter);
	routesTitle = routesHead->Add(AddText(routesHead->GetContent(), Tokens::Text::Label, "Routes"));
	routeList = routes->Add(new Listhook(routes->GetContent(), 0, 0, 0, 0), Rule::Grow());
	Flexhook* routeActions = routes->Add(new Flexhook(routes->GetContent(), Flexhook::Row),
		Rule::Fixed(kButtonHeight));
	routeActions->SetTextLine(TextInset(Tokens::Type::Body, kButtonHeight));
	routeActions->SetGap(kActionGap);
	AddAction(routeActions, ActNew, "New");
	AddAction(routeActions, ActCopy, "Copy");
	AddAction(routeActions, ActEdit, "Edit");
	AddAction(routeActions, ActDelete, "Delete");
	AddAction(routes, ActRestore, "Restore presets");

	// A list keeps a gutter for its scrollbar on its right, which already
	// stands between its rows and the line after it.
	root->AddSpace(kRuleGapBefore);
	root->AddDivider();
	root->AddSpace(kRuleGapAfter);

	// The route picked: its name over its splits. Under them, the box that
	// starts a run by itself, and the buttons against the far edge.
	Flexhook* detail = root->Add(new Flexhook(root->GetContent(), Flexhook::Column),
		Rule::Grow(1, kDetailMin));
	detail->SetGap(kPartGap);
	Flexhook* head = detail->Add(new Flexhook(detail->GetContent(), Flexhook::Row),
		Rule::Fixed(kButtonHeight));
	head->SetAlign(Flex::AlignCenter);
	routeName = head->Add(AddText(head->GetContent(), Tokens::Text::Body, ""), Rule::Grow());
	routeName->SetFitted(true);
	table = detail->Add(new Listhook(detail->GetContent(), 0, 0, 0, 0), Rule::Grow());
	Flexhook* foot = detail->Add(new Flexhook(detail->GetContent(), Flexhook::Row),
		Rule::Fixed(kButtonHeight));
	foot->SetTextLine(TextInset(Tokens::Type::Body, kButtonHeight));
	autoBox = foot->Add(new Checkhook(foot->GetContent(), 0, 0, &autoTicked,
		"Start a run with a new character"));
	// The box has already turned itself over by the time it says it was clicked.
	autoBox->SetOnClick([this]() { autoClicked = true; });
	foot->AddSpace(kButtonGap, 1);
	position = foot->Add(new Buttonhook(foot->GetContent(), 0, 0, kButtonHeight,
		std::string("Position HUD")));
	position->SetOnClick([]() { Race::RequestHudPlacing(true); });
	foot->AddSpace(kButtonGap);
	stop = foot->Add(new Buttonhook(foot->GetContent(), 0, 0, kButtonHeight, "Stop"));
	stop->SetOnClick([this]() { Race::RequestRun(Race::RunStop); Changed(); });
	foot->AddSpace(kButtonGap);
	// Starting a run is what the page is for.
	start = foot->Add(new Buttonhook(foot->GetContent(), 0, 0, kButtonHeight, "Start"));
	start->SetVariant(Buttonhook::Primary);
	start->SetOnClick([this]() { Race::RequestRun(Race::RunStart); Changed(); });
}

RunPage::~RunPage() {
	delete confirm;
}

Texthook* RunPage::AddText(HookGroup* group, TextColor color, const char* text) {
	Texthook* hook = new Texthook(group, 0, 0, "%s", text);
	hook->SetColor(color);
	return hook;
}

void RunPage::AddAction(Flexhook* line, Action action, const char* text) {
	Texthook* hook = line->Add(AddText(line->GetContent(), Tokens::Text::Action, text));
	hook->SetHoverColor(Tokens::Text::ActionHover);
	// Noted here and done as the page next draws, which is where the route is read.
	hook->SetOnClick([this, action]() { asked = action; });
	actions[action] = hook;
}

unsigned int RunPage::MinWidth() {
	return 2 * UI_CONTENT_MARGIN + kRoutesMax + kRuleSpan + kDetailMin;
}

unsigned int RunPage::MinHeight() {
	return kMinHeight;
}

void RunPage::SetShown(bool show) {
	shown = show;
	root->SetActive(show);
	deleting = false;
	notice.clear();
	refreshedAt = 0;
}

bool RunPage::TakeEdit(std::string& id, bool& made) {
	if (!wantsEdit)
		return false;
	wantsEdit = false;
	id = route.id;
	made = wantsMade;
	return hasRoute;
}

void RunPage::CancelMade() {
	const std::string id = madeId;
	if (Race::EditRoutes([&](std::vector<Splits::Route>& routes) { RouteEdit::Remove(routes, id); }))
		Race::PickRoute(pickedBefore);
	Changed();
}

void RunPage::Changed() {
	deleting = false;
	notice.clear();
	refreshedAt = 0;
}

// A click on a route picks it, and the route picked is the one runs are timed
// on. What is picked is read from the list's own selection.
void RunPage::TakePicks() {
	const int row = routeList->GetSelectedRow();
	std::string id;
	if (row >= 0 && (size_t)row < routeRows.size() &&
			ListRows::KeyRest(routeRows[row].key, RaceRows::RouteKeys::kEdit, id) &&
			id != route.id) {
		Race::PickRoute(id);
		Changed();
	}

	// The splits are read and not picked: nothing stays lit behind a click.
	if (table->GetSelectedRow() >= 0)
		table->ClearSelection();
}

void RunPage::TakeAuto() {
	if (!autoClicked)
		return;
	autoClicked = false;
	Race::SetAutoStart(autoTicked);
	Changed();
}

void RunPage::TakeAction() {
	const int action = asked;
	asked = ActNone;
	if (action == ActNone)
		return;

	// Deleting is asked about in a dialog, and its answer comes back here as
	// the same action with the asking done.
	const bool confirming = deleting;
	Changed();
	if (action == ActDelete && !confirming) {
		confirm->Ask("Delete route", "Delete " + route.name + "? This cannot be undone.", "Delete",
			true, [this]() { deleting = true; asked = ActDelete; });
		return;
	}
	if (action == ActEdit) {
		wantsEdit = hasRoute;
		wantsMade = false;
		return;
	}

	const std::string id = route.id;
	std::string made;
	Race::EditRoutes([&](std::vector<Splits::Route>& routes) {
		const Splits::Route* found = NULL;
		for (const Splits::Route& each : routes) {
			if (each.id == id)
				found = &each;
		}

		if (action == ActNew) {
			made = RouteEdit::Add(routes, NULL);
		} else if (action == ActRestore) {
			RouteEdit::Restore(routes);
		} else if (!found) {
			return;
		} else if (action == ActCopy) {
			const Splits::Route original = *found;
			made = RouteEdit::Add(routes, &original);
		} else if (action == ActDelete && routes.size() > 1) {
			RouteEdit::Remove(routes, id);
		}
	});

	// A route just made is picked, and goes straight to having its name typed.
	if (!made.empty() && Race::PickRoute(made)) {
		madeId = made;
		pickedBefore = id;
		Refresh();
		wantsEdit = hasRoute;
		wantsMade = true;
	}
}

void RunPage::Refresh() {
	std::vector<RaceRows::Row> routesNow, tableNow;
	bool found = false, enabled = false, canStart = false, canStop = false, here = false;
	std::string elsewhere, problem;
	RunStore::Clock clock = RunStore::RealTime;

	Race::Read([&](const Race::View& view) {
		const Splits::Route* picked = NULL;
		for (const Splits::Route& each : view.routes) {
			if (each.id == view.route)
				picked = &each;
		}
		if (picked) {
			found = true;
			route = *picked;
		}

		const RunModel::Run* going = view.model.ActiveRun();
		routesNow = RaceRows::RouteList(view.routes, going ? going->route : std::string());
		tableNow = RaceRows::Runs(view.model, { picked, &view.bests, view.clock, view.now,
			view.classId, view.hardcore });

		enabled = view.enabled;
		editable = view.editable;
		problem = view.routesProblem;
		routeCount = view.routes.size();
		autoTicked = view.autoStart;
		clock = view.clock;
		canStart = view.inGame && picked && !picked->splits.empty();
		canStop = going != NULL;
		here = going && picked && going->route == picked->id;
		if (going && !here)
			elsewhere = going->name;

		std::string ids;
		for (const Splits::Route& each : view.routes)
			ids += each.id + '\n';
		if (ids != routeIds) {
			routeIds = ids;
			presetsMissing = RouteEdit::PresetsMissing(view.routes);
		}
	});

	hasRoute = found;
	if (!hasRoute) {
		route = Splits::Route();
		editable = false;
	}

	if (RowLists::Push(routeList, routeRows, routesNow))
		MeasureRoutes();
	pickedRow = -1;
	for (size_t i = 0; i < routeRows.size(); i++) {
		if (routeRows[i].key == RaceRows::RouteKeys::kEdit + route.id)
			pickedRow = (int)i;
	}
	RowLists::Push(table, tableRows, tableNow);

	start->SetEnabled(canStart);
	stop->SetEnabled(canStop);
	position->SetEnabled(enabled);

	if (!enabled)
		status = "The race timer is off. It is turned on under Race in the settings";
	else if (!notice.empty())
		status = notice;
	else if (!problem.empty())
		status = problem;
	else if (!hasRoute)
		status = "No routes";
	else if (here)
		status = std::string("Run clock: ") + (clock == RunStore::RealTime ? "real time" : "time in game");
	else if (!elsewhere.empty())
		status = "A run on " + elsewhere + " is being timed";
	else if (route.splits.empty())
		status = "This route has no splits yet";
	else
		status.clear();
}

void RunPage::MeasureRoutes() {
	// Room for the note is kept beside every route, whichever has it: a run
	// starting would otherwise move everything right of the routes.
	const unsigned int note = kNoteGap + WidthOf(RaceRows::kRunningNote);
	unsigned int widest = 0;
	for (const RaceRows::Row& row : routeRows)
		widest = (std::max)(widest, WidthOf(row.cells[RaceRows::RouteName]) + note);
	const unsigned int wanted = Within(routeList->GetWidthFor(widest + kRowPad),
		kRoutesMin, kRoutesMax);
	if (wanted != routesWidth) {
		routesWidth = wanted;
		root->SetRule(routes, Flexhook::Rule::Fixed(routesWidth));
	}
}

void RunPage::UpdateTexts() {
	actions[ActNew]->SetEnabled(editable);
	actions[ActCopy]->SetEnabled(editable && hasRoute);
	actions[ActEdit]->SetEnabled(editable && hasRoute);
	actions[ActDelete]->SetEnabled(editable && hasRoute && routeCount > 1);
	actions[ActRestore]->SetActive(presetsMissing);
	actions[ActRestore]->SetEnabled(editable);

	routeName->SetText("%s", route.name.c_str());
}

// Giving a list rows lets go of what was selected in it, and so does a click
// on the route picked, which is not something to let go of.
void RunPage::KeepPicks() {
	if (routeList->GetSelectedRow() != pickedRow)
		routeList->SetSelectedRow(pickedRow);
}

void RunPage::Draw(unsigned int width, unsigned int height) {
	if (!columnsGiven) {
		routeList->SetColumns(RouteListColumns());
		table->SetColumns(TableColumns());
		columnsGiven = true;
	}
	TakePicks();
	TakeAction();
	TakeAuto();

	const unsigned long long tick = BHGetTickCount();
	const bool due = refreshedAt == 0 || tick - refreshedAt >= kRefreshEveryMs;
	if (due) {
		refreshedAt = tick;
		Refresh();
	}
	if (due)
		UpdateTexts();
	root->Resize(width, height);
	KeepPicks();
}
