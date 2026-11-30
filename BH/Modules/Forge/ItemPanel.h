#pragma once
#include <string>
#include <utility>
#include <vector>
#include "MarkerPanel.h"
#include "../Item/ConditionRows.h"
#include "../Item/ConditionTreeEdit.h"
#include "../Item/ItemForge.h"
#include "../Item/ItemForgeShared.h"
#include "../Item/ItemNames.h"

namespace Drawing {
	class Checkhook;
	class Combohook;
	class Inputhook;
	class Listhook;
	class Texthook;
}

// The Forge's Items tab, where the item filter is made. Over the list are its
// parts, one of which the list shows at a time:
//
//   Rules   which items are shown, in which tier, and which are hidden, kept
//           in groups that can ask something of every rule in them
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

		// The items its row names, as a condition writes them, which the row
		// shows by name. They are picked from a list of every item and kind of
		// item, hanging under the row's box while it is typed in.
		std::vector<std::string> itemWords;
		std::vector<ItemNames::Entry> itemEntries;
		size_t itemEntriesFrom;				// how many items the game had when they were listed
		std::string itemsSummary;			// what the box says while the list is shut
		std::vector<std::string> summaryWords;
		unsigned int summaryLimit;			// the characters the box had room for
		Drawing::Listhook* itemPicker;
		bool pickerOpen;
		std::string pickerText;				// what the list was last filled for
		std::vector<std::string> pickerWords;	// the word each of its rows stands for, empty for none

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
		unsigned int pingIndex, notifyIndex, tierIndex, doesIndex, qualityIndex,
			etherealIndex, changeIndex, colorIndex;
		std::vector<int> notifyValues;	// the notification each option stands for
		unsigned int soundIndex;
		std::vector<unsigned int> soundValues;	// the sound each option stands for
		bool tracked;					// the tick is for being tracked, the look for not
		bool enabled;

		Drawing::Texthook* viewLinks[ViewCount];

		Drawing::Texthook* nameLabel;
		Drawing::Inputhook* nameBox;
		Drawing::Texthook* usedLabel;
		Drawing::Checkhook* enabledCheck;

		Drawing::Texthook* matchesTab;
		Drawing::Texthook* treeTab;
		Drawing::Texthook* lookTab;
		Drawing::Texthook* doesLabel;
		Drawing::Combohook* doesBox;

		Drawing::Texthook* itemsLabel;
		Drawing::Inputhook* itemsBox;
		Drawing::Texthook* qualityLabel;
		Drawing::Combohook* qualityBox;
		Drawing::Texthook* etherealLabel;
		Drawing::Combohook* etherealBox;
		Drawing::Texthook* socketsLabel;
		Drawing::Inputhook* socketsMinBox;
		Drawing::Texthook* socketsTo;
		Drawing::Inputhook* socketsMaxBox;
		Drawing::Texthook* levelLabel;
		Drawing::Inputhook* levelMinBox;
		Drawing::Texthook* levelTo;
		Drawing::Inputhook* levelMaxBox;
		Drawing::Texthook* moreLabel;
		Drawing::Inputhook* moreBox;
		Drawing::Texthook* problemText;

		Drawing::Texthook* tierLabel;
		Drawing::Combohook* tierBox;
		Drawing::Texthook* labelLabel;
		Drawing::Checkhook* ownLabelCheck;
		Drawing::Inputhook* labelBox;
		Drawing::Texthook* pingLabel;
		Drawing::Checkhook* ownPingCheck;
		Drawing::Combohook* pingBox;
		Drawing::Texthook* notifyLabel;
		Drawing::Checkhook* ownNotifyCheck;
		Drawing::Combohook* notifyBox;
		Drawing::Texthook* trackingLabel;
		Drawing::Checkhook* ownTrackingCheck;
		Drawing::Checkhook* trackedCheck;
		Drawing::Texthook* soundLabel;
		Drawing::Checkhook* ownSoundCheck;
		Drawing::Combohook* soundBox;
		Drawing::Texthook* playAction;
		Drawing::Texthook* descriptionLabel;
		Drawing::Inputhook* descriptionBox;
		Drawing::MapIconhook* tierEditor;
		Drawing::MapIconhook* ruleEditor;		// for a rule in a tier, laid over the tier's
		Drawing::MapIconhook* loneEditor;		// for a rule in none, which has its own

		Drawing::Texthook* changeLabel;
		Drawing::Combohook* changeBox;
		Drawing::Texthook* textLabel;
		Drawing::Inputhook* textBox;
		Drawing::Combohook* colorBox;

		Drawing::Texthook* rawLabel;
		Drawing::Inputhook* rawBox;
		MarkerListhook* treeList;
		Drawing::Texthook* nodeLabel;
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
		Drawing::Texthook* emptyHint;			// what to do where nothing is picked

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
		int wantPage;			// a Page, or -1
		int wantView;			// a View, or -1
		bool removeAsked;		// asked once, and done when asked again

		// Where each rule is in the model, in the order the list shows them.
		std::vector<std::pair<unsigned int, unsigned int>> ruleAt;
		std::vector<std::string> ruleLabels;
		unsigned int labelsStamp;
		size_t labelsFrom;			// the items there were to name them by

		unsigned int pingWidth, notifyWidth, tierWidth, doesWidth, qualityWidth,
			etherealWidth, changeWidth, colorWidth, soundWidth, boundWidth, ownWidth;

		void BuildControls();
		void TakeModel();
		void Commit();
		void RefreshRules();
		int FlatIndex(int group, int index) const;
		int TargetGroup();
		void ShowView(unsigned int next);
		void Pick(int id);

		void LoadNothing();
		void LoadTier(int index);
		void LoadRule(int group, int index);
		void LoadGroup(int index);
		void LoadPart(int index);
		void LoadCondition(const std::string& condition);
		bool CollectCondition(std::string& condition);
		void ReadRows(ConditionRows::Rows& into);
		void EnsureItemEntries();
		void UpdateItemsSummary(bool force);
		void OpenPicker();
		void FillPicker();
		void TogglePick(int row);
		void ClosePicker();
		bool PickerHasMouse();
		void UpdatePicker();
		void PlacePicker();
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

		static bool OnAddTierClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnAddRuleClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnAddGroupClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnAddPartClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnImportClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnUpClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnDownClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnRemoveClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnMatchesClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnTreeClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnNodeInsideClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnNodeAfterClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnNodeNotClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnNodeRemoveClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnTesterViewClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnGoToRuleClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnPlayClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnLookClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnRulesViewClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnTiersViewClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnNamesViewClicked(bool up, Drawing::Hook* hook, void* self);

	protected:
		void Sync();
		bool ListsWithoutMarkers() { return true; };
		void AppendRows(std::vector<MarkerListRow>& rows);
		void MeasureExtra(unsigned int& listWidth, unsigned int& labelWidth,
			unsigned int& detailMinWidth, unsigned int& detailHeight,
			unsigned int& listMinHeight);
		unsigned int ListHeaderHeight();
		bool OverlayOpen() { return pickerOpen; };
		unsigned int ListFooterHeight();
		void LayoutExtra(int selectedId, unsigned int listX, unsigned int listWidth,
			unsigned int footerY, unsigned int detailX, unsigned int detailY,
			unsigned int detailWidth, unsigned int labelWidth);

	public:
		// The tab is called name, and edits the filter given.
		ItemPanel(Drawing::UI* ui, std::string name, ItemForge::Shared* shared);

		void OnClose();
		std::string GetStatus();
};
