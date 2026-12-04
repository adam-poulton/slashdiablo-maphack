#include "doctest.h"
#include <windows.h>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>
#include "Modules/Race/RouteEdit.h"
#include "Modules/Race/RouteFile.h"
#include "WholeFile.h"

/*
 * The file the routes are kept in, with more than one client changing it: a
 * RouteFile and a list of routes to each, over one real file.
 */

using Splits::Route;

namespace {

// The file in a folder that is not there until something is written to it.
class TempRoutes {
	private:
		std::filesystem::path folder;

	public:
		TempRoutes() {
			folder = std::filesystem::temp_directory_path() /
				("BH_routes_" + std::to_string(GetCurrentProcessId()));
			std::filesystem::remove_all(folder);
		}
		~TempRoutes() {
			std::error_code failed;
			std::filesystem::remove_all(folder, failed);
		}

		std::string Path() const { return (folder / "race-routes.json").string(); }

		std::string Text() const {
			std::string text;
			WholeFile::Read(Path(), text);
			return text;
		}
};

struct Client {
	RouteFile file;
	std::vector<Route> routes;

	explicit Client(const TempRoutes& temp) : file(temp.Path()) { file.Load(routes); }

	bool Rename(const std::string& id, const std::string& name) {
		return file.Edit([&](std::vector<Route>& all) { RouteEdit::Rename(all, id, name); }, routes);
	}
	std::string Add() {
		std::string made;
		file.Edit([&](std::vector<Route>& all) { made = RouteEdit::Add(all, NULL); }, routes);
		return made;
	}
};

}  // namespace

TEST_CASE("A routes file that is not there is written with the routes BH comes with") {
	TempRoutes temp;
	Client client(temp);
	CHECK(client.file.IsReadable());
	CHECK(temp.Text() == Splits::Write(Splits::Presets()));
	CHECK(Splits::Write(client.routes) == temp.Text());
}

TEST_CASE("Two clients changing different routes keep both changes") {
	TempRoutes temp;
	Client one(temp), other(temp);

	REQUIRE(one.Rename("act1", "Andy"));
	REQUIRE(other.Rename("act2", "Dury"));

	// The one to save last has what the other saved before it.
	REQUIRE(Splits::Find(other.routes, "act1"));
	CHECK(Splits::Find(other.routes, "act1")->name == "Andy");
	Client after(temp);
	CHECK(Splits::Find(after.routes, "act1")->name == "Andy");
	CHECK(Splits::Find(after.routes, "act2")->name == "Dury");
}

TEST_CASE("Routes made in two clients are two routes") {
	TempRoutes temp;
	Client one(temp), other(temp);
	const std::string first = one.Add(), second = other.Add();
	CHECK(first != second);
	Client after(temp);
	CHECK(Splits::Find(after.routes, first));
	CHECK(Splits::Find(after.routes, second));
}

TEST_CASE("Routes made by several clients at once all survive") {
	TempRoutes temp;
	{ Client first(temp); }
	const size_t clients = 8;
	std::vector<std::thread> running;
	for (size_t i = 0; i < clients; i++)
		running.push_back(std::thread([&temp]() { Client(temp).Add(); }));
	for (std::thread& each : running)
		each.join();
	CHECK(Client(temp).routes.size() == Splits::Presets().size() + clients);
}

TEST_CASE("A routes file that cannot be read is left as it is") {
	TempRoutes temp;
	const std::string broken = "{ \"routes\": [";
	REQUIRE(WholeFile::Write(temp.Path(), broken));

	Client client(temp);
	CHECK_FALSE(client.file.IsReadable());
	CHECK(client.file.GetProblem() ==
		"race-routes.json could not be read, so routes cannot be changed here");
	CHECK(Splits::Write(client.routes) == Splits::Write(Splits::Presets()));
	CHECK_FALSE(client.Rename("act1", "Andy"));
	CHECK(temp.Text() == broken);
}

TEST_CASE("A routes file broken while it is in use takes changes again once it is mended") {
	TempRoutes temp;
	Client client(temp);
	const std::string good = temp.Text();
	const std::string broken = "{ \"routes\": [";

	REQUIRE(WholeFile::Write(temp.Path(), broken));
	CHECK_FALSE(client.Rename("act1", "Andy"));
	CHECK_FALSE(client.file.GetProblem().empty());
	CHECK(temp.Text() == broken);
	CHECK(Splits::Write(client.routes) == good);

	REQUIRE(WholeFile::Write(temp.Path(), good));
	CHECK(client.Rename("act1", "Andy"));
	CHECK(client.file.GetProblem().empty());
}

TEST_CASE("A routes file something else has open for itself is not written over") {
	TempRoutes temp;
	Client one(temp), other(temp);
	REQUIRE(other.Rename("act2", "Dury"));
	const std::string before = temp.Text();

	HANDLE held = CreateFileA(temp.Path().c_str(), GENERIC_READ, FILE_SHARE_DELETE, NULL,
		OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	REQUIRE(held != INVALID_HANDLE_VALUE);
	CHECK_FALSE(one.Rename("act1", "Andy"));
	CHECK(one.file.GetProblem() == "race-routes.json could not be read");
	CloseHandle(held);
	CHECK(temp.Text() == before);
	CHECK(one.Rename("act1", "Andy"));
}

TEST_CASE("A routes file that has gone is made again from the routes held") {
	TempRoutes temp;
	Client client(temp);
	REQUIRE(client.Rename("act1", "Andy"));
	std::filesystem::remove(temp.Path());
	REQUIRE(client.Rename("act2", "Dury"));
	Client after(temp);
	CHECK(Splits::Find(after.routes, "act1")->name == "Andy");
	CHECK(Splits::Find(after.routes, "act2")->name == "Dury");
}

TEST_CASE("A route change that cannot be written is not made") {
	TempRoutes temp;
	Client client(temp);
	const std::string before = temp.Text();
	REQUIRE(SetFileAttributesA(temp.Path().c_str(), FILE_ATTRIBUTE_READONLY));
	CHECK_FALSE(client.Rename("act1", "Andy"));
	CHECK(client.file.GetProblem() == "Could not save race-routes.json");
	CHECK(Splits::Write(client.routes) == before);
	SetFileAttributesA(temp.Path().c_str(), FILE_ATTRIBUTE_NORMAL);
	CHECK(temp.Text() == before);
}
