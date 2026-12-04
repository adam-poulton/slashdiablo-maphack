#include "RouteFile.h"
#include "../../WholeFile.h"

using Splits::Route;

namespace {
	const char* const kLockTag = "routes";

	enum Found { Nothing, Read, Unreadable };

	Found ReadFrom(const std::string& path, std::vector<Route>& into) {
		std::string text;
		const WholeFile::Found found = WholeFile::Read(path, text);
		if (found == WholeFile::Found::Unreadable)
			return Unreadable;
		if (found == WholeFile::Found::Nothing || WholeFile::IsBlank(text))
			return Nothing;
		return Splits::Read(text, into, NULL) ? Read : Unreadable;
	}
}

RouteFile::RouteFile(const std::string& path) :
		path(path), name(WholeFile::NameOf(path)), readable(true) {
}

void RouteFile::Load(std::vector<Route>& routes) {
	std::vector<Route> read;
	Found found = ReadFrom(path, read);
	if (found == Nothing) {
		// Looked for again under the lock: another client starting beside this
		// one may have written it, and had it changed, since.
		WholeFile::Lock lock(kLockTag, path);
		found = ReadFrom(path, read);
		if (found == Nothing && lock.Taken())
			WholeFile::Write(path, Splits::Write(Splits::Presets()));
	}

	readable = found != Unreadable;
	problem = readable ? "" : name + " could not be read, so routes cannot be changed here";
	routes = read.empty() ? Splits::Presets() : read;
}

bool RouteFile::Edit(const std::function<void(std::vector<Route>&)>& edit,
		std::vector<Route>& routes) {
	if (!readable)
		return false;

	WholeFile::Lock lock(kLockTag, path);
	if (!lock.Taken()) {
		problem = "Could not save " + name;
		return false;
	}

	std::vector<Route> now;
	const Found found = ReadFrom(path, now);
	if (found == Unreadable) {
		problem = name + " could not be read";
		return false;
	}
	// A file that has gone, or holds no routes, is made again from the ones held.
	if (now.empty())
		now = routes;

	const std::string before = Splits::Write(now);
	edit(now);
	// There is always a route to pick.
	if (now.empty())
		now = Splits::Presets();
	const std::string after = Splits::Write(now);
	if ((found == Nothing || after != before) && !WholeFile::Write(path, after)) {
		problem = "Could not save " + name;
		return false;
	}

	problem.clear();
	routes.swap(now);
	return true;
}
