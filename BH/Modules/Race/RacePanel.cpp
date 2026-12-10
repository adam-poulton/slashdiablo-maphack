#include "RacePanel.h"
#include "EditPage.h"
#include "RunPage.h"

using namespace Drawing;

RacePanel::RacePanel(UI* ui) : UIPanel("Race", ui), editing(false) {
	run = new RunPage(tab);
	edit = new EditPage(tab);
	edit->SetShown(false);
}

RacePanel::~RacePanel() {
	delete run;
	delete edit;
}

void RacePanel::ShowRun() {
	if (!editing)
		return;
	edit->Leave();
	edit->SetShown(false);
	run->SetShown(true);
	editing = false;
}

void RacePanel::OnDraw() {
	if (!IsActive()) {
		// A caret left in a box that is not drawn would go on taking the keys.
		if (editing)
			edit->Leave();
		return;
	}

	const unsigned int width = tab->GetXSize();
	const unsigned int height = tab->GetYSize();
	if (editing) {
		edit->Draw(width, height, run->GetRoutesWidth());
		bool cancel = false;
		if (!edit->TakeDone(cancel))
			return;
		ShowRun();
		if (cancel)
			run->CancelMade();
	}

	run->Draw(width, height);
	std::string id;
	bool made = false;
	if (run->TakeEdit(id, made)) {
		run->SetShown(false);
		edit->SetShown(true);
		edit->Begin(id, made);
		editing = true;
		edit->Draw(width, height, run->GetRoutesWidth());
	}
}

// A window opened again is opened on its routes and the run, not on whichever
// route was last being changed.
void RacePanel::OnClose() {
	ShowRun();
}

bool RacePanel::OnKey(bool up, BYTE key) {
	return editing && edit->OnKey(up, key);
}

std::string RacePanel::GetStatus() {
	return editing ? edit->GetStatus() : run->GetStatus();
}

std::string RacePanel::InHand() {
	return !editing ? "" : edit->IsMade() ? "New route" : "Editing route";
}

bool RacePanel::CanDiscardInHand() {
	return editing && edit->CanDiscard();
}

void RacePanel::DiscardInHand() {
	if (editing)
		edit->Discard();
}

void RacePanel::ConfirmInHand() {
	if (editing)
		edit->Confirm();
}

unsigned int RacePanel::GetMinWidth() {
	return RunPage::MinWidth();
}

unsigned int RacePanel::GetMinHeight() {
	return RunPage::MinHeight();
}
