#pragma once
#include <string>
#include <utility>
#include <vector>
#include "MarkerPanel.h"
#include "../Item/ConditionRows.h"
#include "../Item/ItemForge.h"
#include "../Item/ItemForgeShared.h"

namespace Drawing {
	class Checkhook;
	class Combohook;
	class Inputhook;
	class Texthook;
}

// The Forge's Items tab: the tiers an item's look comes from, and under them
// the rules that say which items are shown, in which tier, and which are hidden.
//
// A tier is edited as its look: what an item in it is called, how it is marked
// on the map, how it is announced. A rule is edited on two pages, what it
// matches and then how it looks, where each part of the look is the tier's
// unless the rule is ticked as having its own. Under either is the item as the
// game would name it, shown on an item made up to fit.
//
// The controls edit a copy of the tier or rule in hand, which is put back into
// the filter whenever it differs. Nothing holds a pointer into the filter
// itself, so it can be reordered, reverted or reloaded under the panel.
class ItemPanel : public MarkerPanel {
	private:
		enum Kind { NoKind, TierKind, RuleKind };
		enum Page { MatchesPage, LookPage };

		ItemForge::Shared* shared;
		ItemForge::Filter model;		// the filter as last taken or given
		unsigned int seenRevision;
		unsigned int modelStamp;		// moves on whenever the model changes
		bool built;

		// What is in hand, and where it is in the model.
		Kind editingKind;
		int editingTier;
		int editingGroup, editingRule;
		unsigned int page;				// a Page

		// The tier in hand, as the controls hold it.
		ItemForge::Tier tier;

		// The rule in hand. Its rows are what its condition was read into when
		// it was taken up, and its style keeps what was last chosen for a part
		// that is handed back to the tier.
		ItemForge::Rule rule;
		ConditionRows::Rows rows, loadedRows;
		bool ownLabel, ownPing, ownNotify, ownTracking;
		bool ruleSetsIcon;
		unsigned int ruleLine;			// a MapIconOverride::Line
		MapIconStyle ruleStyle, ruleBase;
		std::string conditionProblem;

		// What the dropdowns hold, as places in their lists.
		unsigned int pingIndex, notifyIndex, tierIndex, doesIndex, qualityIndex,
			etherealIndex;
		std::vector<int> notifyValues;	// the notification each option stands for
		bool tracked;					// the tick is for being tracked, the look for not
		bool enabled;

		Drawing::Texthook* nameLabel;
		Drawing::Inputhook* nameBox;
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
		Drawing::MapIconhook* tierEditor;
		Drawing::MapIconhook* ruleEditor;		// for a rule in a tier, laid over the tier's
		Drawing::MapIconhook* loneEditor;		// for a rule in none, which has its own

		Drawing::Texthook* matchesTab;
		Drawing::Texthook* lookTab;
		Drawing::Texthook* doesLabel;
		Drawing::Combohook* doesBox;
		Drawing::Checkhook* enabledCheck;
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
		Drawing::Texthook* descriptionLabel;
		Drawing::Inputhook* descriptionBox;

		Drawing::Texthook* previewLabel;
		Drawing::Texthook* previewText;
		Drawing::Texthook* previewDescription;
		unsigned int previewStamp;		// the model the preview was last worked out for
		unsigned int previewPage;

		Drawing::Texthook* addTierAction;
		Drawing::Texthook* addRuleAction;
		Drawing::Texthook* upAction;
		Drawing::Texthook* downAction;
		Drawing::Texthook* removeAction;

		// Asked for by a click, which is not on the thread the filter is changed
		// on, and done as the panel next draws.
		bool wantAddTier, wantAddRule, wantRemove;
		int wantMove;
		int wantPage;			// a Page, or -1
		bool removeAsked;		// asked once, and done when asked again

		// Where each rule is in the model, in the order the list shows them.
		std::vector<std::pair<unsigned int, unsigned int>> ruleAt;
		std::vector<std::string> ruleLabels;
		unsigned int labelsStamp;

		unsigned int pingWidth, notifyWidth, tierWidth, doesWidth, qualityWidth,
			etherealWidth, boundWidth, ownWidth;

		void BuildControls();
		void TakeModel();
		void Commit();
		void RefreshRules();
		int FlatIndex(int group, int index) const;

		void LoadTier(int index);
		void LoadRule(int group, int index);
		void LoadNothing();
		void DropFocus();
		void CollectTier();
		void CollectRule();
		void DoRequests();
		void UpdateActions();
		void UpdatePreview();
		void ShowLook(const ItemForge::Look& look, unsigned int parts);

		void FillNotifyOptions(int held);
		void FillTierOptions();

		static bool OnAddTierClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnAddRuleClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnUpClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnDownClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnRemoveClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnMatchesClicked(bool up, Drawing::Hook* hook, void* self);
		static bool OnLookClicked(bool up, Drawing::Hook* hook, void* self);

	protected:
		void Sync();
		bool ListsWithoutMarkers() { return true; };
		void AppendRows(std::vector<MarkerListRow>& rows);
		void MeasureExtra(unsigned int& listWidth, unsigned int& labelWidth,
			unsigned int& detailMinWidth, unsigned int& detailHeight,
			unsigned int& listMinHeight);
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
