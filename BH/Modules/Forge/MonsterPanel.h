#pragma once
#include <string>
#include <utility>
#include <vector>
#include "FieldPairs.h"
#include "MarkerPanel.h"
#include "../Maphack/MonsterMarks.h"

namespace Drawing {
	class Buttonhook;
	class Checkhook;
	class Combohook;
	class Inputhook;
	class Listhook;
	class Texthook;
}

// The Forge's Monsters tab: the marker each rank of monster starts from, which
// are the registry's and are listed and edited as any tab's markers are, and
// under them the rules, which this panel lists, adds, orders and edits.
//
// A rule is edited as an item's is: its name, then its look, then what it
// matches. The look is the same editor every marker has, here able to leave the
// icon or the line as it finds it. What it matches is the monsters it is for,
// their rank, the difficulty, a modifier and a level.
//
// A rule just made, here or handed over by another window, is one the window's
// footer offers to discard, which takes it back out, or to confirm. It is a rule
// like any other once it is confirmed, saved or left for another row.
//
// The controls edit a copy of the rule in hand, which is put back into the
// list whenever it differs. Nothing holds a pointer into the list itself, so the
// list can be reordered, reverted or reloaded under the panel.
class MonsterPanel : public MarkerPanel {
	private:
		MonsterMarks::RuleList* rules;
		std::vector<MonsterMarks::Rule> model;	// the rules as last taken or given
		unsigned int seenRevision;
		unsigned int modelStamp;				// moves on whenever the model changes
		bool built;

		// The rule in hand, as the controls hold it. Its style keeps what was
		// last chosen for a part that is switched to unchanged, which the list's
		// own copy does not.
		int editingIndex;						// into the model, -1 for none
		MonsterMarks::Rule editing;
		bool rank[MonsterMarks::RankCount];
		bool difficulty[MonsterMarks::DifficultyCount];
		unsigned int modifierIndex;
		std::vector<std::pair<unsigned int, unsigned int>> modifierValues;	// kind and id, by option
		MapIconStyle editingBase;				// what the rule is shown laid over

		// What each rule's row says, worked out when the model or the names
		// it is said with change.
		std::vector<std::string> rowLabels;
		std::vector<std::string> rowHelps;
		unsigned int labelsStamp;
		size_t labelsNames;

		// What edits a rule, laid down the editor's column and put away whole
		// while a rank is picked: its name, how it is drawn, and a row for each
		// thing it matches.
		Drawing::Flexhook* form;
		Drawing::Inputhook* nameBox;
		std::string shownPlaceholder;
		Drawing::Inputhook* monstersBox;
		Drawing::Checkhook* rankChecks[MonsterMarks::RankCount];
		Drawing::Checkhook* difficultyChecks[MonsterMarks::DifficultyCount];
		Drawing::Combohook* modifierBox;
		Drawing::Inputhook* minBox;
		Drawing::Texthook* toLabel;
		Drawing::Inputhook* maxBox;
		FieldPairs fields;
		Drawing::MapIconhook* editor;
		Drawing::Buttonhook* addAction;

		// Whether the rule in hand was just made and has not been kept, and the
		// row picked as it was made, or -1 where that is no longer the row it was.
		bool creating = false;
		int createdFrom = -1;

		// The monsters to pick from, hanging under their box while it is typed in.
		Drawing::Listhook* picker;
		bool pickerOpen;
		int pickClicked = -1;				// the row of it clicked and not yet acted on
		std::string pickerText;				// what the list was last filled for
		std::vector<int> pickerEntries;		// the entry each of its rows stands for, -1 for none
		std::string summary;				// what the box says while the list is shut
		std::vector<unsigned int> summaryMonsters, summaryUniques;
		bool summaryHerd;
		size_t summaryNames;
		unsigned int summaryRoom;			// the pixels across the box had for it

		// Asked for by a click, which is not on the thread the list is changed
		// on, and done as the panel next draws.
		bool wantAdd;
		bool createCancelled = false, createKept = false;
		bool wantNameFocus = false;	// the rule in hand was just made, and is to be named
		int menuDelete = -1;		// the id of the row Delete was picked for from its menu, or -1
		int removeConfirmed;	// the rule the dialog was answered for, or -1
		std::vector<MonsterMarks::Rule> handedRules;	// by another window, to be put in

		unsigned int rankWidth, difficultyWidth, modifierWidth, levelWidth, conditionsWidth;

		void BuildControls();
		void TakeRules();
		void Commit();
		void LoadEditing(int index);
		void BeginCreating(int from);
		void RemoveEditing(int pick);
		void ShowName(const std::string& name);
		void CollectEditing();
		void DoRequests();
		void RefreshLabels();
		void UpdatePlaceholder();
		void UpdateSummary(bool force);

		bool Chosen(unsigned int entry);
		void OpenPicker();
		void FillPicker();
		void TogglePick(int row);
		void ClosePicker();
		bool PickerHasMouse();
		void UpdatePicker();

		MapIconStyle ShownStyle(const MonsterMarks::Rule& rule);


	protected:
		void Sync();
		std::string MarkersCaption();
		void AppendRows(std::vector<MarkerListRow>& rows);
		void MeasureExtra(unsigned int& labelWidth, unsigned int& detailMinWidth,
			unsigned int& detailHeight, unsigned int& listMinHeight);
		void ShowExtra(int selectedId);
		bool OverlayOpen() { return pickerOpen; };

	public:
		// The tab is called name, shows the markers registered under category,
		// and edits the rules given.
		MonsterPanel(Drawing::UI* ui, std::string name, Settings::Section section,
			MonsterMarks::RuleList* rules);

		// Puts a rule made elsewhere last in the list and picks it, as the panel
		// next draws. Last, so that what it sets wins over every rule before it.
		void AddRule(const MonsterMarks::Rule& rule) { handedRules.push_back(rule); };

		std::string InHand() { return creating && editingIndex >= 0 ? "New rule" : ""; };
		void DiscardInHand() { createCancelled = true; };
		void ConfirmInHand() { createKept = true; };

		void OnClose();
};
