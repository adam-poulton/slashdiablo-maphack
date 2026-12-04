#pragma once
#include <string>
#include <utility>
#include <vector>
#include "ConditionForm.h"
#include "FieldPairs.h"
#include "FormPage.h"
#include "MarkerPanel.h"
#include "../Item/ConditionRows.h"
#include "../Item/ItemForge.h"
#include "../Item/ItemForgeShared.h"
#include "../Item/ItemNames.h"

namespace Drawing {
	class Checkhook;
	class Combohook;
	class Emptyhook;
	class Inputhook;
	class Listhook;
	class MapIconPreviewhook;
	class Tabhook;
	class Togglehook;
	class Texthook;
}

class ItemNamePreview;

// The Forge's Items tab, where the item filter is made. Over the list are its
// parts, one of which the list shows at a time:
//
//   Rules   which items are shown, in which tier, and which are hidden, kept
//           in groups that are switched on and off together. The list shows
//           each group as a heading that folds, over its rules, and can be
//           searched by name
//   Tiers   the looks a rule's item takes: what it is called, how it is marked
//           on the map, how it is announced
//   Names   what is done to an item's name before a rule's label goes round it
//   Tester  which rule, or which line of the filter source, decides about an
//           item, and what the item comes to be called
//
// What is picked is edited under its name, on one page that scrolls. A rule's
// page says how its item looks, where each part of the look is the tier's
// unless the rule is ticked as having its own, and then what the rule matches:
// a list of the things asked, added to one at a time, which is also there as
// the text it is written as. Fields that fit side by side are laid so, and one
// under the other where the tab is narrow. Under the page, however far it is
// scrolled, are the item as the game would name it, on an item made up to fit,
// and beside that its marker as the map would draw it.
//
// A rule can also be made from a line of a BH.cfg filter, pasted in, or handed
// over from another window, as the Codex does.
//
// The controls edit a copy of what is in hand, which is put back into the
// filter whenever it differs. Nothing holds a pointer into the filter itself,
// so it can be reordered, reverted or reloaded under the panel.
class ItemPanel : public MarkerPanel {
	private:
		enum View { RulesView, TiersView, NamesView, TesterView, ViewCount };
		enum Kind { NoKind, TierKind, RuleKind, GroupKind, PartKind };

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

		ItemForge::Tier tier;
		ItemForge::Rule rule;
		ItemForge::Group group;			// without its rules
		ItemForge::NamePart part;

		std::string conditionProblem;

		// Every item and kind of item there is to name, for the form to offer and
		// for saying what a rule with no name asks.
		std::vector<ItemNames::Entry> itemEntries;
		size_t itemEntriesFrom;				// how many items the game had when they were listed

		// The page what is picked is edited on, with the rows that say what it
		// matches, and the tester's page of the rows a made-up item is described
		// by.
		FormPage* editPage;
		ConditionForm* form;
		FormPage* testPage;
		ConditionForm* testForm;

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
		// for, by name.
		Drawing::Flexhook* searchRow;
		Drawing::Inputhook* searchBox;

		// What is laid down the editor's column, each part of it put away whole
		// while the tab has no use for it: what to do with a list that has
		// nothing in it, in the middle of the column, the line being pasted in,
		// the tester, and what edits the one picked. Within the last, the room
		// its page is laid in, and the preview.
		Drawing::Emptyhook* emptyHint;
		Drawing::Flexhook* importForm;
		Drawing::Flexhook* testerForm;
		Drawing::Flexhook* testMade;		// a made-up item's rows, and the gap under them
		Drawing::Flexhook* testRegion;
		Drawing::Flexhook* testHintRow;
		Drawing::Flexhook* testLines[TestLineCount];
		Drawing::Flexhook* testGoRow;
		Drawing::Flexhook* editForm;
		Drawing::Flexhook* pageRegion;
		Drawing::Flexhook* previewForm;

		Drawing::Inputhook* nameBox;
		Drawing::Flexhook* enabledSlot;
		Drawing::Togglehook* enabledToggle;

		// Under the name of a rule that is on in a group that is off.
		Drawing::Flexhook* groupOffRow;

		// The rows of the page, of which whatever is picked is given those it
		// has a use for: what heads each part of it, a rule's look or a tier's,
		// what a name part does, what a group holds, and the condition as it is
		// written with what is wrong with it.
		Drawing::Fold nameFold;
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
		Drawing::Flexhook* groupRows[2];
		Drawing::Flexhook* asTextRow;
		Drawing::Flexhook* problemRow;

		// Each label of the page with the row it starts, which is given the
		// column every label shares; and the fields of the rows that hold two.
		std::vector<std::pair<Drawing::Flexhook*, Drawing::Texthook*>> pageLabels;
		FieldPairs fields;

		Drawing::Texthook* problemText;
		Drawing::Texthook* silentText;
		Drawing::Texthook* groupSaid;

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

		Drawing::Inputhook* rawBox;				// the condition as it is written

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

		// The two previews: what the item's is of, and its box; the marker's,
		// which is put away for what has no marker, and the style it draws.
		Drawing::Texthook* previewLabel;
		Drawing::Flexhook* namePreviewColumn;
		ItemNamePreview* namePreview;
		Drawing::Flexhook* markerColumn;
		Drawing::MapIconPreviewhook* markerPreview;
		MapIconStyle markerShown;
		unsigned int previewStamp;		// the model the preview was last worked out for

		Drawing::Texthook* addRuleAction;
		Drawing::Texthook* addGroupAction;
		Drawing::Texthook* importAction;
		Drawing::Texthook* addTierAction;
		Drawing::Texthook* addPartAction;

		// Asked for by a click, which is not on the thread the filter is changed
		// on, and done as the panel next draws.
		bool wantAddTier, wantAddRule, wantAddGroup, wantAddPart, wantImport;
		bool wantGoToRule;
		bool wantPlay;
		int wantView = -1;					// the tab clicked over the list
		bool importSubmitted = false;		// Enter was pressed on a pasted line
		std::vector<ItemForge::Rule> handedRules;	// by another window, to be put in

		// What the dialog was asked to remove, and whether it was answered yes.
		Kind removeKind;
		int removeGroup, removeIndex;
		bool removeConfirmed;

		// Where each rule is in the model, in the order the list shows them.
		std::vector<std::pair<unsigned int, unsigned int>> ruleAt;
		std::vector<std::string> ruleLabels;
		unsigned int labelsStamp;
		size_t labelsFrom;			// the items there were to name them by

		unsigned int pingWidth, notifyWidth, tierWidth, changeWidth, colorWidth, soundWidth,
			ownWidth;
		// The width the look's dropdowns of a name share, which the files' names
		// in the sound dropdown are cut to.
		unsigned int lookWidth;

		void BuildControls();
		void AskToRemoveEditing();
		void SizeLookChoices();
		unsigned int HeldSound();
		bool ShowSilence();
		void TakeModel();
		void Commit();
		void RefreshRules();
		int FlatIndex(int group, int index) const;
		int TargetGroup();
		void InsertRule(const ItemForge::Rule& added, int group, int index);
		void ShowView(unsigned int next);
		void Pick(int id);
		void ClearSearch();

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
		void DoSwitch(const Held& held);
		void CloseFoldGap(int removed);

		void LoadNothing();
		void LoadTier(int index);
		void LoadRule(int group, int index);
		void LoadGroup(int index);
		void LoadPart(int index);
		void LoadCondition(const std::string& condition);
		bool CollectCondition(std::string& condition);
		void EnsureItemEntries();
		void UpdateTester();
		void DropFocus();
		void CollectTier();
		void CollectRule();
		void CollectGroup();
		void CollectPart();
		void CheckCondition(const std::string& condition);
		void DoRequests();
		void DoImport();
		void UpdateActions();
		void UpdatePreview();
		void ShowLook(const ItemForge::Look& look, unsigned int parts);
		void ShowPage(bool editing);

		void FillNotifyOptions(int held);
		void FillSoundOptions(unsigned int held);
		void FillTierOptions();

	protected:
		void Sync();
		bool ListsWithoutMarkers() { return true; };
		void AppendRows(std::vector<MarkerListRow>& rows);
		void MeasureExtra(unsigned int& labelWidth, unsigned int& detailMinWidth,
			unsigned int& detailHeight, unsigned int& listMinHeight);
		bool OverlayOpen() { return built && (form->OverlayOpen() || testForm->OverlayOpen()); };
		void ShowExtra(int selectedId);

	public:
		// The tab is called name, and edits the filter given.
		ItemPanel(Drawing::UI* ui, std::string name, ItemForge::Shared* shared);

		// Puts a rule made elsewhere first in the group in hand and picks it, as the
		// panel next draws. First, so that no wider rule of the group claims its
		// items ahead of it.
		void AddRule(const ItemForge::Rule& rule) { handedRules.push_back(rule); };

		void OnClose();
		std::string GetStatus();
};
