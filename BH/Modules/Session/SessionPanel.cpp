#include "SessionPanel.h"
#include <algorithm>
#include <ctime>
#include "../../Common.h"
#include "../../Drawing/GroupStyle.h"
#include "../../Drawing/Molecules/Tabhook/Tabhook.h"
#include "../../StringUtil.h"
#include "../Tracking/PlayFormat.h"
#include "../Tracking/RowLists.h"

using namespace Drawing;
using SessionRows::Row;

namespace {
	// How often the sessions and the one picked are read again. The fastest
	// figure is a clock showing seconds.
	const unsigned long long kRefreshEveryMs = 250;

	// Each part opens with a row as tall as the strip of tabs, its text as far
	// down as a tab's. The tabs are next on the right, and the sessions start
	// on the left with their first row's text level with the tabs'.
	const int kHeadHeight = TAB_STRIP_HEIGHT;
	const int kHeadText = TAB_LABEL_TOP;
	const int kPartGap = Tokens::Space::XS;		// one thing to the next down a part
	const int kSideGap = Tokens::Space::S;		// the box to the sessions
	const int kSideRowPadding = Tokens::Space::XS;
	const int kBottomPad = Tokens::Space::XS;	// the lists to the foot of the window
	const int kHeadGap = Tokens::Space::M;		// whose a session was, when it began, and the button
	const int kColumnGap = Tokens::Space::M;
	const int kFigureGap = Tokens::Space::S;	// where a table has many columns to fit
	const int kSideColumnGap = Tokens::Space::M;
	const int kSideRowEnd = Tokens::Space::S;	// a name to the end of the band behind its row

	// A list keeps a gutter for its scrollbar on its right, which already
	// stands between its rows and the rule after it.
	const int kRuleGapBefore = Tokens::Space::XXS;
	const int kRuleGapAfter = Tokens::Space::M;
	const int kRuleSpan = kRuleGapBefore + 1 + kRuleGapAfter;

	// The sessions are as wide as they and what is under them ask, and the one
	// picked has the rest.
	const unsigned int kSideMin = 170;
	const unsigned int kSideMax = 210;
	const unsigned int kDetailMin = 440;
	const unsigned int kMinHeight = 220;

	// The overview's two parts stand side by side where the session picked is
	// wide enough for both, and one after the other where it is not.
	const int kPlayMin = 220;
	const int kExperienceMin = 272;
	const int kPlayNames = 84;
	const int kExperienceNames = 120;

	const char* const kTabLabels[] = { "Overview", "Games", "Kills", "Drops" };

	unsigned int WidthOf(const std::string& text) {
		return (unsigned int)Texthook::GetTextSize(text, Tokens::Type::Body).x;
	}

	// "27 Nov 21:14": the session being played may be of another day too.
	std::string DayAndTime(long long epochSeconds) {
		if (epochSeconds <= 0)
			return std::string();
		const time_t moment = (time_t)epochSeconds;
		std::tm local = {};
		localtime_s(&local, &moment);
		char text[32];
		strftime(text, sizeof(text), "%#d %b %H:%M", &local);
		return text;
	}

	// Gold is what can be clicked, and white on a band is the one picked, as in
	// the race window.
	std::vector<ListColumn> SideColumns(unsigned int inset, unsigned int startedWidth) {
		std::vector<ListColumn> columns(SessionRows::SessionColumns);
		columns[SessionRows::SessionStarted] = ListColumn("", startedWidth, 0, inset,
			Tokens::Text::Action, Tokens::Text::Selected);
		columns[SessionRows::SessionCharacter] = ListColumn("", 0, 1, kSideColumnGap,
			Tokens::Text::Value, Tokens::Text::Selected);
		return columns;
	}

	std::vector<ListColumn> OverviewColumns(unsigned int names) {
		return {
			ListColumn("", names, 0, 0, Tokens::Text::Muted),
			ListColumn("", 0, 1, kColumnGap, Tokens::Text::Body),
		};
	}

	std::vector<ListColumn> GamesColumns() {
		std::vector<ListColumn> columns(SessionRows::GameColumns);
		columns[SessionRows::GameNumber] = ListColumn("#", 22, 0, 0, Tokens::Text::Muted);
		columns[SessionRows::GameName] = ListColumn("Game", 90, 2, kColumnGap, Tokens::Text::Body);
		columns[SessionRows::GameLength] = ListColumn("Length", 50, 0, kColumnGap, Tokens::Text::Body);
		columns[SessionRows::GameExperience] = ListColumn("Experience", 80, 1, kColumnGap, Tokens::Text::Body);
		columns[SessionRows::GameRate] = ListColumn("Per second", 70, 0, kColumnGap, Tokens::Text::Body);
		columns[SessionRows::GameLevel] = ListColumn("Level", 50, 0, kColumnGap, Tokens::Text::Body);
		return columns;
	}

	std::vector<ListColumn> KillsColumns() {
		std::vector<ListColumn> columns(SessionRows::KillColumns);
		// The two columns of names share what the figures leave: an area's name
		// in the first, and in the last the area a unique monster died in. The
		// first has room for "The Worldstone Keep Level 3" in a window of the size
		// it opens at, however wide the sessions are: cut, it could be any level.
		columns[SessionRows::KillName] = ListColumn("", 145, 2, 0, Tokens::Text::Body);
		columns[SessionRows::KillTotal] = ListColumn("Kills", 40, 0, kFigureGap, Tokens::Text::Body);
		columns[SessionRows::KillChampions] = ListColumn("Champ", 44, 0, kFigureGap, Tokens::Text::Body);
		columns[SessionRows::KillUniques] = ListColumn("Unique", 44, 0, kFigureGap, Tokens::Text::Body);
		columns[SessionRows::KillTime] = ListColumn("Time", 44, 0, kFigureGap, Tokens::Text::Body);
		columns[SessionRows::KillDetail] = ListColumn("", 82, 3, kFigureGap, Tokens::Text::Muted);
		return columns;
	}

	std::vector<ListColumn> DropsColumns() {
		std::vector<ListColumn> columns(SessionRows::DropColumns);
		columns[SessionRows::DropTime] = ListColumn("Time", 46, 0, 0, Tokens::Text::Muted);
		columns[SessionRows::DropItem] = ListColumn("Item", 140, 2, kColumnGap, Tokens::Text::Body);
		columns[SessionRows::DropArea] = ListColumn("Area", 110, 1, kColumnGap, Tokens::Text::Muted);
		columns[SessionRows::DropGame] = ListColumn("Game", 34, 0, kColumnGap, Tokens::Text::Muted);
		columns[SessionRows::DropPing] = ListColumn("Tier", 26, 0, kColumnGap, Tokens::Text::Muted);
		return columns;
	}

	std::string Counted(unsigned long long count, const char* one, const char* many) {
		return PlayFormat::Count((long long)count) + " " + (count == 1 ? one : many);
	}

	// What a tab's rows come to, for the footer.
	std::string GamesStatus(const Session::View& view) {
		return Counted(view.model.Games().size(), "game", "games") + ", " +
			PlayFormat::ShortClock(view.model.PlayedMs(view.now)) + " played";
	}

	std::string KillsStatus(const Session::View& view) {
		unsigned int areas = 0;
		for (const auto& area : view.model.Areas()) {
			if (area.second.kills.Total() > 0)
				areas++;
		}
		return Counted(view.model.KillTotals().Total(), "kill", "kills") + " in " +
			Counted(areas, "area", "areas");
	}
}

SessionPanel::SessionPanel(UI* ui) : UIPanel("Sessions", ui), window(ui), showing(TabOverview),
		hasSession(false), pickedRow(-1), lit(-1), revealPick(false), overviewSplit(true),
		wantsNew(false), columnsGiven(false), sideWidth(kSideMin), sideInset(0),
		startedWidth(0), sessionsWidth(0), refreshedAt(0) {
	// On the screen rather than in the window, which it is drawn over.
	confirm = new Dialoghook(ui->GetVisibility());

	typedef Flexhook::Rule Rule;

	// Text that gives way where its row runs short.
	Rule cut;
	cut.shrink = 1;
	cut.least = 0;

	// Nothing is measured here: the lists' columns wait for the first draw,
	// which is on the thread allowed to ask the game how wide text is.
	root = new Flexhook(tab, Flexhook::Row);
	root->SetPadding(UI_CONTENT_MARGIN, 0, UI_CONTENT_MARGIN, kBottomPad);
	root->SetAlign(Flex::AlignStretch);

	// The sessions, under the box that narrows them, which ends where their
	// rows do.
	sidePane = root->Add(new Flexhook(root->GetContent(), Flexhook::Column), Rule::Fixed((int)sideWidth));
	Flexhook* filterRow = sidePane->Add(new Flexhook(sidePane->GetContent(), Flexhook::Row),
		Rule::Fixed(kHeadHeight));
	filterRow->SetTextLine(kHeadText);
	filterBox = filterRow->Add(new Inputhook(filterRow->GetContent(), 0, 0, 0, ""), Rule::Grow());
	filterBox->SetPlaceholder("Character or date");
	filterBox->SetSelectOnFocus(true);
	sidePane->AddSpace(kSideGap);
	Flexhook* sideRoom = sidePane->Add(new Flexhook(sidePane->GetContent(), Flexhook::Stack), Rule::Grow());
	sideList = sideRoom->Add(new Listhook(sideRoom->GetContent(), 0, 0, 0, 0));
	sideList->SetRowPadding(kSideRowPadding);
	// The session being played is under no heading, and those that are over
	// start where it does.
	sideList->SetGroupIndent(0);
	sideHint = sideRoom->Add(new Emptyhook(sideRoom->GetContent(), 0, 0, "No past session matches"));
	sideHint->SetActive(false);
	filterRow->SetPadding(0, 0, (int)sideList->GetGutterWidth(), 0);
	sidePane->AddSpace(kSideGap);
	Flexhook* keptRow = sidePane->Add(new Flexhook(sidePane->GetContent(), Flexhook::Row));
	keptRow->SetPadding(0, 0, (int)sideList->GetGutterWidth(), 0);
	keptRow->SetGap(kSideColumnGap);
	keptLabel = keptRow->Add(new Texthook(keptRow->GetContent(), 0, 0, "Sessions kept"));
	keptLabel->SetColor(Tokens::Text::Label);
	keptBox = keptRow->Add(new Combohook(keptRow->GetContent(), 0, 0, 0, Session::KeptInUse(),
		SessionRows::KeepNames()), Rule::Grow());
	keptBox->SetOptionValues(SessionIndex::KeepChoices());
	sidePane->AddSpace(kSideGap);
	Flexhook* savedRow = sidePane->Add(new Flexhook(sidePane->GetContent(), Flexhook::Row));
	savedRow->SetPadding(0, 0, (int)sideList->GetGutterWidth(), 0);
	saved = savedRow->Add(new Texthook(savedRow->GetContent(), 0, 0, ""), cut);
	saved->SetFitted(true);

	root->AddSpace(kRuleGapBefore);
	root->AddDivider();
	root->AddSpace(kRuleGapAfter);

	// The session picked: whose it was, cut to what the rest of the row leaves
	// it, and when it began.
	Flexhook* detail = root->Add(new Flexhook(root->GetContent(), Flexhook::Column),
		Rule::Grow(1, kDetailMin));
	detail->SetGap(kPartGap);
	head = detail->Add(new Flexhook(detail->GetContent(), Flexhook::Row), Rule::Fixed(kHeadHeight));
	head->SetTextLine(kHeadText);
	who = head->Add(new Texthook(head->GetContent(), 0, 0, ""), cut);
	who->SetColor(Tokens::Text::Body);
	who->SetFitted(true);
	head->AddSpace(kHeadGap);
	began = head->Add(new Texthook(head->GetContent(), 0, 0, ""));
	began->SetColor(Tokens::Text::Muted);
	head->AddSpace(kHeadGap, 1);
	newSession = head->Add(new Buttonhook(head->GetContent(), 0, 0, Tokens::Size::ControlTall,
		std::string("New session")));
	// Asked about as the panel next draws, which is where text can be measured.
	newSession->SetOnClick([this]() { wantsNew = true; });

	tabs = detail->Add(new Tabhook(detail->GetContent(), 0, 0,
		std::vector<std::string>(kTabLabels, kTabLabels + TabCount)));
	tabs->SetOnPicked([this](unsigned int picked) { ShowTab(picked); });

	for (int each = 0; each < TabCount; each++) {
		pages[each] = detail->Add(new Flexhook(detail->GetContent(), Flexhook::Row), Rule::Grow());
		pages[each]->SetAlign(Flex::AlignStretch);
		pages[each]->SetGap(kColumnGap);
		tables[each].list = pages[each]->Add(new Listhook(pages[each]->GetContent(), 0, 0, 0, 0),
			Rule::Grow(1, each == TabOverview ? kPlayMin : 0));
	}
	experience.list = pages[TabOverview]->Add(
		new Listhook(pages[TabOverview]->GetContent(), 0, 0, 0, 0), Rule::Grow(1, kExperienceMin));
	hint = detail->Add(new Emptyhook(detail->GetContent(), 0, 0, ""), Rule::Grow());
	ShowTab(TabOverview);
}

SessionPanel::~SessionPanel() {
	delete confirm;
}

unsigned int SessionPanel::GetMinWidth() {
	return 2 * UI_CONTENT_MARGIN + kSideMax + kRuleSpan + kDetailMin;
}

unsigned int SessionPanel::GetMinHeight() {
	return kMinHeight;
}

std::string SessionPanel::GetSearchPlaceholder() {
	switch (showing) {
		case TabGames:	return "Search games by name";
		case TabKills:	return "Search by area or monster";
		case TabDrops:	return "Search drops by item or area";
		default:		return "Search the overview";
	}
}

void SessionPanel::ShowTab(unsigned int picked) {
	showing = (Tab)picked;
	tabs->SetSelected(picked);
	window->SetSearchPlaceholder(GetSearchPlaceholder());
	refreshedAt = 0;
}

void SessionPanel::Search(const std::string& text) {
	if (text == search)
		return;
	search = text;
	ToTop();
	refreshedAt = 0;
}

void SessionPanel::ToTop() {
	for (Table& table : tables)
		table.list->SetScrollTop(0);
	experience.list->SetScrollTop(0);
}

void SessionPanel::OnOpen() {
	revealPick = true;
	refreshedAt = 0;
}

// A window opened again is opened on every session there is, and the window
// empties its own box without saying so.
void SessionPanel::OnClose() {
	confirm->Close();
	wantsNew = false;
	filterBox->Clear();
	filterBox->SetFocused(false);
	search.clear();
}

// The arrows walk the sessions wherever in the window the keyboard is, but for
// a control that has a use for them itself. One in a text box goes on typing,
// where up and down are of no use to it.
bool SessionPanel::OnKey(bool up, BYTE key) {
	if (Overlays::AnyTransient())
		return false;
	const bool typing = Inputhook::current != NULL;
	switch (key) {
		case VK_UP:
		case VK_DOWN:
		case VK_PRIOR:
		case VK_NEXT:
			return sideList->OnFocusKey(up, key);
		case VK_HOME:
		case VK_END:
			return !typing && sideList->OnFocusKey(up, key);

		// Left folds the past sessions away from one of them, and right opens
		// them again.
		case VK_LEFT:
		case VK_RIGHT: {
			const int heading = sideList->GetGroupRowFor(sideList->GetSelectedRow());
			if (typing || heading < 0)
				return false;
			if (!up)
				sideList->SetGroupFolded(heading, key == VK_LEFT);
			return true;
		}
	}
	return false;
}

void SessionPanel::TakeFilter() {
	const std::string text = Trim(filterBox->GetText());
	if (text == filter)
		return;
	filter = text;
	sideList->SetFoldingSuspended(!filter.empty());
	sideList->SetScrollTop(0);
	revealPick = true;
	refreshedAt = 0;
}

// The row the list has moved to since it was last left, by a click or a key, is
// the session to show.
void SessionPanel::TakePick() {
	int row = sideList->GetSelectedRow();
	if (row < 0 || row == lit)
		return;

	// An open heading is not somewhere to stop: the keyboard goes on past it,
	// and back from one at the very top. A folded one stands for what is under
	// it, and is stopped on.
	if (sideList->IsGroupRow(row) && !sideList->IsGroupFolded(row)) {
		sideList->MoveSelection(row < lit ? -1 : 1);
		if (sideList->IsGroupRow(sideList->GetSelectedRow()))
			sideList->MoveSelection(1);
		row = sideList->GetSelectedRow();
	}

	std::string file;
	if (row < 0 || (size_t)row >= sideRows.size() ||
			!SessionRows::SessionOf(sideRows[row].key, file) || (hasSession && file == viewing))
		return;
	if (!Session::ViewPast(file)) {
		PrintText(Red, "\377c4Session:\377c1 that session's file could not be read.");
		return;
	}
	ToTop();
	refreshedAt = 0;
}

void SessionPanel::TakeNew() {
	if (!wantsNew)
		return;
	wantsNew = false;
	confirm->Ask("New session", "End this session and start another from the game you are in?",
		"New session", false, [this]() { Session::RequestNew(); refreshedAt = 0; });
}

bool SessionPanel::Push(Table& table, const std::vector<Row>& rows) {
	// The keyboard keeps its place in a list that is only being read.
	const int at = table.list->GetSelectedRow();
	if (RowLists::Push(table.list, table.pushed, rows) && at >= 0)
		table.list->SetSelectedRow(at);
	return !rows.empty();
}

void SessionPanel::Refresh() {
	unsigned int pending = 0;
	bool playing = false;
	std::vector<Row> sessions;
	Session::ReadHistory([&](const Session::HistoryView& view) {
		sessions = SessionRows::Sessions(view.entries, view.current, DayAndTime);
		viewing = view.viewing;
		playing = view.current != NULL;
		pending = view.pending;
		saved->SetText("%s", SessionRows::SavedText(view.saved).c_str());
		saved->SetColor(SessionRows::OverLimit(view.saved) ? Tokens::Text::Danger : Tokens::Text::Muted);
		keptLabel->SetEnabled(view.saved.keeping);
		keptBox->SetEnabled(view.saved.keeping);
	});
	const bool anyPast = sessions.size() > (playing ? 1u : 0u);
	const std::vector<Row> matching = SessionRows::SessionsMatching(sessions, filter);
	sideHint->SetActive(anyPast && matching.size() == (playing ? 1u : 0u));
	// The sessions are as wide as all of them ask, and stay so while the box
	// narrows them.
	if (RowLists::Push(sideList, sideRows, matching)) {
		if (filter.empty())
			MeasureSessions();
		InsetSessions();
	}
	FitSide();

	SessionRows::OverviewRows overview;
	std::vector<Row> rows;
	std::string none;
	status.clear();
	hasSession = Session::Read([&](const Session::View& view) {
		const bool over = !view.viewing.empty();
		who->SetText("%s", SessionRows::Who(view.model).c_str());
		began->SetText("began %s", DayAndTime(view.model.Header().startedAt).c_str());
		switch (showing) {
			case TabGames:
				rows = SessionRows::Games(view.model, view.now);
				status = GamesStatus(view);
				none = over ? "No games" : "No games yet";
				break;
			case TabKills:
				rows = SessionRows::Kills(view.model, view.now);
				status = KillsStatus(view);
				none = over ? "No kills" : "No kills yet";
				break;
			case TabDrops:
				rows = SessionRows::Drops(view.model);
				status = Counted(view.model.Drops().size(), "drop", "drops");
				none = over ? "No drops" : "No drops yet";
				break;
			default:
				overview = SessionRows::Overview(view.model, view.now, Session::LevelOf(view.model));
				break;
		}
	});
	pickedRow = hasSession ? SessionRows::RowOfSession(sideRows, viewing) : -1;

	if (!hasSession) {
		none = !Session::IsEnabled() ?
			"The session tracker is off. It is turned on under Session in the settings" :
			"No session yet. One starts as you join a game";
	} else if (!search.empty()) {
		none = "Nothing matches \"" + search + "\"";
		rows = SessionRows::Matching(rows, search);
		overview.play = SessionRows::Matching(overview.play, search);
		overview.experience = SessionRows::Matching(overview.experience, search);
		size_t found = 0;
		for (const std::vector<Row>* part : { &rows, &overview.play, &overview.experience }) {
			for (const Row& row : *part)
				found += row.heading ? 0 : 1;
		}
		status = std::to_string(found) + " matching \"" + search + "\"";
	}

	bool any;
	if (showing == TabOverview) {
		if (!overviewSplit) {
			overview.play.insert(overview.play.end(), overview.experience.begin(),
				overview.experience.end());
			overview.experience.clear();
		}
		any = Push(tables[TabOverview], overview.play);
		any = Push(experience, overview.experience) || any;
	} else {
		any = Push(tables[showing], rows);
	}

	head->SetActive(hasSession);
	tabs->SetActive(hasSession);
	for (int each = 0; each < TabCount; each++)
		pages[each]->SetActive(any && each == showing);
	experience.list->SetActive(overviewSplit);
	hint->SetText(none);
	hint->SetActive(!any);
	newSession->SetActive(playing && viewing.empty() && Session::IsEnabled());

	if (pending > 0)
		status += (status.empty() ? "Reading " : ", reading ") + std::to_string(pending) +
			(pending == 1 ? " more past session" : " more past sessions");
}

void SessionPanel::MeasureSessions() {
	unsigned int started = 0, character = 0;
	for (const Row& row : sideRows) {
		if (row.heading)
			continue;
		started = (std::max)(started, WidthOf(row.cells[SessionRows::SessionStarted]));
		character = (std::max)(character, WidthOf(row.cells[SessionRows::SessionCharacter]));
	}
	if (started != startedWidth) {
		startedWidth = started;
		sideList->SetColumns(SideColumns(sideInset, startedWidth));
	}
	sessionsWidth = started + kSideColumnGap + character + kSideRowEnd;
}

void SessionPanel::FitSide() {
	const unsigned int widest = (std::max)((std::max)(GroupLabelOffset() + sessionsWidth,
		WidthOf(saved->GetText())),
		keptLabel->GetNaturalXSize() + kSideColumnGap + keptBox->GetNaturalXSize());
	const unsigned int wanted = (std::max)(kSideMin, (std::min)(kSideMax,
		widest + sideList->GetGutterWidth()));
	if (wanted != sideWidth) {
		sideWidth = wanted;
		root->SetRule(sidePane, Flexhook::Rule::Fixed((int)sideWidth));
	}
}

// A list with a heading starts its rows past the heading's marker. The session
// being played starts there too when no past one is listed under it.
void SessionPanel::InsetSessions() {
	bool headed = false;
	for (const Row& row : sideRows)
		headed = headed || row.heading;
	const unsigned int inset = headed ? 0 : GroupLabelOffset() - Listhook::RowInset;
	if (inset == sideInset)
		return;
	sideInset = inset;
	sideList->SetColumns(SideColumns(sideInset, startedWidth));
}

void SessionPanel::FitOverview(unsigned int width) {
	const unsigned int taken = 2 * UI_CONTENT_MARGIN + sideWidth + kRuleSpan;
	const bool split = width >= taken + kPlayMin + kColumnGap + kExperienceMin;
	if (split == overviewSplit)
		return;
	overviewSplit = split;
	tables[TabOverview].list->SetColumns(OverviewColumns(split ? kPlayNames : kExperienceNames));
	refreshedAt = 0;
}

// The session shown is the one lit, whatever has let go of it: rows given
// again, a click on it or on nothing. Folded away, it is its heading that is
// lit. The view stays where it was scrolled to, but for a session that has to
// be brought back into it.
void SessionPanel::KeepPick() {
	const int row = sideList->GetSelectedRow();
	int wanted = pickedRow;
	if (sideList->IsGroupFolded(row))
		wanted = row;
	else if (sideList->IsGroupFolded(sideList->GetGroupRowFor(pickedRow)))
		wanted = sideList->GetGroupRowFor(pickedRow);

	if (row != wanted || revealPick) {
		const unsigned int top = sideList->GetFirstVisibleRow();
		sideList->SetSelectedRow(wanted);
		if (!revealPick)
			sideList->SetScrollTop(top);
	}
	revealPick = false;
	lit = wanted;
}

// What is listed of a session is read and not picked: nothing stays lit behind
// a click. The keyboard, once on a list, walks it to scroll it.
void SessionPanel::ClearReading() {
	for (Table& table : tables) {
		if (table.list->GetSelectedRow() >= 0 && !table.list->IsFocusMarked())
			table.list->ClearSelection();
	}
	if (experience.list->GetSelectedRow() >= 0 && !experience.list->IsFocusMarked())
		experience.list->ClearSelection();
}

void SessionPanel::OnDraw() {
	if (!IsActive()) {
		// A caret left in a box that is not drawn would go on taking the keys.
		if (filterBox->IsFocused())
			filterBox->SetFocused(false);
		return;
	}

	if (!columnsGiven) {
		sideList->SetColumns(SideColumns(sideInset, startedWidth));
		tables[TabOverview].list->SetColumns(OverviewColumns(kPlayNames));
		experience.list->SetColumns(OverviewColumns(kExperienceNames));
		tables[TabGames].list->SetColumns(GamesColumns());
		tables[TabKills].list->SetColumns(KillsColumns());
		tables[TabDrops].list->SetColumns(DropsColumns());
		columnsGiven = true;
	}
	TakeFilter();
	TakePick();
	TakeNew();
	FitOverview(tab->GetXSize());

	const unsigned long long tick = BHGetTickCount();
	if (refreshedAt == 0 || tick - refreshedAt >= kRefreshEveryMs) {
		refreshedAt = tick;
		Refresh();
	}
	ClearReading();
	root->Resize(tab->GetXSize(), tab->GetYSize());
	KeepPick();
}
