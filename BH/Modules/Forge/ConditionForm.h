#pragma once
#include <string>
#include <vector>
#include "../Item/ConditionBuilder.h"
#include "../Item/ConditionRows.h"
#include "../Item/ItemNames.h"
#include "../../Drawing/Hook.h"

namespace Drawing {
	class Combohook;
	class Flexhook;
	class Inputhook;
	class Listhook;
	class Menuhook;
	class Texthook;
}
class FormPage;

// What a rule or a name part matches, built up a piece at a time: a list of the
// things asked, each on a row of its own, to which another is added from a menu
// of the kinds there are. Only what is asked is on the page.
//
// A list asks for all of what is in it or for any of it, which its head says and
// changes, and can hold another list, set in under it. A piece of a condition
// that no kind holds is a row of its own, kept as it is written.
//
// The rows are the form's own, made in a page it is given and handed to that
// page among the owner's other rows. The form is filled from a condition and
// writes one back, and knows nothing of what the condition belongs to.
//
// Items are picked by name from a list that hangs under their box while it is
// typed in, as are the skills a stat names and the stats a sum adds.
class ConditionForm {
	public:
		// What the form is for: a condition, of lists within lists; or one item
		// described, by at most one thing of each kind that says what an item is.
		enum Use { Asks, Describes };

		// Built on the thread that can measure text. The list the pickers share
		// is made in the tab, and the rows in the page.
		ConditionForm(Drawing::HookGroup* tab, FormPage* page, Use use);

		// Makes the list the pickers share. Called once everything else in the
		// tab has been made, so the list is drawn over all of it.
		void BuildPicker();

		void Load(const std::string& condition);

		// Writes the condition the rows now amount to, where they ask something
		// other than they did when they were last loaded or collected. A
		// condition that is only looked at is left as it was written.
		bool Collect(std::string& condition);

		// The rows as they are now, as rows of the old form: for making up an
		// item that fits them.
		ConditionRows::Rows Rows();

		// Called every frame: does what was clicked for, and keeps the lists
		// under the boxes that open them in step with what is typed. entries is
		// every item and kind of item there is to pick.
		void Sync(const std::vector<ItemNames::Entry>& entries);

		// The column the rows' labels need, for sharing one with the owner's rows.
		unsigned int NaturalLabelWidth() const { return labelWidth; };

		// Changes whenever the rows have to be given to the page again.
		std::string LayoutKey() const { return std::to_string(generation); };

		// Gives the page the rows, their labels in a column so wide. Between the
		// page's Place() and End().
		void AddRows(unsigned int labelWidth);

		// Called every frame once the page is laid out: puts the open list under
		// its box, or with the page put away shuts whatever is open.
		void PlaceOverlays(bool shown);

		// Takes the caret out of every box and shuts the list and the menu.
		void Close();

		// Whether a list or the menu is open over the tab.
		bool OverlayOpen() const;

		// What the game calls a skill, or nothing where it has none.
		static std::string SkillName(int skill);

	private:
		ConditionForm(const ConditionForm&);
		ConditionForm& operator=(const ConditionForm&);

		// One row: the head of a list, or one thing asked, with the controls
		// that say what and what they hold.
		struct Line {
			ConditionForm* form;
			Line* parent;
			std::vector<Line*> children;	// a list's
			bool list;
			unsigned int inset;				// how many lists its row is set in under
			ConditionBuilder::Kind kind;	// a term's

			Drawing::Flexhook* row;
			Drawing::Texthook* label;
			std::vector<Drawing::Inputhook*> boxes;

			// A list's head: all of or any of, and what adds to it.
			unsigned int anyIndex;
			Drawing::Texthook* addLink;

			// Items picked by name.
			Drawing::Inputhook* wordsBox;
			std::vector<std::string> words;
			std::string wordsShown;			// what the box says while its list is shut

			unsigned int choiceIndex;		// one of a few things
			bool grade[3];

			// Two numbers something lies between, or two named steps, where each
			// dropdown's index is the step's number and 0 is no bound.
			Drawing::Inputhook* minBox;
			Drawing::Inputhook* maxBox;
			Drawing::Combohook* minStep;
			Drawing::Combohook* maxStep;
			unsigned int minIndex, maxIndex;
			unsigned int seenMin, seenMax;	// as they were last brought into step

			// A number asked of a stat: the stat, which of them for a stat there
			// are several of, and how much of it.
			Drawing::Combohook* tab;
			Drawing::Combohook* classes;
			Drawing::Inputhook* skillBox;
			Drawing::Inputhook* numberBox;
			Drawing::Inputhook* sumBox;
			Drawing::Inputhook* rawBox;
			Drawing::Inputhook* value;
			unsigned int kindIndex, opIndex, tabIndex, classIndex;
			int skill;
			std::vector<std::string> sumWords;	// the stats added together, for a sum
			std::string sumShown;				// what its box says while its list is shut
			unsigned int paramShown;			// what the stat's row was last laid out to ask besides

			Drawing::Inputhook* textBox;	// as the filter writes it
		};

		// A box whose list of names is picked from.
		enum Target { NoTarget, WordsTarget, SkillTarget, SumTarget };

		struct Skill {
			int number;
			std::string name;
			std::string search;
		};

		Drawing::HookGroup* tab;
		FormPage* page;
		Use use;

		Line* top;
		std::vector<Line*> lines;			// every row there is
		Drawing::Flexhook* emptyRow;		// what the page says while nothing is asked
		ConditionBuilder::Node loaded;		// what the rows asked when last loaded or collected
		unsigned int generation;
		Line* reveal;						// brought into view as the rows are next given

		unsigned int labelWidth;
		unsigned int choiceWidth;			// the dropdowns of one choice share the widest

		// Asked for by a click, and done as the form is next brought into step.
		Line* wantMenu;
		Line* wantAddTo;
		int wantAddKind;					// a ConditionBuilder::Kind, or -1
		Line* wantAddList;
		Line* wantRemove;

		Drawing::Menuhook* menu;
		std::vector<ConditionBuilder::Kind> menuKinds;	// what each of its rows adds

		const std::vector<ItemNames::Entry>* entries;
		std::vector<Skill> skills;

		Drawing::Listhook* picker;
		bool pickerOpen;
		int pickClicked;					// the row of it clicked and not yet acted on
		Target target;
		Line* targetLine;
		Drawing::Inputhook* targetBox;
		std::string pickerText;						// what the list was last filled for
		std::vector<std::string> pickerWords;		// the word each row stands for, empty for none
		std::vector<int> pickerSkills;				// or the skill, -1 for none

		bool Alive(const Line* line) const;
		Line* NewLine(Line* parent, bool list);
		Line* MakeList(Line* parent, bool any);
		Line* MakeTerm(Line* parent, ConditionBuilder::Kind kind);
		void AddGuides(Line& line);
		void AddRemove(Line& line);
		void Free(Line* line);
		Line* Build(Line* parent, const ConditionBuilder::Node& node);
		void LoadTerm(Line& line, const ConditionBuilder::Node& node);
		ConditionBuilder::Node ReadLine(Line& line);
		void AddLine(Line& line, unsigned int labelWidth);
		void OpenMenu(Line& list);
		void DoRequests();

		void LoadStat(Line& line, const ConditionRows::StatRow& row);
		bool ReadStat(Line& line, ConditionRows::StatRow& row);
		void ClearStat(Line& line);
		unsigned int ParamOf(const Line& line) const;
		void ShowParam(Line& line);
		static void KeepInOrder(Line& line);

		void EnsureSkills();
		std::vector<std::string>& WordsOf(Target which);
		void ShowSummaries();
		void OpenPicker(Target which, Line* line, Drawing::Inputhook* box);
		void FillPicker();
		void TakePick(int row);
		void ClosePicker();
		bool PickerHasMouse();
		void UpdatePicker();
		void PlacePicker();
};
