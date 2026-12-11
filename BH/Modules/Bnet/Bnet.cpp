#include "Bnet.h"
#include "../Settings/SettingsRegistry.h"
#include "../../D2Ptrs.h"
#include "../../D2Version.h"
#include "../../BH.h"

// Where D2Client 1.13c keeps the countdown on the notice the lobby is showing and
// the id of that notice. Reached by offset because only joinNoticePatch below
// knows they are there, and only on the version that patch is installed on.
#define NOTICE_FRAMES_113C	0x11C3D0
#define NOTICE_ID_113C		0x119938

// The id the client sets for "failed to join game". Every other notice, the ones
// a lost connection raises among them, keeps the length the client wanted.
#define NOTICE_FAILED_TO_JOIN	6

unsigned int Bnet::failToJoinChoice;
unsigned int Bnet::failToJoin;
unsigned int Bnet::joinNotice;
bool* Bnet::showLastGame;
bool* Bnet::showLastPass;
bool* Bnet::nextInstead;
bool* Bnet::keepDesc;
bool* Bnet::overrideFailToJoin;
bool* Bnet::overrideJoinNotice;
bool* Bnet::quickSaveAndExit;
std::string Bnet::lastName;
std::string Bnet::lastPass;
std::string Bnet::lastDesc;
std::string Bnet::defaultName;
std::string Bnet::defaultPass;
std::string Bnet::defaultDesc;
std::regex Bnet::reg = std::regex("^(.*?)(\\d+)$");

// Fog checks a critical section before every lock it takes, on every Windows
// since NT: the debug record non-null, aligned and naming the section back, the
// lock and recursion counts within sane bounds. A section that fails any of them
// is taken as a sign that memory is already gone, and the client is killed where
// it stands, as Unrecoverable internal error 6FF61787. That number is the return
// address inside the check and reads the same whichever test failed.
//
// Stood down for the session, so no lock is checked and none of those can be
// raised. The check is not necessarily wrong when it fires: the first thing it
// asks is whether the section still has a debug record, which is what deleting a
// section takes away, and a section that has been deleted can usually still be
// entered. So this buys a client that carries on in place of one that stops, and
// gives up the only notice that a lock was ever in that state.
Patch* fog10251Patch = new Patch(Jump, FOG, { 0x11690, 0x11690 }, (int)Bnet::FOG10251Patch, 5);

Patch* bnetLobbyPatch = new Patch(Jump, D2MULTI, { 0xBC00, 0xF9B0 }, (int)Bnet::BnetLobbyAdBlockPatch, 5);

Patch* nextGame1 = new Patch(Call, D2MULTI, { 0x14D29, 0xADAB }, (int)Bnet::NextGamePatch, 5);
Patch* nextGame2 = new Patch(Call, D2MULTI, { 0x14A0B, 0xB5E9 }, (int)Bnet::NextGamePatch, 5);
Patch* nextPass1 = new Patch(Call, D2MULTI, { 0x14D64, 0xADE6 }, (int)Bnet::NextPassPatch, 5);
Patch* nextPass2 = new Patch(Call, D2MULTI, { 0x14A46, 0xB624 }, (int)Bnet::NextPassPatch, 5);

Patch* gameDesc = new Patch(Call, D2MULTI, { 0x14D8F, 0xB64F }, (int)Bnet::GameDescPatch, 5);

Patch* ftjPatch = new Patch(Call, D2CLIENT, { 0x4363E, 0x443FE }, (int)FailToJoin_Interception, 6);

// Stands in for the store that starts the countdown on a lobby notice. Only the
// 1.13c store has been found, and a patch with no offset for the running version
// is not installed, so on 1.13d a notice keeps the length the client gives it.
Patch* joinNoticePatch = new Patch(Call, D2CLIENT, { 0x4358B, 0 }, (int)JoinNotice_Interception, 10);

Patch* removePass = new Patch(Call, D2MULTI, { 0x1250, 0x1AD0 }, (int)RemovePass_Interception, 5);

// Whether this session has ever taken Storm off its read budget. See
// Bnet::ApplyStormReadThrottle.
static bool stormThrottleLifted = false;

void Bnet::OnLoad() {
	// Its own settings, said by itself. They used to be drawn by AutoTele's tab,
	// which reached them through a pointer BH published for the purpose.
	Settings::AddBool(GetName(), Settings::Section::LobbyCreating, "Autofill Last Game", "Autofill last game",
		&bools["Autofill Last Game"],
		"Puts the last game name back in the box when you go to make a game.");
	Settings::AddBool(GetName(), Settings::Section::LobbyCreating, "Autofill Next Game", "Autofill next game",
		&bools["Autofill Next Game"],
		"Fills in the next name in the sequence rather than the last one used.");
	Settings::AddBool(GetName(), Settings::Section::LobbyCreating, "Autofill Last Password", "Autofill last password",
		&bools["Autofill Last Password"], "Puts the last password back in the box.");
	Settings::AddBool(GetName(), Settings::Section::LobbyCreating, "Autofill Description", "Autofill description",
		&bools["Autofill Description"], "Keeps the game description between games.");

	// What the boxes are filled with when there is no previous game to fall back
	// on. The name and the password are capped at what the game accepts; the
	// description is left uncapped.
	Settings::AddText(GetName(), Settings::Section::LobbyCreating, "Default Game Name", "Default game name",
		&defaultName, 15,
		"Filled into the game name box when there is no last game to put back.");
	Settings::AddText(GetName(), Settings::Section::LobbyCreating, "Default Password", "Default password",
		&defaultPass, 15,
		"Filled into the password box when there is no last game to put back.");
	Settings::AddText(GetName(), Settings::Section::LobbyCreating, "Default Description", "Default description",
		&defaultDesc, 0,
		"Filled into the description box when there is no last one to put back.");

	// Held before the sliders are registered, since a slider is given the bool
	// itself rather than the key of one.
	overrideFailToJoin = &bools["Override Fail To Join"];
	*overrideFailToJoin = true;

	overrideJoinNotice = &bools["Override Join Notice"];
	*overrideJoinNotice = true;

	// The switch on each of these decides whether the patch behind it is installed
	// at all, so off leaves the bytes it stands in as the client shipped them. See
	// ApplyOptionalPatches for why these two can be written after load.
	Settings::AddSlider(GetName(), Settings::Section::LobbyJoining, "Fail To Join", "Fail to join after",
		&failToJoinChoice, MIN_FAIL_TO_JOIN, MAX_FAIL_TO_JOIN, STEP_FAIL_TO_JOIN, " ms",
		"How long to wait for a game to open before the client says it failed to join. "
		"Off leaves the client's own wait in place, untouched.",
		"", overrideFailToJoin);
	Settings::AddSlider(GetName(), Settings::Section::LobbyJoining, "Join Notice", "Hold failed to join for",
		&joinNotice, MIN_JOIN_NOTICE, MAX_JOIN_NOTICE, STEP_JOIN_NOTICE, " frames",
		"How long the failed to join notice is displayed, in frames. "
		"Off leaves the client's own length in place, untouched.",
		"", overrideJoinNotice);

	quickSaveAndExit = &bools["Quick Save And Exit"];
	*quickSaveAndExit = true;
	Settings::AddBool(GetName(), Settings::Section::LobbyJoining, "Quick Save And Exit",
		"Quick save and exit", quickSaveAndExit,
		"Lifts the cap on how fast the game reads its archives, which is what save "
		"and exit spends its time waiting out. Takes effect on the next game.");

	showLastGame = &bools["Autofill Last Game"];
	*showLastGame = true;
	
	showLastPass = &bools["Autofill Last Password"];
	*showLastPass = true;

	nextInstead = &bools["Autofill Next Game"];
	*nextInstead = true;

	keepDesc = &bools["Autofill Description"];
	*keepDesc = true;

	failToJoinChoice = MAX_FAIL_TO_JOIN;
	joinNotice = DEFAULT_JOIN_NOTICE;
	LoadConfig();
	InstallPatches();
}

void Bnet::LoadConfig() {
	BH::config->ReadBoolean("Autofill Last Game", *showLastGame);
	BH::config->ReadBoolean("Autofill Last Password", *showLastPass);
	BH::config->ReadBoolean("Autofill Next Game", *nextInstead);
	BH::config->ReadBoolean("Autofill Description", *keepDesc);
	BH::config->ReadBoolean("Override Fail To Join", *overrideFailToJoin);
	BH::config->ReadBoolean("Override Join Notice", *overrideJoinNotice);
	BH::config->ReadBoolean("Quick Save And Exit", *quickSaveAndExit);
	BH::config->ReadInt("Fail To Join", failToJoinChoice, MAX_FAIL_TO_JOIN);

	// Config::ReadInt yields zero for a key the file does not have, and the wait
	// used to be a box in which zero meant leave the client's own wait alone. Both
	// read as no wait having been chosen, and the longest one is what to fall back
	// on, being the closest to the wait the client would have used.
	if (failToJoinChoice == 0)
		failToJoinChoice = MAX_FAIL_TO_JOIN;

	// Held to the range here and not only by the slider: an old file can name a
	// wait shorter than loading into a game that is opening normally, which gives
	// up on every join, and the settings window opens only in game - so the value
	// has to be made usable whether or not that window is ever reached.
	if (failToJoinChoice < MIN_FAIL_TO_JOIN)
		failToJoinChoice = MIN_FAIL_TO_JOIN;
	if (failToJoinChoice > MAX_FAIL_TO_JOIN)
		failToJoinChoice = MAX_FAIL_TO_JOIN;

	// Held to the range for the same reason as the wait above: the slider cannot
	// offer a value outside it, but a file can name one.
	BH::config->ReadInt("Join Notice", joinNotice, DEFAULT_JOIN_NOTICE);
	if (joinNotice < MIN_JOIN_NOTICE)
		joinNotice = MIN_JOIN_NOTICE;
	if (joinNotice > MAX_JOIN_NOTICE)
		joinNotice = MAX_JOIN_NOTICE;

	// Both at load and on a reload: a reload changes the switches under us exactly
	// as the settings window does, and the file is read from the main thread
	// either way. The read throttle is not applied here - it is Storm's, not the
	// client's, and nothing has set it yet at load.
	ApplyOptionalPatches();

	// Used to prefill the create/join boxes when there is no previous game to fall back on
	BH::config->ReadString("Default Game Name", defaultName);
	BH::config->ReadString("Default Password", defaultPass);
	BH::config->ReadString("Default Description", defaultDesc);
	defaultName = Trim(defaultName);
	defaultPass = Trim(defaultPass);
	defaultDesc = Trim(defaultDesc);
}

void Bnet::OnSettingsChanged(const vector<string>& keys) {
	defaultName = Trim(defaultName);
	defaultPass = Trim(defaultPass);
	defaultDesc = Trim(defaultDesc);
	ApplyOptionalPatches();
	ApplyStormReadThrottle();
}

// Every patch here goes in once, at load, and stays in for the session. A patch
// is five to ten bytes of code rewritten in place, and a thread reading those
// bytes as they are written reads half of each instruction. These stand in code
// the game runs constantly - Fog's 10251 alone is called from a hundred and
// fifty places and imported by three more libraries - so the bytes are written
// once, before any of that is under way, and left alone.
//
// What each does is decided when it runs instead, from the settings it reads
// there. The two that answer to a switch are not here: see ApplyOptionalPatches.
void Bnet::InstallPatches() {
	fog10251Patch->Install();
	bnetLobbyPatch->Install();

	nextGame1->Install();
	nextGame2->Install();

	nextPass1->Install();
	nextPass2->Install();
	removePass->Install();

	gameDesc->Install();
}

// The two patches whose switch decides whether they are installed at all, rather
// than what they do once they are. Off has to mean untouched: these exist partly
// so that a client that is crashing can be run with them out of the picture, and
// a patch that writes back what the client would have said still rewrote the
// bytes to do it.
//
// Safe to write after load, where the rest are not, because of where both stand
// and who runs this. Both replace instructions in D2Client's join path, which
// only the main thread ever executes, and every caller is on that same thread:
// LoadConfig at injection, and Settings::Poll off D2Client's in-game loop, which
// is by definition not inside a join.
void Bnet::ApplyOptionalPatches() {
	// Read by FailToJoin_Interception, which runs with every register live and so
	// cannot read a setting itself.
	failToJoin = failToJoinChoice;

	if (*overrideFailToJoin)
		ftjPatch->Install();
	else
		ftjPatch->Remove();

	if (*overrideJoinNotice)
		joinNoticePatch->Install();
	else
		joinNoticePatch->Remove();
}

// Storm paces its asynchronous archive reads against a byte budget, sleeping out
// the rest of an interval whenever it has read its quantum early. Fog sets the
// budget to 256KB/s and the quantum to 16KB as the client starts, and Storm's
// read loop turns the pair into a floor in milliseconds:
//
//     (quantum * 1000) / budget  ->  (16384 * 1000) / 262144  ->  62
//
// Each pass waits on an event until at least that many ticks have gone by since
// the read began, and only then reads. 256KB/s is a figure sized for a CD-ROM
// drive.
//
// Leaving a game is where the cap hurts. D2Client's teardown walks every cached
// cell context and waits, with no timeout, on each read still in flight, so the
// exit is paced by the budget rather than by any work: the client burns no CPU
// for the seconds it takes. The more of a level's artwork is still in flight the
// longer it lasts, which is why large, graphically varied levels stall worst.
//
// A budget of zero takes Storm's unpaced path rather than dividing by it: the
// floor is given zero outright, and no elapsed tick count is below zero, so the
// wait is never reached.
void Bnet::ApplyStormReadThrottle() {
	// Only 1.13c's Storm is known to number this export 284.
	if (D2Version::GetGameVersionID() != VERSION_113c)
		return;

	// Nothing is written for a switch that has been off throughout: the point of
	// it is that Storm is left as the game set it. Once lifted, though, it stays
	// lifted for the life of the client, so turning the switch off has to put the
	// budget back rather than wait for something to set it again.
	if (!*quickSaveAndExit && !stormThrottleLifted)
		return;

	stormThrottleLifted = *quickSaveAndExit;
	STORM_SetAsyncReadRate(stormThrottleLifted ? 0 : STOCK_STORM_READ_RATE);
}

// Only on the way out, when BH is going and a patch left in place would be a jump
// into code that is no longer there.
void Bnet::RemovePatches() {
	fog10251Patch->Remove();
	bnetLobbyPatch->Remove();
	nextGame1->Remove();
	nextGame2->Remove();

	nextPass1->Remove();
	nextPass2->Remove();

	gameDesc->Remove();
	removePass->Remove();

	ftjPatch->Remove();
	joinNoticePatch->Remove();
}

void Bnet::OnUnload() {
	RemovePatches();
}

void Bnet::OnGameJoin() {
	// The budget is set while the game starts up, which is after we are injected,
	// so it has to be dealt with again from inside a game.
	ApplyStormReadThrottle();

	if ( strlen((*p_D2LAUNCH_BnData)->szGameName) > 0)
		lastName = (*p_D2LAUNCH_BnData)->szGameName;

	if ( strlen((*p_D2LAUNCH_BnData)->szGamePass) > 0)
		lastPass = (*p_D2LAUNCH_BnData)->szGamePass;
	else
		lastPass = "";
	
	if ( strlen((*p_D2LAUNCH_BnData)->szGameDesc) > 0)
		lastDesc = (*p_D2LAUNCH_BnData)->szGameDesc;
	else
		lastDesc = "";
}

void Bnet::OnGameExit() {
	if (*nextInstead) {
		std::smatch match;
		if (std::regex_search(Bnet::lastName, match, Bnet::reg) && match.size() == 3) {
			std::string name = match.format("$1");
			if (name.length() != 0) {
				int count = atoi(match.format("$2").c_str());

				//Restart at 1 if the next number would exceed the max game name length of 15
				if (lastName.length() == 15) {
					int maxCountLength = 15 - name.length();
					int countLength = 1;
					int tempCount = count + 1;
					while (tempCount > 9) {
						countLength++;
						tempCount /= 10;
					}
					if (countLength > maxCountLength) {
						count = 1;
					} else {
						count++;
					}
				} else {
					count++;
				}
				char buffer[16];
				sprintf_s(buffer, sizeof(buffer), "%s%d", name.c_str(), count);
				lastName = std::string(buffer);
			}
		}
	}
}

VOID __fastcall Bnet::FOG10251Patch(DWORD lpCriticalSection, char nLine) {
	return;
}

DWORD __stdcall Bnet::BnetLobbyAdBlockPatch(DWORD a1) {
	return 1;
}

// The box is given its proc whether or not there is anything to put in it: the
// call that does so is the code this patch stands in for, and a box that never
// gets one is a box that cannot be typed in.
VOID __fastcall Bnet::NextGamePatch(Control* box, BOOL (__stdcall *FunCallBack)(Control*, DWORD, DWORD)) {
	// Fall back to the configured default when there is no previous game name
	const bool useLast = (*Bnet::showLastGame || *Bnet::nextInstead) && Bnet::lastName.size() > 0;
	const std::string& name = useLast ? Bnet::lastName : Bnet::defaultName;

	if (name.size() > 0) {
		wchar_t *wszLastGameName = AnsiToUnicode(name.c_str());

		D2WIN_SetControlText(box, wszLastGameName);
		D2WIN_SelectEditBoxText(box);
		delete [] wszLastGameName;
	}

	// original code
	D2WIN_SetEditBoxProc(box, FunCallBack);
}

VOID __fastcall Bnet::NextPassPatch(Control* box, BOOL(__stdcall *FunCallBack)(Control*, DWORD, DWORD)) {
	// Only fall back to the default password when there is no previous game at all;
	// a remembered game name with no password means that game genuinely had none.
	const bool useLast = *Bnet::showLastPass && Bnet::lastPass.size() > 0;
	const std::string& pass = useLast ? Bnet::lastPass : Bnet::defaultPass;

	if ((useLast || Bnet::lastName.size() == 0) && pass.size() > 0) {
		wchar_t *wszLastPass = AnsiToUnicode(pass.c_str());

		D2WIN_SetControlText(box, wszLastPass);
		delete[] wszLastPass;
	}

	// original code
	D2WIN_SetEditBoxProc(box, FunCallBack);
}

VOID __fastcall Bnet::GameDescPatch(Control* box, BOOL(__stdcall *FunCallBack)(Control*, DWORD, DWORD)) {
	// Fall back to the configured default when there is no previous description
	const bool useLast = *Bnet::keepDesc && Bnet::lastDesc.size() > 0;
	const std::string& desc = useLast ? Bnet::lastDesc : Bnet::defaultDesc;

	if (desc.size() > 0) {
		wchar_t *wszLastDesc = AnsiToUnicode(desc.c_str());

		D2WIN_SetControlText(box, wszLastDesc);
		delete[] wszLastDesc;
	}

	// original code
	D2WIN_SetEditBoxProc(box, FunCallBack);
}

void __declspec(naked) RemovePass_Interception() {
	__asm {
		PUSHAD
		CALL [Bnet::RemovePassPatch]
		POPAD

		; Original code
		XOR EAX, EAX
		SUB ECX, 01
		RET
	}
}

void Bnet::RemovePassPatch() {
	Control* box = *p_D2MULTI_PassBox;

	if (Bnet::lastPass.size() == 0 || box == nullptr) {
		return;
	}

	wchar_t *wszLastPass = AnsiToUnicode("");
	D2WIN_SetControlText(box, wszLastPass);
	delete[] wszLastPass;
}

void __declspec(naked) FailToJoin_Interception()
{
	/*
	Changes the amount of time, in milliseconds, that we wait for the loading
	door to open before the client confirms that it failed to join the game.
	*/
	__asm
	{
		cmp esi, Bnet::failToJoin;
		ret;
	}
}

void __declspec(naked) JoinNotice_Interception()
{
	/*
	Starts the countdown on the notice the lobby is about to show, in place of the
	store the client would have made.
	*/
	__asm
	{
		PUSHAD
		CALL [Bnet::SetJoinNotice]
		POPAD
		RET
	}
}

// Reached only while joinNoticePatch is installed, which is only while the
// switch is on, so the choice left is which notice this is. Any other one gets
// the length the store this stands in for would have written.
void Bnet::SetJoinNotice() {
	DWORD* frames = (DWORD*)Patch::GetDllOffset(D2CLIENT, NOTICE_FRAMES_113C);
	DWORD* notice = (DWORD*)Patch::GetDllOffset(D2CLIENT, NOTICE_ID_113C);

	*frames = (*notice == NOTICE_FAILED_TO_JOIN) ? joinNotice : STOCK_JOIN_NOTICE;
}
