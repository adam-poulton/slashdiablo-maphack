#pragma once
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "ConditionForm.h"
#include "FieldPairs.h"
#include "FormPage.h"
#include "GroundView.h"
#include "ItemForm.h"
#include "LookTile.h"
#include "MarkerPanel.h"
#include "TestBoard.h"
#include "../../Drawing/Molecules/Paragraphhook.h"
#include "../../Drawing/Organisms/Scrollhook/Scrollhook.h"
#include "../Item/ConditionRows.h"
#include "../Item/ItemDisplay.h"
#include "../Item/ItemForge.h"
#include "../Item/ItemForgeImport.h"
#include "../Item/ItemForgeShared.h"
#include "../Item/ItemNames.h"

namespace Drawing {
	class Bannerhook;
	class Buttonhook;
	class Checkhook;
	class Combohook;
	class Emptyhook;
	class Inputhook;
	class Paragraphhook;
	class Segmentedhook;
	class Tablehook;
	class Listhook;
	class Tabhook;
	class Togglehook;
	class Texthook;
}

// The Forge's Items tab, where the item filter is made. Over the list are its
// parts, one of which the list shows at a time:
//
//   Rules   which items are shown, in which tier, and which are hidden, kept
//           in groups that are switched on and off together. The list shows
//           each group as a heading that folds, over its rules, and can be
//           searched by name and narrowed to the rules that are used or are not
//   Tiers   the looks a rule's item takes: what it is called, how it is marked
//           on the map, how it is announced
//   Names   what is done to an item's name before a rule's label goes round it
//   Simulator   items the filter is tried on: some to start with, and whatever
//           the player adds, which is kept with the filter. Over the list is which
//           of them are shown: all of them, the row picked, or the item last
//           pointed at in the game, which is no row of the list. Many together
//           are a list, a line to each of its name, its marker and its label, or
//           lie on the ground as they would in a game. One by itself lies on the
//           ground beside its marker, and is also said which rule, or which line
//           of the filter source, decides about it
//
// What is picked is edited under its name, on one page that scrolls. A rule's
// page says how its item looks, where each part of the look is the tier's
// unless the rule is ticked as having its own, and then what the rule matches:
// a list of the things asked, added to one at a time, which is also there as
// the text it is written as: a ConditionForm. A name part says what it is done to
// in the same way. An item of the player's says what it is in an ItemForm. Fields
// that fit side by side are laid so, and one under the other where the tab is
// narrow. Under the page, however far it is
// scrolled, is how the item comes out in a game, on an item made up to fit: its
// marker on the map and its label.
//
// Rules and name parts can also be imported from BH.cfg filter lines, pasted in
// or read from a whole filter file, which are shown first as a table of every
// line and what it becomes. A line is ticked in and out by its box and by nothing
// else; a click on the rest of its row shows it in full under the table. A rule
// can also be handed over from another window, as the Codex does.
//
// A rule, a tier or a name part just made here, or a rule handed over, is one
// the window's footer offers to discard, which takes it back out along with a
// group made to hold it, or to confirm. It is there like any other once it is
// confirmed, saved or left for another row.
//
// A group's page is a table of the rules in it: which are switched on, what each
// matches and what it makes of an item. A click on a row picks the rule.
//
// A row is renamed where it is with a double click, and a right click on it has a
// menu that switches it, locks it, moves a rule to another group and deletes it.
//
// A rule or a group that is locked is only to be read until it is unlocked, and
// stays where it is, as ItemForgeLocks has it. A new rule goes under whatever is
// locked, which can be in another group than the one in hand.
//
// The controls edit a copy of what is in hand, which is put back into the
// filter whenever it differs. Nothing holds a pointer into the filter itself,
// so it can be reordered, reverted or reloaded under the panel.
class ItemPanel : public MarkerPanel {
	private:
		enum View { RulesView, TiersView, NamesView, SimulatorView, ViewCount };
		enum Kind { NoKind, TierKind, RuleKind, GroupKind, PartKind, TestKind };

		// Which items the simulator shows, in the order they are offered in.
		enum SimulatorShow { ShowAllItems, ShowPickedRow, ShowPointedAt };

		// And how it shows many of them.
		enum BoardAs { AsList, OnGround };

		// What the simulator shows: every item there is, the ones of a group that
		// comes with the Forge, or one item, which is the last pointed at, one of
		// such a group or one of the player's.
		struct TestPick {
			enum Of { Nothing, All, Group, PointedAt, Preset, Own };
			Of of;
			unsigned int group, index;

			TestPick(Of of = Nothing, unsigned int group = 0, unsigned int index = 0) :
				of(of), group(group), index(index) {};
			bool IsMany() const { return of == All || of == Group; };
			bool IsOne() const { return of == PointedAt || of == Preset || of == Own; };
		};

		// What the simulator says of an item, a line each.
		enum TestLine { TestWhat, TestOwner, TestTier, TestParts, TestGround, TestMap,
			TestLineCount };

		ItemForge::Shared* shared;
		ItemForge::Filter model;		// the filter as last taken or given
		unsigned int seenRevision;
		unsigned int modelStamp;		// moves on whenever the model changes
		bool built;

		unsigned int view;				// a View
		// What the list's rows were made from, and what moves on each time that
		// changes.
		unsigned int rowsView, rowsModel, rowsTests;
		size_t rowsItems;
		unsigned int rowsRevision;
		int picked[ViewCount];			// the row each view last had picked, -1 for none
		bool importing;					// lines are being imported, over the editor
		int importPicked;				// the row picked as that began

		// What is in hand, and where it is in the model: a tier or a name part
		// by its place, a group by its place, a rule by its group's and its own.
		Kind editingKind;
		int editingIndex;
		int editingGroup;

		ItemForge::Tier tier;
		ItemForge::Rule rule;
		ItemForge::Group group;			// without its rules
		ItemForge::NamePart part;

		// Every item and kind of item there is to name, for the form to offer and
		// for saying what a rule with no name asks.
		std::vector<ItemNames::Entry> itemEntries;
		size_t itemEntriesFrom;				// how many items and named stats the game had when they were listed

		// The page what is picked is edited on, with the rows that say what it
		// matches, and the simulator's page: of many items together, or of what is
		// made of one, with the rows one of the player's is described by.
		FormPage* editPage;
		ConditionForm* form;
		FormPage* testPage;
		ItemForm* testForm;
		TestBoard* testBoard;

		// The rule's look, as the controls hold it. Its style keeps what was last
		// chosen for a part that is handed back to the tier.
		bool ownLabel, ownPing, ownNotify, ownTracking, ownSound;
		bool ruleSetsIcon;
		unsigned int ruleLine;			// a MapIconOverride::Line
		MapIconStyle ruleStyle, ruleBase;

		// What the dropdowns hold, as places in their lists.
		unsigned int pingIndex, notifyIndex, tierIndex, doesIndex, changeIndex, colorIndex;
		std::vector<int> notifyValues;	// the notification each option stands for
		unsigned int soundIndex;
		std::vector<unsigned int> soundValues;	// the sound each option stands for
		unsigned int soundRevision;		// of the sounds folder the options list
		bool tracked;					// the tick is for being tracked, the look for not
		bool enabled;

		Drawing::Tabhook* viewTabs;

		// Under the tabs while the list shows the rules: what they are searched
		// for, by name, and which of them are shown, as a MarkerListhook::Showing.
		Drawing::Flexhook* searchRow;
		Drawing::Inputhook* searchBox;
		Drawing::Flexhook* showingRow;
		unsigned int showing = MarkerListhook::ShowAll;

		// And while it shows the simulator's items: which are shown, a SimulatorShow,
		// that as it was last acted on, and the row to go back to when a row is asked
		// for again.
		Drawing::Flexhook* simulatorRow;
		unsigned int simulatorShow = ShowAllItems;
		unsigned int simulatorShown = ShowAllItems;
		int simulatorPicked = -1;

		// What is laid down the editor's column, each part of it put away whole
		// while the tab has no use for it: what to do with a list that has
		// nothing in it, in the middle of the column, the lines being imported,
		// and what edits or says the rest of the one picked. Within the last, its
		// name, the room its page is laid in, and the preview.
		Drawing::Emptyhook* emptyHint;
		Drawing::Flexhook* importForm;
		Drawing::Flexhook* editForm;
		Drawing::Flexhook* nameRow;
		Drawing::Flexhook* pageRegion;
		Drawing::Flexhook* groupForm;		// in the page's place, for a group
		Drawing::Flexhook* previewForm;

		// Whether the rule, tier or name part in hand was just made and has not
		// been kept, the row picked as it was made, or -1 where that is no longer
		// the row it was, and whether a group was made to hold a rule.
		bool creating = false;
		int createdFrom = -1;
		bool createdGroup = false;

		Drawing::Inputhook* nameBox;
		Drawing::Flexhook* enabledSlot;
		Drawing::Togglehook* enabledToggle;
		Drawing::Flexhook* lockSlot;
		Drawing::Buttonhook* lockAction;

		// Under the name: that it is locked, and why it is not used though it, or
		// what is in it, is switched on.
		Drawing::Flexhook* lockedRow;
		Drawing::Bannerhook* lockedBanner;
		Drawing::Flexhook* offRow;
		Drawing::Bannerhook* offBanner;

		// And what the rule in hand would hide once it is saved that is worth asking
		// about, as it was last worked out: for which rule, and from what. It is
		// worked out once the filter has stopped changing for a moment, since every
		// item there is to try is judged again.
		Drawing::Flexhook* lossRow;
		Drawing::Bannerhook* lossBanner;
		std::string lossSaid;
		int lossGroup = -1, lossRule = -1;
		unsigned int lossRevision = 0, lossGeneration = 0;
		DWORD lossChangedTick = 0;
		bool lossDue = false;

		// What there is to say of the group in hand and the rules in it, as they were
		// last shown: the filter they were judged by with every rule in it switched on,
		// so that one being switched is no reason to fill the table again.
		Drawing::Flexhook* groupSaidRow;
		Drawing::Paragraphhook* groupSaid;
		Drawing::Tablehook* groupTable;
		unsigned int groupMinWidth = 0;
		ItemForge::Filter groupShown;
		ItemForge::Readings groupReadings;
		int groupShownIndex = -1;
		unsigned int groupShownStamp = 0;
		size_t groupShownItems = 0;
		unsigned int groupUnread = 0;		// the rules whose condition cannot be read
		int groupTicked = -1, groupClicked = -1;	// the row whose box, or which itself, was clicked

		// The rows of the page, of which whatever is picked is given those it
		// has a use for: what heads each part of it, a rule's look or a tier's,
		// and what a name part does.
		Drawing::Fold nameFold;
		Drawing::Fold testItemFold, testVerdictFold;
		Drawing::Flexhook* lookSection;
		Drawing::Flexhook* nameSection;
		Drawing::Flexhook* matchSection;
		Drawing::Flexhook* doesRow;
		Drawing::Flexhook* tierField;
		Drawing::Flexhook* hiddenRow;
		Drawing::Flexhook* labelRow;
		Drawing::Flexhook* pingNotifyRow;
		Drawing::Flexhook* soundTrackerRow;
		Drawing::Flexhook* silentRow;		// why the sound picked is not heard
		Drawing::Flexhook* descriptionRow;
		Drawing::Flexhook* partDoesRow;
		Drawing::Flexhook* partWithRow;
		Drawing::Flexhook* partDescriptionRow;

		// Each label of the page with the row it starts, which is given the
		// column every label shares; and the fields of the rows that hold two.
		std::vector<std::pair<Drawing::Flexhook*, Drawing::Texthook*>> pageLabels;
		FieldPairs fields;

		Drawing::Texthook* silentText;

		Drawing::Combohook* tierBox;
		Drawing::Checkhook* ownLabelCheck;
		Drawing::Inputhook* labelBox;
		Drawing::Checkhook* ownPingCheck;
		Drawing::Combohook* pingBox;
		Drawing::Checkhook* ownNotifyCheck;
		Drawing::Combohook* notifyBox;
		Drawing::Checkhook* ownTrackingCheck;
		Drawing::Checkhook* trackedCheck;
		Drawing::Checkhook* ownSoundCheck;
		Drawing::Combohook* soundBox;
		Drawing::Texthook* playAction;

		Drawing::Inputhook* descriptionBox;
		Drawing::Inputhook* partDescriptionBox;
		Drawing::MapIconhook* tierEditor;
		Drawing::MapIconhook* ruleEditor;		// for a rule in a tier, laid over the tier's
		Drawing::MapIconhook* loneEditor;		// for a rule in none, which has its own

		Drawing::Combohook* changeBox;
		Drawing::Inputhook* textBox;
		Drawing::Combohook* colorBox;
		Drawing::Flexhook* partNamelessRow;		// says that the text leaves the name out

		// Over many items, what they are shown at and how they are shown, a BoardAs;
		// and the ground they lie on, in the page's place. Under the page of one, the
		// ground it lies on.
		Drawing::Flexhook* boardHead;
		unsigned int boardAs = AsList;
		GroundView* boardGround;
		GroundView* testGround;

		// The rows of the simulator's page, with the labels that start them, which
		// share a column as the other page's do.
		Drawing::Flexhook* testItemSection;
		Drawing::Flexhook* testVerdictSection;
		Drawing::Flexhook* testHintRow;
		Drawing::Flexhook* testLines[TestLineCount];
		Drawing::Flexhook* testActionsRow;
		Drawing::Buttonhook* testGoAction;
		Drawing::Buttonhook* testCopyAction;
		std::vector<std::pair<Drawing::Flexhook*, Drawing::Texthook*>> testPageLabels;
		Drawing::Texthook* testLevels;
		Drawing::Texthook* testHint;
		Drawing::Texthook* testLabels[TestLineCount];
		Drawing::Paragraphhook* testValues[TestLineCount];
		std::string testSaid[TestLineCount];

		// What is made of each item, by the groups that come with the Forge and
		// for the player's, what those were, and what they were judged by: what
		// the game judged by and the filter as it was.
		std::vector<std::vector<ItemTrace>> presetTraces;
		std::vector<ItemTrace> ownTraces;
		std::vector<std::string> ownTested;
		unsigned int testGeneration;
		unsigned int testFilterRevision;
		size_t testsFrom;
		unsigned int testsRevision;		// moves on whenever any of that is made again

		TestPick testPick;				// what is shown
		ItemTrace testTrace;			// of one item, what was made of it
		int testShown;					// the row picked, which items are shown, the filter and
		unsigned int testShownAs;		// what was made of the items, as they were last shown
		unsigned int testShownStamp;
		unsigned int testShownRevision;

		// The import page: where the lines come from, the text pasted or the
		// filter file, which group rules with no heading go into, whether what
		// comes in is switched on, whether lines commented out are taken, what
		// that all adds, and the table of every line.
		enum ImportSource { FromPaste, FromFile };
		unsigned int importSource;			// an ImportSource
		Drawing::Segmentedhook* importSourceChoice;
		Drawing::Togglehook* importToggle;
		bool importEnabled;
		Drawing::Flexhook* importLinesRow;
		Drawing::Inputhook* importBox;
		Drawing::Flexhook* importFileRow;
		Drawing::Combohook* importFileBox;
		unsigned int importFileIndex;
		Drawing::Flexhook* importPairRow;		// where the lines go, and whether they are on
		FieldPairs importFields;
		Drawing::Flexhook* importIntoField;
		Drawing::Combohook* importIntoBox;
		unsigned int importIntoIndex;
		std::vector<int> importGroups;			// the group each option after the first stands for,
		unsigned int importGroupsStamp = 0;		// as the model then was
		Drawing::Flexhook* importCommentedRow;
		Drawing::Checkhook* importCommentedCheck;
		bool importCommented;
		Drawing::Paragraphhook* importSummary;
		Drawing::Flexhook* importShowRow;
		Drawing::Segmentedhook* importShowChoice;
		unsigned int importShow = 0;		// an ItemForge::ImportShow
		unsigned int importShowWidth = 0;
		Drawing::Tablehook* importTable;
		int importTicked = -1;				// the row of the table whose box was clicked

		// The line picked in the table, in full, on a page under the table that is as
		// tall as it needs to be while there is the room, and scrolls where there is
		// not: as it is written, what it asks, what it becomes, what is wrong with it,
		// and how it looks in a game.
		enum ImportLine { ImportWritten, ImportAsks, ImportMakes, ImportDescribes, ImportWrong,
			ImportLeftOut, ImportLineCount };
		Drawing::Flexhook* importDetail;
		Drawing::Flexhook* importDetailRegion;	// the room the page is placed in
		// A paragraph as the page scrolls through it, a line at a time, since the line
		// as it is written can be taller than the page.
		struct ImportValue : public Drawing::Banded {
			Drawing::Paragraphhook* text = NULL;
			unsigned int GetBandCount() { return text->GetLineCount(); };
			unsigned int GetBandHeight(unsigned int) { return PARAGRAPH_LINE_HEIGHT; };
			void ShowBands(unsigned int first, unsigned int count) { text->ShowLines(first, count); };
		};
		Drawing::Scrollhook* importPage = NULL;
		std::string importPageKey;				// what its rows were last given for
		Drawing::Texthook* importLabels[ImportLineCount];
		ImportValue importValues[ImportLineCount];
		std::string importSaid[ImportLineCount];
		Drawing::Texthook* importTileLabel;
		LookTile* importTile;
		bool importPictured = false;		// whether there is a look to show of it
		int importDetailed = -1;			// the entry it shows, -1 for none,
		unsigned int importDetailTicks = 0;	// and what was taken then
		std::vector<ItemForge::NamePart> importParts;	// the name parts there are once those taken are added

		// What the lines were read from, as the source, the text or file and the
		// model they were read against, and what was read. A text is read once
		// it has stopped changing for a moment, since a long one takes a while.
		std::vector<ItemForge::ImportEntry> importEntries;
		unsigned int importReadSource;
		std::string importReadFrom;
		unsigned int importReadStamp;
		std::string importTyped;
		DWORD importTypedTick;
		std::string importEmpty;			// what the table says with no lines
		bool importCommentedTaken;			// as the entries were last ticked for it
		bool importAnyCommented;			// whether any entry is commented out
		bool importHeaded;					// whether any entry taken has a heading
		std::vector<unsigned int> importShown;	// the entries the table has a row for
		ItemForge::ImportAdded importAdded;	// what the entries taken add,
		unsigned int importAddedTicks;		// as they were ticked
		int importAddedInto;				// and into what
		unsigned int importTicks;			// moves on whenever what is taken changes
		unsigned int importReads = 0;		// moves on whenever the entries are read again
		unsigned int importShownReads = 0;	// as the table was last given its rows,
		unsigned int importShownAs = 0;		// and which of them it was given
		bool importShownCommented = false;

		// The preview, and the look it shows.
		Drawing::Texthook* previewLabel;
		LookTile* previewTile;
		LookTile::Look previewLook;
		unsigned int previewStamp;		// the model the preview was last worked out for

		Drawing::Buttonhook* addRuleAction;
		Drawing::Buttonhook* addGroupAction;
		Drawing::Buttonhook* addTierAction;
		Drawing::Buttonhook* addPartAction;
		Drawing::Buttonhook* addTestAction;
		Drawing::Buttonhook* importAction;

		// Asked for by a click, which is not on the thread the filter is changed
		// on, and done as the panel next draws.
		bool wantAddTier, wantAddRule, wantAddGroup, wantAddPart, wantImport;
		bool wantAddTest, wantCopyTest;
		int wantTest = -1;					// the row of the item clicked on the board
		int goToGroup = -1, goToRule = -1;	// the rule to be picked, by its place
		bool wantPlay;
		bool wantLock = false;
		int wantView = -1;					// the tab clicked over the list
		bool importSubmitted = false;
		bool importCancelled = false;
		bool createCancelled = false, createKept = false;
		bool wantNameFocus = false;			// what is in hand was just made, and is to be named
		std::vector<ItemForge::Rule> handedRules;	// by another window, to be put in

		// What was picked from the menu of a row, the row's id, and the group a rule
		// is to be moved to.
		enum MenuAsk { AskNothing, AskRename, AskSwitch, AskLock, AskMove, AskDelete };
		MenuAsk menuAsk = AskNothing;
		int menuRow = -1, menuGroup = -1;

		// What the dialog was asked to delete, and whether it was answered yes.
		Kind removeKind;
		int removeGroup, removeIndex;
		bool removeConfirmed;

		// Where each rule is in the model, in the order the list shows them.
		std::vector<std::pair<unsigned int, unsigned int>> ruleAt;
		std::vector<std::string> ruleLabels;
		unsigned int labelsStamp;
		size_t labelsFrom;			// the items there were to name them by
		// What each condition of a rule with no name asks, its items by their
		// names, so that a rule is said again only once what it asks changes.
		std::unordered_map<std::string, std::string> conditionsSaid;

		unsigned int pingWidth, notifyWidth, tierWidth, changeWidth, colorWidth, soundWidth,
			ownWidth;
		// The width the look's dropdowns of a name share, which the files' names
		// in the sound dropdown are cut to.
		unsigned int lookWidth;

		void BuildControls();
		void AskToDeleteEditing();
		void SizeLookChoices();
		unsigned int HeldSound();
		bool ShowSilence();
		void TakeModel();
		void Commit();
		bool Change(ItemForge::Shared::List list,
			const std::function<void(ItemForge::Filter&)>& change);
		void ChangeRule(const ItemForge::Rule& changed);
		bool RulesListed() const;
		void Relist(const MarkerListRow& row);
		MarkerListRow GroupRow(unsigned int index) const;
		MarkerListRow RuleRow(unsigned int flat) const;
		void RefreshRules();
		int FlatIndex(int group, int index) const;
		unsigned int TargetGroup() const;
		void InsertRule(const ItemForge::Rule& added, int group, int index);
		void CreateRule(const ItemForge::Rule& added, bool first);
		void BeginCreating(int from);
		void CancelCreating();
		void ShowView(unsigned int next);
		void Pick(int id);
		void ShowEveryRule();

		// The list remembers a group's fold by its row's id, which is its place,
		// so a fold is carried along when groups change places.
		void MoveFolds(unsigned int from, unsigned int to);
		void DoMove(const MarkerListMove& move);

		// Something of the model by its place, and by its group's where it is a rule.
		struct Held {
			Kind kind = NoKind;
			int group = -1, index = -1;

			Held() = default;
			Held(Kind kind, int group, int index) : kind(kind), group(group), index(index) {}
		};
		Held Find(int id) const;
		bool IsInHand(const Held& held) const {
			return held.kind == editingKind && held.group == editingGroup && held.index == editingIndex;
		}
		Held InHandNow() const { return Held(editingKind, editingGroup, editingIndex); }
		bool* SwitchOf(const Held& held);
		void DoSwitch(const Held& held);

		// Whether something is locked, by itself or with its group, and whether it or
		// anything in it is, which keeps it in the filter, where it is and switched as
		// it is.
		bool Locked(const Held& held) const;
		bool Stays(const Held& held) const;
		bool* LockOf(const Held& held);
		void DoLock(const Held& held);
		std::string WhyKept(const Held& held) const;
		void DoRename(const Held& held, const std::string& typed);
		void OpenMenu(int id, unsigned int x, unsigned int y);
		void CloseFoldGap(int removed);

		void LoadNothing();
		void LoadTier(int index);
		void LoadRule(int group, int index);
		void LoadGroup(int index);
		void LoadPart(int index);
		void LoadTest(int index);
		void EnsureItemEntries();
		std::string ConditionSaid(const std::string& condition);
		TestPick PickedTest(int id) const;
		void JudgeTests();
		void ShowBoard();
		void FollowSimulator();
		void UpdateSimulator();
		void AddTest(const ItemForge::TestItem& added);
		void DropFocus();
		void Collect();
		void CollectTier();
		void CollectRule();
		void FollowTier();
		void CollectGroup();
		void CollectPart();
		void CollectTest();
		void DoRequests();
		void BeginImporting();
		void FillImportGroups(int chosen);
		void ReadImportSource();
		int ImportInto();
		std::string ImportUnheaded();
		void ShowImportRows();
		int PickedImport();
		void ShowImportDetail();
		void SizeImportDetail();
		void ShowImportPage(bool shown);
		void DoImport();
		void StopImporting();
		void SetGroupColumns(bool withLocks);
		void ShowGroup();
		void UpdateLosses();
		void UpdateActions();
		void UpdatePreview();
		void ShowLook(const ItemForge::Look& look, unsigned int parts);
		void ShowPage(bool editing);
		void ShowTestPage(bool testing);

		void FillNotifyOptions(int held);
		void FillSoundOptions(unsigned int held);
		void FillTierOptions();

	protected:
		void Sync();
		bool ListsWithoutMarkers() { return true; };
		bool KeepsPick() { return view != SimulatorView; };
		void AppendRows(std::vector<MarkerListRow>& rows);
		unsigned int RowsRevision();
		void MeasureExtra(unsigned int& labelWidth, unsigned int& detailMinWidth,
			unsigned int& detailHeight, unsigned int& listMinHeight);
		bool OverlayOpen() { return built && (form->OverlayOpen() || testForm->OverlayOpen()); };
		void ShowExtra(int selectedId);

	public:
		// The tab is called name, and edits the filter given.
		ItemPanel(Drawing::UI* ui, std::string name, ItemForge::Shared* shared);

		// Puts a rule made elsewhere first in the group in hand and picks it, as the
		// panel next draws. First, so that no wider rule of the group claims its
		// items ahead of it, but for what is locked, which it goes under.
		void AddRule(const ItemForge::Rule& rule) { handedRules.push_back(rule); };

		// What a rule is called, by its place, and having it picked as the panel next
		// draws.
		std::string NameOfRule(unsigned int group, unsigned int rule);
		void GoToRule(unsigned int group, unsigned int rule) {
			goToGroup = (int)group;
			goToRule = (int)rule;
		};

		// A rule, a tier or a name part just made, or what an import adds.
		std::string InHand() {
			return importing ? ItemForge::ImportTitle(importAdded) : !creating ? "" :
				editingKind == RuleKind ? "New rule" : editingKind == TierKind ? "New tier" :
				editingKind == PartKind ? "New name part" : "";
		};
		bool CanConfirmInHand() {
			return !importing || importAdded.rules + importAdded.nameParts > 0;
		};
		void DiscardInHand() { (importing ? importCancelled : createCancelled) = true; };
		void ConfirmInHand() { (importing ? importSubmitted : createKept) = true; };

		void OnClose();
		bool OnKey(bool up, BYTE key);
		std::string GetStatus();
};
