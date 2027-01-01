#pragma once
#include <string>
#include <vector>
#include "ConditionForm.h"
#include "FieldPairs.h"
#include "../Item/ConditionRows.h"
#include "../Item/MadeItem.h"

namespace Drawing {
	class Checkhook;
	class Combohook;
	class Completionhook;
	class Flexhook;
	class Inputhook;
	class Texthook;
}
class FormPage;

// What an item is, for one of the player's own to try the filter on. The item is
// found by typing its name, as a base or as a unique or a piece of a set, and then
// its quality, level, sockets and the rest are fields of their own, each of which
// has only what the item can be. Under them is a row for each stat it has.
//
// There is only the box to find an item in until one has been.
//
// The item is kept as the condition it meets, as MadeItem has it, and what that
// says that no field holds is kept. The rows are made in a page the form is given,
// and handed to that page among the owner's, as ConditionForm's are.
class ItemForm {
	public:
		// Built on the thread that can measure text.
		ItemForm(Drawing::HookGroup* tab, FormPage* page, ConditionForm::Checker checker);

		// Makes the list the stats are picked from. Called once everything else in
		// the tab has been made, so the list is drawn over all of it.
		void BuildPicker() { stats->BuildPicker(); };

		void Load(const std::string& item);

		// Reads back what the item is, and answers whether that has changed.
		bool Collect(std::string& item);

		// Once an item has been picked, gives a unique or a piece of a set its name,
		// where it has none or the name of another, and takes such a name off what is
		// now a plain base. True where the name has changed.
		bool TakeName(std::string& name);

		// Puts the caret in the box an item is found in, once it is shown.
		void FocusSearch() { wantFocus = true; };

		// What is wrong with the stats, or nothing.
		const std::string& Problem() const { return stats->Problem(); };

		// Called every frame, with every item and kind of item there is to name.
		void Sync(const std::vector<ItemNames::Entry>& entries);

		unsigned int NaturalLabelWidth() const;
		// Past the column of labels.
		unsigned int MinWidth() const { return minWidth; };

		// Changes whenever the rows have to be given to the page again.
		std::string LayoutKey() const;

		// Gives the page the rows, their labels in a column so wide. Between the
		// page's Place() and End().
		void AddRows(unsigned int labelWidth);

		// Called every frame once the page is laid out.
		void PlaceOverlays(bool shown);

		// Takes the caret out of every box and shuts whatever is open.
		void Close();
		bool OverlayOpen() const { return stats->OverlayOpen(); };

	private:
		ItemForm(const ItemForm&);
		ItemForm& operator=(const ItemForm&);

		FormPage* page;
		ConditionForm* stats;

		ConditionRows::Rows item;
		MadeItem::Fields shown;			// what the controls hold
		MadeItem::Limits limits;
		std::string called;				// what the item picked is called, or nothing
		std::string has;				// the condition of its stats alone

		// Everything there is to pick, once the game's tables have been read. The list
		// reads it under its own lock, on the thread keys arrive on too.
		std::vector<MadeItem::Choice> choices;
		int picked;						// the choice just picked, or -1
		int naming;						// and the one a name has not yet been taken from
		bool wantFocus;
		bool notFound;					// nothing goes by what is typed

		Drawing::Flexhook* itemRow;
		Drawing::Flexhook* noneRow;
		Drawing::Flexhook* kindRow;
		Drawing::Flexhook* socketsRow;
		std::vector<std::pair<Drawing::Flexhook*, Drawing::Texthook*>> labels;
		FieldPairs fields;
		unsigned int labelWidth, minWidth;

		Drawing::Inputhook* itemBox;
		Drawing::Completionhook* itemList;
		Drawing::Combohook* qualityBox;
		Drawing::Inputhook* levelBox;
		Drawing::Combohook* socketsBox;
		Drawing::Checkhook* etherealCheck;
		Drawing::Checkhook* identifiedCheck;
		Drawing::Checkhook* runewordCheck;

		// What the controls are bound to. The qualities offered are those from the first
		// the item drops as.
		unsigned int qualityIndex, qualityFirst, socketsIndex;
		unsigned int socketsOffered;
		bool ethereal, identified, runeword;

		void ReadChoices();
		void Take(const MadeItem::Fields& now);
		void Show();
		MadeItem::Fields ReadControls();
};
