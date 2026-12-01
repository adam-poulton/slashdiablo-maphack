#pragma once
#include <set>
#include <string>
#include <vector>
#include "../Item/ConditionRows.h"
#include "../Item/ItemNames.h"
#include "../../Drawing/Hook.h"

namespace Drawing {
	class Checkhook;
	class Combohook;
	class Flexhook;
	class Inputhook;
	class Listhook;
	class Scrollhook;
	class Texthook;
}

// What a rule, a group or a name part matches, as a form: a row for each thing
// a condition commonly asks, in a box that scrolls, since there are more of
// them than a window has room for.
//
// The form holds the rows as its controls have them. It is filled from rows
// read out of a condition and read back into rows, and knows nothing of the
// condition itself or of what the rows belong to.
//
// Items are picked by name from a list that hangs under their box while it is
// typed in, as are the skills a stat row names. A stat row asks a number of one
// stat, and there are as many of them as are added; each is asked as well as
// the row before it, or as an alternative to it.
class ConditionForm {
	public:
		// The rows there are, in the groups they can be shown in.
		enum Section {
			ItemRows = 1 << 0,		// what the item is
			StatRows = 1 << 1,		// the numbers asked of it
			GameRows = 1 << 2,		// the game it drops in
			MoreRow = 1 << 3,		// whatever else, as it is written
			AllRows = (1 << 4) - 1
		};

		// Built on the thread that can measure text. The controls are made in the
		// tab, in a box of their own.
		explicit ConditionForm(Drawing::HookGroup* tab);

		// Makes the list the pickers share. Called once everything else in the
		// tab has been made, so the list is drawn over all of it.
		void BuildPicker();

		void Load(const ConditionRows::Rows& rows);
		void Read(ConditionRows::Rows& into);

		// Called every frame: does what was clicked for, and keeps the lists
		// under the boxes that open them in step with what is typed. entries is
		// every item and kind of item there is to pick.
		void Sync(const std::vector<ItemNames::Entry>& entries);

		// The column the form's labels need, so whoever lays it out can share
		// one column with rows of its own.
		unsigned int NaturalLabelWidth();

		// The width its dropdowns of one choice share, which is the widest of
		// them, so they end in one column. Whoever lays the form out can widen
		// it to match dropdowns of its own over the form.
		unsigned int ChoiceWidth() const { return choiceWidth; };
		void SetChoiceWidth(unsigned int width);

		// Shows the form in the box given, or puts it away.
		void Layout(bool shown, unsigned int x, unsigned int y, unsigned int width,
			unsigned int height, unsigned int labelWidth, unsigned int sections);

		// What is wrong with the condition the rows amount to, said under them.
		void SetProblem(const std::string& problem);

		// Takes the caret out of every box and shuts the list.
		void Close();

		// Whether a list is open over the tab.
		bool OverlayOpen() const { return pickerOpen; };

		// What the game calls a skill, or nothing where it has none.
		static std::string SkillName(int skill);

	private:
		ConditionForm(const ConditionForm&);
		ConditionForm& operator=(const ConditionForm&);

		// One stat row's controls and what they hold.
		struct StatWidget {
			ConditionForm* form;
			unsigned int index;

			// Its rows: the stat and what takes it out, which of them for a stat
			// there are several of, and how much of it.
			Drawing::Flexhook* head;
			Drawing::Flexhook* param;
			Drawing::Flexhook* amount;

			Drawing::Texthook* join;		// "Has", then "and" or "or", which is clicked to change
			Drawing::Combohook* kind;
			Drawing::Texthook* remove;
			Drawing::Combohook* tab;
			Drawing::Combohook* classes;
			Drawing::Inputhook* skillBox;
			Drawing::Inputhook* numberBox;
			Drawing::Inputhook* sumBox;
			Drawing::Inputhook* rawBox;
			Drawing::Combohook* op;
			Drawing::Inputhook* value;

			unsigned int kindIndex, opIndex, tabIndex, classIndex;
			int skill;
			std::vector<std::string> sumWords;	// the stats added together, for a sum
			std::string sumShown;				// what its box says while its list is shut
			bool orPrevious;
		};

		// A box whose list of names is picked from, and what is picked there.
		enum Target { NoTarget, ItemsTarget, NotItemsTarget, SkillTarget, SumTarget };

		struct Skill {
			int number;
			std::string name;
			std::string search;
		};

		Drawing::HookGroup* tab;
		Drawing::Scrollhook* box;
		Drawing::HookGroup* content;
		std::vector<Drawing::Hook*> all;		// every control in the box

		// Every row of the form, a container built into the scrolling box, with
		// what stands in the labels' column on each row that has something
		// there, and the rows that start past that column with nothing in it.
		std::vector<Drawing::Flexhook*> rows;
		std::vector<std::pair<Drawing::Flexhook*, Drawing::Hook*>> labelled;
		std::vector<Drawing::Flexhook*> indented;

		Drawing::Flexhook* itemsRow;
		Drawing::Flexhook* notItemsRow;
		Drawing::Flexhook* qualityRow;
		Drawing::Flexhook* gradeRow;
		Drawing::Flexhook* etherealRow;
		Drawing::Flexhook* identifiedRow;
		Drawing::Flexhook* runewordRow;
		Drawing::Flexhook* makeRow;
		Drawing::Flexhook* gemTypeRow;
		Drawing::Flexhook* gameRow;
		Drawing::Flexhook* difficultyRow;
		Drawing::Flexhook* moreRow;
		Drawing::Flexhook* problemRow;
		Drawing::Flexhook* addStatRow;
		std::string laidOut;					// what the rows were last laid out for
		unsigned int laidOutSections;			// and which of them were shown

		Drawing::Texthook* itemsLabel;
		Drawing::Inputhook* itemsBox;
		Drawing::Texthook* notItemsLabel;
		Drawing::Inputhook* notItemsBox;
		Drawing::Texthook* qualityLabel;
		Drawing::Combohook* qualityBox;
		Drawing::Texthook* gradeLabel;
		Drawing::Checkhook* gradeChecks[3];
		Drawing::Texthook* etherealLabel;
		Drawing::Combohook* etherealBox;
		Drawing::Texthook* identifiedLabel;
		Drawing::Combohook* identifiedBox;
		Drawing::Texthook* runewordLabel;
		Drawing::Combohook* runewordBox;
		Drawing::Texthook* makeLabel;
		Drawing::Combohook* makeBox;
		Drawing::Texthook* gemTypeLabel;
		Drawing::Combohook* gemTypeBox;
		Drawing::Texthook* gameLabel;
		Drawing::Combohook* gameBox;
		Drawing::Texthook* difficultyLabel;
		Drawing::Combohook* difficultyBox;
		Drawing::Texthook* moreLabel;
		Drawing::Inputhook* moreBox;
		Drawing::Texthook* problemText;
		Drawing::Texthook* addStat;

		std::vector<Drawing::Combohook*> choices;	// the dropdowns of one choice
		unsigned int choiceWidth;

		// A row of two numbers something lies between.
		struct Bounds {
			Drawing::Flexhook* row;
			Drawing::Texthook* label;
			Drawing::Inputhook* min;
			Drawing::Texthook* to;
			Drawing::Inputhook* max;
			unsigned int digits;
		};
		Bounds sockets, level, filter, character;

		// A row of two named steps something lies between, such as runes. Each
		// dropdown's index is the step's number, 0 for no bound.
		struct Steps {
			Drawing::Flexhook* row;
			Drawing::Texthook* label;
			Drawing::Combohook* min;
			Drawing::Texthook* to;
			Drawing::Combohook* max;
			unsigned int minIndex, maxIndex;
			unsigned int seenMin, seenMax;	// as they were last brought into step
		};
		Steps rune, gem;

		unsigned int qualityIndex, etherealIndex, identifiedIndex, runewordIndex, makeIndex,
			gemTypeIndex, gameIndex, difficultyIndex;
		bool grade[3];
		std::string problem;

		std::vector<std::string> itemWords, notItemWords;
		std::string itemsShown, notItemsShown;		// what each box says while its list is shut

		std::vector<StatWidget*> stats;				// made as they are needed, and kept
		unsigned int statCount;						// how many of them are rows now

		// Asked for by a click, which is not on the thread the rows are changed
		// on, and done as the form is next brought into step.
		bool wantAddStat;
		int wantRemoveStat, wantJoinStat;

		const std::vector<ItemNames::Entry>* entries;
		std::vector<Skill> skills;

		Drawing::Listhook* picker;
		bool pickerOpen;
		int pickClicked = -1;	// the row of it clicked and not yet acted on
		Target target;
		unsigned int targetStat;					// the stat row, for a skill or a sum
		Drawing::Inputhook* targetBox;
		std::string pickerText;						// what the list was last filled for
		std::vector<std::string> pickerWords;		// the word each row stands for, empty for none
		std::vector<int> pickerSkills;				// or the skill, -1 for none

		Bounds MakeBounds(const char* label, unsigned int digits);
		void LoadBounds(Bounds& bounds, int min, int max);
		void ReadBounds(Bounds& bounds, int& min, int& max);
		void MakeSteps(Steps& steps, const char* label, unsigned int count,
			const char* (*name)(unsigned int));
		static void LoadSteps(Steps& steps, int min, int max);
		static void ReadSteps(const Steps& steps, int& min, int& max);
		static void KeepInOrder(Steps& steps);
		static void MarkBackwards(Drawing::Texthook* label, int min, int max);
		Drawing::Hook* Own(Drawing::Hook* hook);

		// A row of the form: one starting with a label in the labels' column,
		// and one starting past that column.
		Drawing::Flexhook* MakeRow();
		Drawing::Flexhook* MakeLabelled(const char* label, Drawing::Texthook** made);
		Drawing::Flexhook* MakeIndented();

		StatWidget* MakeStat(unsigned int index);
		void EnsureStats(unsigned int count);
		void LoadStat(StatWidget& widget, const ConditionRows::StatRow& row);
		bool ReadStat(StatWidget& widget, ConditionRows::StatRow& row);
		void CopyStat(StatWidget& onto, StatWidget& from);
		void ClearStat(StatWidget& widget);
		unsigned int ParamOf(const StatWidget& widget) const;

		void EnsureSkills();
		std::vector<std::string>& WordsOf(Target which);
		std::string Summary(Target which);
		void ShowSummaries();
		void OpenPicker(Target which, unsigned int stat, Drawing::Inputhook* box);
		void FillPicker();
		void TakePick(int row);
		void ClosePicker();
		bool PickerHasMouse();
		void UpdatePicker();
		void PlacePicker();

};
