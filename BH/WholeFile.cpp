#include "WholeFile.h"
#include "StringUtil.h"
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace WholeFile {
	namespace {
		const DWORD kLockWaitMs = 5000;

		// Short enough for a save on the thread that draws the game.
		const int kTries = 25;
		const DWORD kRetryMs = 10;

		// A file being replaced or deleted is refused as access denied, the same
		// as one there is no permission for.
		bool IsInUse(DWORD error) {
			return error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION ||
				error == ERROR_ACCESS_DENIED;
		}

		// Asks again for as long as the file is in use. The attempt answers
		// ERROR_SUCCESS or why it failed, and so does this.
		template <typename Attempt>
		DWORD WhileInUse(Attempt attempt) {
			DWORD error = attempt();
			for (int tried = 1; tried < kTries && IsInUse(error); tried++) {
				Sleep(kRetryMs);
				error = attempt();
			}
			return error;
		}

		const DWORD kShareAll = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;

		// Replaces a file that readers have open, where they share it for
		// deletion, and at no moment is there no file. Needs Windows 10 and NTFS.
		bool RenameOver(const std::string& from, const std::string& onto) {
			const std::wstring name = std::filesystem::path(onto).wstring();
			const size_t bytes = name.size() * sizeof(wchar_t);
			std::vector<char> buffer(sizeof(FILE_RENAME_INFO) + bytes);
			FILE_RENAME_INFO* info = (FILE_RENAME_INFO*)buffer.data();
			info->Flags = FILE_RENAME_FLAG_REPLACE_IF_EXISTS | FILE_RENAME_FLAG_POSIX_SEMANTICS;
			info->FileNameLength = (DWORD)bytes;
			memcpy(info->FileName, name.c_str(), bytes);

			HANDLE file = CreateFileA(from.c_str(), DELETE | SYNCHRONIZE, kShareAll, NULL,
				OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
			if (file == INVALID_HANDLE_VALUE)
				return false;
			const BOOL renamed = SetFileInformationByHandle(file, FileRenameInfoEx, info,
				(DWORD)buffer.size());
			CloseHandle(file);
			return renamed != FALSE;
		}

		// MoveFileEx replaces no file that anything has open, however it is
		// shared, so it is only for where RenameOver cannot be had.
		DWORD Replace(const std::string& from, const std::string& onto) {
			if (RenameOver(from, onto) ||
					MoveFileExA(from.c_str(), onto.c_str(), MOVEFILE_REPLACE_EXISTING))
				return ERROR_SUCCESS;
			return GetLastError();
		}

		bool IsReadOnly(const std::string& path) {
			const DWORD attributes = GetFileAttributesA(path.c_str());
			return attributes != INVALID_FILE_ATTRIBUTES &&
				(attributes & FILE_ATTRIBUTE_READONLY) != 0;
		}

		// Local to the session, which is where the clients of one player are.
		std::string LockName(const std::string& tag, const std::string& path) {
			unsigned int hash = 2166136261u;
			std::string key = ToLower(path);
			for (unsigned int i = 0; i < key.size(); i++) {
				hash ^= (unsigned char)key[i];
				hash *= 16777619u;
			}

			char named[96];
			sprintf_s(named, "Local\\BH_%s_%08x", tag.c_str(), hash);
			return std::string(named);
		}
	}

	Found Read(const std::string& path, std::string& into) {
		HANDLE file = INVALID_HANDLE_VALUE;
		const DWORD error = WhileInUse([&]() -> DWORD {
			file = CreateFileA(path.c_str(), GENERIC_READ, kShareAll, NULL, OPEN_EXISTING,
				FILE_ATTRIBUTE_NORMAL, NULL);
			return file == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_SUCCESS;
		});
		if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
			return Found::Nothing;
		if (error != ERROR_SUCCESS)
			return Found::Unreadable;

		std::string text;
		char part[4096];
		DWORD got = 0;
		BOOL good;
		while ((good = ReadFile(file, part, sizeof(part), &got, NULL)) && got > 0)
			text.append(part, got);
		CloseHandle(file);
		if (!good)
			return Found::Unreadable;
		into.swap(text);
		return Found::Text;
	}

	bool Write(const std::string& path, const std::string& text) {
		// Refused as a file in use is, and not worth waiting for.
		if (IsReadOnly(path))
			return false;

		std::error_code failed;
		const std::filesystem::path folder = std::filesystem::path(path).parent_path();
		if (!folder.empty())
			std::filesystem::create_directories(folder, failed);

		std::string beside = path + ".tmp";
		{
			std::ofstream file(beside.c_str(), std::ios::binary | std::ios::trunc);
			if (!file.is_open())
				return false;
			file << text;
			file.close();
			if (!file.good())
				return false;
		}

		if (WhileInUse([&]() { return Replace(beside, path); }) != ERROR_SUCCESS) {
			DeleteFileA(beside.c_str());
			return false;
		}
		return true;
	}

	// Asked here rather than with Trim, which strips spaces and tabs only, so a
	// file holding one newline would read as text.
	bool IsBlank(const std::string& text) {
		for (unsigned int i = 0; i < text.size(); i++) {
			if (!isspace((unsigned char)text[i]))
				return false;
		}
		return true;
	}

	std::string NameOf(const std::string& path) {
		const size_t slash = path.find_last_of("\\/");
		return slash == std::string::npos ? path : path.substr(slash + 1);
	}

	Lock::Lock(const std::string& tag, const std::string& path) :
			held(NULL), taken(false) {
		held = CreateMutexA(NULL, FALSE, LockName(tag, path).c_str());
		if (!held)
			return;
		DWORD waited = WaitForSingleObject(held, kLockWaitMs);
		// A lock whose holder died without releasing it is abandoned rather than
		// lost, and is ours: a client killed mid-write must not leave every other
		// client unable to save.
		taken = (waited == WAIT_OBJECT_0 || waited == WAIT_ABANDONED);
	}

	Lock::~Lock() {
		if (held) {
			if (taken)
				ReleaseMutex(held);
			CloseHandle(held);
		}
	}
}
