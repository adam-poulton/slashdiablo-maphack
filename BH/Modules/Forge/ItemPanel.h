#pragma once
#include <string>
#include <utility>
#include <vector>
#include "ConditionForm.h"
#include "MarkerPanel.h"
#include "../Item/ConditionRows.h"
#include "../Item/ConditionTreeEdit.h"
#include "../Item/ItemForge.h"
#include "../Item/ItemForgeShared.h"
#include "../Item/ItemNames.h"

namespace Drawing {
	class Checkhook;
	class Combohook;
	class Emptyhook;
	class Inputhook;
	class Listhook;
	class Tabhook;
	class Togglehook;
	class Texthook;
}

// The Forge's Items tab, where the item filter is made. Over the list are its
// parts, one of which the list shows at a time:
//
//   Rules   which items are shown, in which tier, and which are hidden, kept
//           in groups that can ask something of every rule in them. The list
//           shows each group as a heading that folds, over its rules, and can
//           be searched by name
//   Tiers   the looks a rule's item takes: what it is called, how it is marked
//           on the map, how it is announced
//   Names   what is done to an item's name before a rule's label goes round it
//   Tester  which rule, or which line of the filter source, decides about an
//           item, and what the item comes to be called
//
// A rule is edited on pages: what it matches, and then how it looks, where each
// part of the look is the tier's unless the rule is ticked as having its own.
// What something matches is edited as rows read out of its condition, with
// whatever the rows cannot hold left beside them as text, or on a page of its
// own as the whole condition, a node at a time or as it is written. Under the
// editor is the item as the game would name it, shown on an item made up to fit.
//
// A rule can also be made from a line of a BH.cfg filter, pasted in.
//
// The controls edit a copy of what is in hand, which is put back into the
// filter whenever it differs. Nothing holds a pointer into the filter itself,
// so it can be reordered, reverted or reloaded under the panel.
class ItemPanel : public MarkerPanel {
	private:
		enum View { RulesView, TiersView, NamesView, TesterView, ViewCount };
		enum Kind { NoKind, TierKind, RuleKind, GroupKind, PartKind };
		enum Page { MatchesPage, TreePage, LookPage };

		// What the tester's list offers to test.
		enum TestSource { PointedAt, MadeUp, TestSourceCount };

		// What the tester says of an item, a line each.
		enum TestLine { TestItem, TestOwner, TestTier, TestParts, TestLabel,
			TestDescription, TestLineCount };

		ItemForge::Shared* shared;
		ItemForge::Filter model;		// the filter as last taken or given
		unsigned int seenRevision;
		unsigned int modelStamp;		// moves on whenever the model changes
		bool built;

		unsigned int view;				// a View
		int picked[ViewCount];			// the row each view last had picked, -1 for none
		bool importing;					// a line is being pasted in, over the editor
		int importPicked;				// the row picked as that began

		// What is in hand, and where it is in the model: a tier or a name part
		// by its place, a group by its place, a rule by its group's and its own.
		Kind editingKind;
		int editingIndex;
		int editingGroup;
		unsigned int page;				// a Page

		ItemForge::Tier tier;
		ItemForge::Rule rule;
		ItemForge::Group group;			// without its rules
		ItemForge::NamePart part;

		// What the one in hand matches, as rows. loadedRows is what its condition
		// was read into when it was taken up.
		ConditionRows::Rows rows, loadedRows;
		std::string conditionProblem;

		// Every item and kind of item there is to name, for the form to offer and
		// for saying what a rule with no name asks.
		std::vector<ItemNames::Entry> itemEntries;
		size_t itemEntriesFrom;				// how many items the game had when they were listed

		// The rows what is in hand matches by, in a box that scrolls.
		ConditionForm* form;

		// The same condition as a tree, while its page is showing. treeCondition
		// is the condition the tree was last read from or written as, which is
		// how a change made anywhere else is told from one made here.
		ConditionTree::Node treeRoot;
		std::string treeCondition;
		bool treeRead;					// false where the condition could not be read as one
		std::vector<ConditionTree::Row> treeRows;
		int leafShown;					// the row the leaf's box was last filled for
		unsigned int nodeGroupIndex;	// all of, or any of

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
		bool tracked;					// the tick is for being tracked, the look for not
		bool enabled;

		Drawing::Tabhook* viewTabs;

		// Under the tabs while the list shows the rules: what they are searched
		// for, by name.
		Drawing::Flexhook* searchRow;
		Drawing::Inputhook* searchBox;

		// What is laid down the editor's column, each part of it put away whole
		// while the tab has no use for it: what to do with a list that has
		// nothing in it, in the middle of the column, the line being pasted in,
		// the tester, and what edits the one picked. Within the last, the rows
		// only a name part has, the tree, the rows of the look, the preview, and
		// the room the form that asks a condition is laid in.
		Drawing::Emptyhook* emptyHint;
		Drawing::Flexhook* importForm;
		Drawing::Flexhook* testerForm;
		Drawing::Flexhook* testMade;		// a made-up item's rows, and the gap under them
		Drawing::Flexhook* testRegion;
		Drawing::Flexhook* testHintRow;
		Drawing::Flexhook* testLines[TestLineCount];
		Drawing::Flexhook* testGoRow;
		Drawing::Flexhook* editForm;
		Drawing::Flexhook* enabledRow;
		Drawing::Flexhook* partForm;
		Drawing::Flexhook* pagesRow;
		Drawing::Flexhook* doesRow;
		Drawing::Flexhook* treeForm;
		Drawing::Flexhook* formRegion;
		Drawing::Flexhook* descriptionRow;
		Drawing::Flexhook* lookForm;
		Drawing::Flexhook* tierRow;
		Drawing::Flexhook* filler;			// takes the room the form does not
		Drawing::Flexhook* previewForm;

		Drawing::Inputhook* nameBox;
		Drawing::Togglehook* enabledToggle;

		Drawing::Tabhook* pageTabs;
		Drawing::Combohook* doesBox;

		Drawing::Texthook* problemText;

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

		// A rule's description is under what it matches, and a name part's with
		// the rest of what the part is, so each has a box where it goes.
		Drawing::Inputhook* descriptionBox;
		Drawing::Inputhook* partDescriptionBox;
		Drawing::MapIconhook* tierEditor;
		Drawing::MapIconhook* ruleEditor;		// for a rule in a tier, laid over the tier's
		Drawing::MapIconhook* loneEditor;		// for a rule in none, which has its own

		Drawing::Combohook* changeBox;
		Drawing::Inputhook* textBox;
		Drawing::Combohook* colorBox;

		Drawing::Inputhook* rawBox;
		MarkerListhook* treeList;
		Drawing::Inputhook* leafBox;
		Drawing::Combohook* nodeGroupBox;
		Drawing::Texthook* nodeInsideAction;
		Drawing::Texthook* nodeAfterAction;
		Drawing::Texthook* nodeNotAction;
		Drawing::Texthook* nodeRemoveAction;

		Drawing::Texthook* testHint;
		Drawing::Texthook* testLabels[TestLineCount];
		Drawing::Texthook* testValues[TestLineCount];
		Drawing::Texthook* testGoAction;
		std::string testSaid[TestLineCount];
		bool testForge;					// the item tested is a rule's, which can be gone to
		unsigned int testGroup, testRule;
		ConditionRows::Rows testRows;
		unsigned int testStamp, testGeneration;
		int testSource;					// a TestSource, or -1 before anything is tested

		Drawing::Texthook* importHint;
		Drawing::Inputhook* importBox;
		Drawing::Texthook* importResult;		// what is wrong with the line
		Drawing::Texthook* importAdvice;		// and what to do about it
		std::string importSaid;

		Drawing::Texthook* previewLabel;
		Drawing::Texthook* previewText;
		Drawing::Texthook* previewDescription;
		unsigned int previewStamp;		// the model the preview was last worked out for

		Drawing::Texthook* addRuleAction;
		Drawing::Texthook* addGroupAction;
		Drawing::Texthook* importAction;
		Drawing::Texthook* addTierAction;
		Drawing::Texthook* addPartAction;
		Drawing::Texthook* upAction;
		Drawing::Texthook* downAction;
		Drawing::Texthook* removeAction;

		// Asked for by a click, which is not on the thread the filter is changed
		// on, and done as the panel next draws.
		bool wantAddTier, wantAddRule, wantAddGroup, wantAddPart, wantImport, wantRemove;
		bool wantNodeInside, wantNodeAfter, wantNodeNot, wantNodeRemove, wantGoToRule;
		bool wantPlay;
		int wantMove;
		int wantView = -1, wantPage = -1;	// the tab clicked on either strip
		bool importSubmitted = false;		// Enter was pressed on a pasted line

		// What the dialog was asked to remove, and whether it was answered yes.
		Kind removeKind;
		int removeGroup, removeIndex;
		bool removeConfirmed;

		// Where each rule is in the model, in the order the list shows them.
		std::vector<std::pair<unsigned int, unsigned int>> ruleAt;
		std::vector<std::string> ruleLabels;
		unsigned int labelsStamp;
		size_t labelsFrom;			// the items there were to name them by

		unsigned int pingWidth, notifyWidth, tierWidth, doesWidth, changeWidth, colorWidth,
			soundWidth, ownWidth;

		void BuildControls();
		void AskToRemoveEditing();
		void SizeLookChoices();
		void TakeModel();
		void Commit();
		void RefreshRules();
		int FlatIndex(int group, int index) const;
		int TargetGroup();
		void ShowView(unsigned int next);
		void Pick(int id);
		void ClearSearch();

		// The list remembers a group's fold by its row's id, which is its place,
		// so a fold is carried along when groups change places.
		void SwapFolds(int a, int b);
		void CloseFoldGap(int removed);

		void LoadNothing();
		void LoadTier(int index);
		void LoadRule(int group, int index);
		void LoadGroup(int index);
		void LoadPart(int index);
		void LoadCondition(const std::string& condition);
		bool CollectCondition(std::string& condition);
		void ReadRows(ConditionRows::Rows& into);
		void EnsureItemEntries();
		bool CollectTree(std::string& condition);
		void PickNode(const ConditionTree::Path& path);
		void UpdateTester();
		void DropFocus();
		void CollectTier();
		void CollectRule();
		void CollectGroup();
		void CollectPart();
		void CheckCondition(const std::string& condition, const std::string& groupCondition);
		void DoRequests();
		void DoImport();
		void UpdateActions();
		void UpdatePreview();
		void ShowLook(const ItemForge::Look& look, unsigned int parts);

		void FillNotifyOptions(int held);
		void FillSoundOptions(unsigned int held);
		void FillTierOptions();


	protected:
		void Sync();
		bool ListsWithoutMarkers() { return true; };
		void AppendRows(std::vector<MarkerListRow>& rows);
		void MeasureExtra(unsigned int& listWidth, unsigned int& labelWidth,
			unsigned int& detailMinWidth, unsigned int& detailHeight,
			unsigned int& listMinHeight);
		bool OverlayOpen() { return form && form->OverlayOpen(); };
		void ShowExtra(int selectedId);

	public:
		// The tab is called name, and edits the filter given.
		ItemPanel(Drawing::UI* ui, std::string name, ItemForge::Shared* shared);

		void OnClose();
		std::string GetStatus();
};
