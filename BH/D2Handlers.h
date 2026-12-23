#pragma once
#include <Windows.h>

void GameDraw();
void GameAutomapDraw();
void OOGDraw();

void GameLoop();

// Stand in for the game's calls that find what is under the cursor, and find
// nothing while it is on a window of BH's.
void __stdcall SelectUnitUnderCursor();
void __stdcall DrawGameUI(void* view);

DWORD WINAPI GameThread(VOID* lpvoid);
LONG WINAPI GameWindowEvent(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

void InstallNetContextGuard();

BOOL ChatPacketRecv(DWORD dwSize,BYTE* pPacket);
BOOL __fastcall RealmPacketRecv(BYTE* pPacket);
DWORD __fastcall GamePacketRecv(BYTE* pPacket, DWORD dwSize);

DWORD __fastcall GameInput(wchar_t* wMsg);
DWORD __fastcall ChannelInput(wchar_t* wMsg);
BOOL __fastcall ChatHandler(char* user, char* msg);
// Whether the player keeps a skill an item stat gave them once that stat, stat
// 97 or 107, falls to nothing for it. Stands in for the game's GetSkillLevel
// call, which keeps it only for points in it (see ItemSkills).
BOOL __stdcall ItemSkillKept(DWORD stat, struct UnitAny* player, struct Skill* skill, BOOL total);
void __fastcall ImageUnpacked(struct ImageCache* cache, struct ImageBlock* block, DWORD size, BOOL olderOfBoth);