#include "doctest.h"
#include <windows.h>
#include <atomic>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>
#include "WholeFile.h"

/*
 * One real file, with something else using it while it is read or written:
 * another client, or a program outside the game such as a virus scanner.
 */

using WholeFile::Found;

namespace {

const DWORD kShareAll = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;

class TempPath {
	private:
		std::string path;

	public:
		TempPath() : path((std::filesystem::temp_directory_path() /
				("BH_whole_" + std::to_string(GetCurrentProcessId()) + ".json")).string()) {
			Clear();
		}
		~TempPath() { Clear(); }

		void Clear() const {
			DeleteFileA(path.c_str());
			DeleteFileA((path + ".tmp").c_str());
		}

		const std::string& Path() const { return path; }

		std::string Text() const {
			std::string text;
			CHECK(WholeFile::Read(path, text) == Found::Text);
			return text;
		}
};

// The file held open for reading by something else.
class Reader {
	private:
		HANDLE file;

	public:
		Reader(const TempPath& temp, DWORD share) :
				file(CreateFileA(temp.Path().c_str(), GENERIC_READ, share, NULL, OPEN_EXISTING,
					FILE_ATTRIBUTE_NORMAL, NULL)) {
			REQUIRE(file != INVALID_HANDLE_VALUE);
		}
		~Reader() { Close(); }

		void Close() {
			if (file != INVALID_HANDLE_VALUE)
				CloseHandle(file);
			file = INVALID_HANDLE_VALUE;
		}

		std::string Text() const {
			char text[64];
			DWORD got = 0;
			return ReadFile(file, text, sizeof(text), &got, NULL) ?
				std::string(text, got) : std::string();
		}
};

}  // namespace

TEST_CASE("What is written whole is what is read, over what was there") {
	TempPath temp;
	std::string text = "as it was";
	CHECK(WholeFile::Read(temp.Path(), text) == Found::Nothing);
	CHECK(text == "as it was");

	// More than is read at once, with bytes a text file would change.
	std::string written(10000, 'x');
	written += std::string("\r\n\0\x1A\n", 5);
	REQUIRE(WholeFile::Write(temp.Path(), written));
	CHECK(temp.Text() == written);
	REQUIRE(WholeFile::Write(temp.Path(), ""));
	CHECK(temp.Text() == "");
}

TEST_CASE("A file is saved while another client is reading it") {
	TempPath temp;
	REQUIRE(WholeFile::Write(temp.Path(), "old"));
	Reader reader(temp, kShareAll);
	CHECK(WholeFile::Write(temp.Path(), "new"));
	CHECK(reader.Text() == "old");
	CHECK(temp.Text() == "new");
}

TEST_CASE("A save waits for a reader that keeps the file from being replaced") {
	TempPath temp;
	REQUIRE(WholeFile::Write(temp.Path(), "old"));
	Reader reader(temp, FILE_SHARE_READ);
	std::thread closing([&reader]() { Sleep(50); reader.Close(); });
	CHECK(WholeFile::Write(temp.Path(), "new"));
	closing.join();
	CHECK(temp.Text() == "new");
}

TEST_CASE("A save that is never let through leaves the file and nothing beside it") {
	TempPath temp;
	REQUIRE(WholeFile::Write(temp.Path(), "old"));
	Reader reader(temp, FILE_SHARE_READ);
	CHECK_FALSE(WholeFile::Write(temp.Path(), "new"));
	CHECK(temp.Text() == "old");
	CHECK_FALSE(std::filesystem::exists(temp.Path() + ".tmp"));
}

TEST_CASE("A file something else has open for itself is waited for, and is not no file") {
	TempPath temp;
	REQUIRE(WholeFile::Write(temp.Path(), "kept"));
	Reader reader(temp, 0);
	std::string text = "as it was";
	CHECK(WholeFile::Read(temp.Path(), text) == Found::Unreadable);
	CHECK(text == "as it was");

	std::thread closing([&reader]() { Sleep(50); reader.Close(); });
	CHECK(WholeFile::Read(temp.Path(), text) == Found::Text);
	closing.join();
	CHECK(text == "kept");
}

TEST_CASE("A file being saved over and over is always there and always whole") {
	TempPath temp;
	const std::string one(6000, 'a'), other(9000, 'b');
	REQUIRE(WholeFile::Write(temp.Path(), one));

	std::atomic<bool> done(false);
	std::atomic<int> wrong(0);
	std::vector<std::thread> readers;
	for (int i = 0; i < 3; i++) {
		readers.push_back(std::thread([&]() {
			while (!done) {
				std::string text;
				if (WholeFile::Read(temp.Path(), text) != Found::Text ||
						(text != one && text != other))
					wrong++;
			}
		}));
	}
	int failed = 0;
	for (int i = 0; i < 200; i++) {
		if (!WholeFile::Write(temp.Path(), i % 2 ? one : other))
			failed++;
	}
	done = true;
	for (std::thread& each : readers)
		each.join();
	CHECK(failed == 0);
	CHECK(wrong == 0);
}
