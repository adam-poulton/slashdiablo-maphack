#pragma once
#include <string>
#include "../Layout/Flexhook.h"
#include "../Basic/Texthook/Texthook.h"

namespace Drawing {
	// One line of a form: what the control is called, the control, and under it
	// a note. The note is a hint about what goes in the control until something
	// is wrong with what is in it, and then it says what, in red, in the place
	// the reader was already looking for help.
	//
	// The labels of a form's fields are given one width between them, so the
	// controls start in one column however long each label is. The control is
	// built into GetControlGroup() and handed to SetControl(), and takes
	// whatever of the line the label leaves unless its rule says otherwise.
	//
	// A field is a container, and goes in a column of them.
	class Fieldhook : public Flexhook {
		private:
			Flexhook* line;
			Flexhook* under;
			Texthook* label;
			Texthook* note;
			std::string hint, error;

			void ShowNote();

		public:
			Fieldhook(HookGroup* group, std::string label, int labelWidth);

			HookGroup* GetControlGroup() { return line->GetContent(); };

			template <class Control> Control* SetControl(Control* control, Rule rule = Rule::Grow()) {
				return line->Add(control, rule);
			};

			void SetLabel(std::string text) { label->SetText("%s", text.c_str()); };
			void SetHint(std::string text);

			// What is wrong with what the control holds, or nothing where
			// nothing is, which puts the hint back.
			void SetError(std::string text);
			bool HasError() { return !error.empty(); };
	};
};
