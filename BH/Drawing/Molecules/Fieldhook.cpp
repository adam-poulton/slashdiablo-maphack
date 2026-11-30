#include "Fieldhook.h"

using namespace Drawing;

Fieldhook::Fieldhook(HookGroup* group, std::string text, int labelWidth) :
		Flexhook(group, Flexhook::Column) {
	SetGap(Tokens::Space::XXS);

	line = Add(new Flexhook(GetContent(), Flexhook::Row));
	line->SetGap(Tokens::Space::S);
	label = line->Add(new Texthook(line->GetContent(), 0, 0, "%s", text.c_str()),
		Rule::Fixed(labelWidth));
	label->SetColor(Tokens::Text::Label);

	// Under the control rather than under the label, which it is not about.
	under = Add(new Flexhook(GetContent(), Flexhook::Row));
	under->AddSpace(labelWidth + Tokens::Space::S);
	note = under->Add(new Texthook(under->GetContent(), 0, 0, ""));
	under->SetActive(false);
}

void Fieldhook::SetHint(std::string text) {
	hint = text;
	ShowNote();
}

void Fieldhook::SetError(std::string text) {
	error = text;
	ShowNote();
}

void Fieldhook::ShowNote() {
	const std::string& said = error.empty() ? hint : error;
	note->SetText("%s", said.c_str());
	note->SetColor(error.empty() ? Tokens::Text::Muted : Tokens::Text::Danger);
	under->SetActive(!said.empty());
}
