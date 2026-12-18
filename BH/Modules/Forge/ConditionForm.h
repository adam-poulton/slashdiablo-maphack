#pragma once
#include <functional>
#include <string>
#include <vector>
#include "../Item/ConditionBuilder.h"
#include "../Item/ConditionRows.h"
#include "../Item/ConditionStats.h"
#include "../Item/GameStats.h"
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
// Each row starts with the word that joins it to the one over it, and or or, so
// the page reads down as a sentence. Things joined the other way from what is
// round them are in a box. A click on a word turns every word of its list, a link
// at the end of a row puts something beside that one row, in a box of their own,
// and a link at the foot of a list adds to it. A piece of a condition that no
// kind holds is a row of its own, kept as it is written.
//
// Under the rows is the condition as the filter writes it, in a box it can be
// typed or pasted into, which the rows then follow; and under that, what is
// wrong with it where something is.
//
// The rows are the form's own, made in a page it is given and handed to that
// page among the owner's other rows. The form is filled from a condition and
// writes one back, and knows nothing of what the condition belongs to. It is
// drawn and laid out the one way wherever it is: an owner says only what its
// menus offer.
//
// Items are picked by name from a list that hangs under their box while it is
// typed in, as are the skills a stat names, the stats a sum adds and the game's
// stats the filter has no word of its own for.
class ConditionForm {
	public:
		// What the form's menus and links add to a condition. A condition that
		// holds something they do not offer is shown as any other is.
		struct Offer {
			std::vector<ConditionBuilder::Kind> kinds;	// in the order the menu lists them
			bool alternatives;		// one thing asked in place of another: or, and a list in a list
			bool once;				// a kind the list already has is not added again, bar a stat
			const char* empty;		// what the page says while nothing is asked
			const char* emptyText;	// and what the box for the text says
		};

		// Everything there is to ask, for a condition something is matched by.
		static Offer Condition();

		// What says what an item is, for a condition one item is made up to fit:
		// one thing of each kind and as many stats as it has, with no alternatives.
		static Offer OneItem();

		// What is wrong with a condition as whoever uses it reads it, or nothing.
		typedef std::function<std::string(const std::string& condition)> Checker;

		// Built on the thread that can measure text. The list the pickers share
		// is made in the tab, and the rows in the page.
		ConditionForm(Drawing::HookGroup* tab, FormPage* page, const Offer& offer, Checker checker);

		// Makes the list the pickers share. Called once everything else in the
		// tab has been made, so the list is drawn over all of it.
		void BuildPicker();

		void Load(const std::string& condition);

		// Adds a row of a kind to the list the rest are in, as its menu does. One
		// to fill in asks nothing until it has been.
		void AddRow(ConditionBuilder::Kind kind);

		// Reads back what is asked, and answers whether that has changed. While
		// the text is being typed it is the condition, and the rows follow it.
		// Otherwise the rows are, and they write it again only where they ask
		// something other than they did when last loaded or collected, so a
		// condition that was pasted in is not put in the rows' order just for
		// being looked at.
		bool Collect(std::string& condition);

		// What is wrong with the condition last loaded or collected: what the
		// checker says of it, or a range of it that runs backwards. Empty where
		// nothing is.
		const std::string& Problem() const { return problem; };

		// Called every frame: does what was clicked for, and keeps the lists
		// under the boxes that open them in step with what is typed. entries is
		// every item and kind of item there is to pick.
		void Sync(const std::vector<ItemNames::Entry>& entries);

		// The column the rows' labels need, with the words that join them ahead of
		// it, for sharing one with the owner's rows.
		unsigned int NaturalLabelWidth() const { return jointWidth + labelWidth; };

		// The least width a page can have and keep a stat and its number on one
		// line.
		unsigned int MinWidth() const { return minWidth; };

		// Changes whenever the rows have to be given to the page again.
		std::string LayoutKey() const { return std::to_string(generation); };

		// Gives the page the rows, then the text and what is wrong with it, their
		// labels in a column so wide. Between the page's Place() and End().
		void AddRows(unsigned int labelWidth);

		// Called every frame once the page is laid out: puts the open list under
		// its box, or with the page put away shuts whatever is open.
		void PlaceOverlays(bool shown);

		// Takes the caret out of every box and shuts the list and the menu.
		void Close();

		// Whether a list or the menu is open over the tab.
		bool OverlayOpen() const;

		// What the game says of the skills and stats a condition names by number.
		static const ConditionStats::Names& GameNames();

	private:
		ConditionForm(const ConditionForm&);
		ConditionForm& operator=(const ConditionForm&);

		class Boxes;
		class RowLink;

		// One row: one thing asked, with the controls that say what and what they
		// hold, or the foot of a list. It is the row of the node of the condition
		// with its tag.
		struct Line {
			unsigned int tag;
			bool list;						// the foot of one
			ConditionBuilder::Kind kind;	// a term's

			Drawing::Flexhook* row;
			Boxes* boxed;					// the part of each box it is in that is behind it
			Drawing::Texthook* label;
			std::vector<Drawing::Inputhook*> boxes;

			// A term's: the word that joins it to the row over it, and the tag of
			// the list whose word that is; and what puts something beside it,
			// where alternatives are offered.
			Drawing::Texthook* joint;
			unsigned int joins;
			bool joinsAll;
			RowLink* splitLink;

			// A foot's: what adds to the list, and what takes the list out.
			Drawing::Texthook* addLink;
			Drawing::Texthook* dropLink;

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
			Drawing::Inputhook* statBox;
			Drawing::Inputhook* sumBox;
			Drawing::Inputhook* rawBox;
			Drawing::Inputhook* value;
			unsigned int kindIndex, opIndex, tabIndex, classIndex;
			int skill;
			int stat;							// by its number, -1 for none picked yet
			int scale;							// how many of it the game holds for one shown
			std::vector<std::string> sumWords;	// the stats added together, for a sum
			std::string sumShown;				// what its box says while its list is shut
			unsigned int paramShown;			// what the stat's row was last laid out to ask besides

			Drawing::Inputhook* textBox;	// as the filter writes it
		};

		// A box whose list of names is picked from.
		enum Target { NoTarget, WordsTarget, SkillTarget, SumTarget, StatTarget };

		struct Skill {
			int number;
			std::string name;
			std::string search;
		};

		Drawing::HookGroup* tab;
		FormPage* page;
		Offer offer;
		Checker checker;

		// How the condition is put together, each node with the tag of its row.
		// What a term asks is in its row's controls, and is read from them.
		ConditionBuilder::Node tree;
		std::vector<Line*> lines;			// every row there is
		unsigned int lastTag;
		Drawing::Flexhook* emptyRow;		// what the page says while nothing is asked
		ConditionBuilder::Node loaded;		// what the rows asked when last loaded or collected
		unsigned int generation;
		unsigned int reveal;				// the row brought into view as the rows are next given

		// The condition as it is written, and what is wrong with it. Each row
		// starts with a label, which is given the column the page's labels share.
		Drawing::Flexhook* asTextRow;
		Drawing::Texthook* asTextLabel;
		Drawing::Inputhook* asTextBox;
		Drawing::Flexhook* problemRow;
		Drawing::Texthook* problemLabel;
		Drawing::Texthook* problemText;
		std::string problem;

		unsigned int jointWidth;			// the column the words that join rows are in
		unsigned int labelWidth;
		unsigned int choiceWidth;			// the dropdowns of one choice share the widest
		unsigned int statWidth;				// the least a dropdown of stats is
		unsigned int minWidth;

		// What a click asks for, done as the form is next brought into step. Each
		// is of the row with a tag, or of none.
		enum Request {
			NoRequest,
			OpenAdd,		// the menu of what can be added to a list
			OpenSplit,		// the menu of what can be put beside a term
			AddKind,
			SplitKind,
			AddPair,		// a list of two to a list
			Flip,
			Remove
		};
		Request wanted;
		unsigned int wantedOf;
		ConditionBuilder::Kind wantedKind;

		Drawing::Menuhook* menu;
		unsigned int menuOf;							// the row it was opened from
		std::vector<ConditionBuilder::Kind> menuKinds;	// what each of its rows adds

		const std::vector<ItemNames::Entry>* entries;
		std::vector<Skill> skills;

		Drawing::Listhook* picker;
		bool pickerOpen;
		unsigned int pickerWidth;			// the least it is, where its box is narrower
		int pickClicked;					// the row of it clicked and not yet acted on
		Target target;
		Line* targetLine;
		Drawing::Inputhook* targetBox;
		std::string pickerText;						// what the list was last filled for
		std::vector<std::string> pickerWords;		// the word each row stands for, empty for none
		std::vector<int> pickerNumbers;				// or the skill's or stat's number, -1 for none

		Line* LineOf(unsigned int tag) const;
		void Ask(Request request, unsigned int tag);
		Line* NewLine(bool list);
		Line* MakeFoot();
		Line* MakeTerm(ConditionBuilder::Kind kind);
		void Free(Line* line);
		void GiveRows(ConditionBuilder::Node& node);
		void DropRows();
		void LoadRows(const std::string& condition);
		void CloseRows();
		void FindProblem(const std::string& condition);
		void LoadTerm(Line& line, const ConditionBuilder::Node& node);
		ConditionBuilder::Node ReadTerm(Line& line);
		void ReadTerms(ConditionBuilder::Node& node);
		ConditionBuilder::Node ReadAll();
		void PlaceLine(Line& line, const ConditionBuilder::Place& place, unsigned int labelWidth);
		void OpenMenu(Line& line, bool split);
		void DoRequest();
		void ColorJoints();

		void LoadStat(Line& line, const ConditionRows::StatRow& row);
		bool ReadStat(Line& line, ConditionRows::StatRow& row);
		void ClearStat(Line& line);
		unsigned int ParamOf(const Line& line) const;
		void ShowParam(Line& line);
		static void KeepInOrder(Line& line);

		static std::string SkillName(int skill);
		static GameStats::Holder HolderOf(const Line& line);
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
