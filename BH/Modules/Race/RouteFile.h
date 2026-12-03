#pragma once
#include <functional>
#include <string>
#include <vector>
#include "SplitRoute.h"

// The file the routes are kept in, and the only thing that writes it.
//
// Every client of an install has the routes in memory and can change them, so a
// change is made to what the file says at that moment, under a lock every client
// takes, and not to what this one last read.
class RouteFile {
	private:
		std::string path;
		std::string name;		// the file's name without its folder, for saying so
		std::string problem;
		bool readable;

	public:
		explicit RouteFile(const std::string& path);

		// Reads the routes. Where there is no file it is written with the routes
		// BH comes with, and one that cannot be read is left for its owner to mend
		// with those standing in for it.
		void Load(std::vector<Splits::Route>& routes);

		// Makes a change to what the file says now and writes it back. The routes
		// given, which are the ones held, become what the file then says. Answers
		// false, having changed neither, where that could not be done.
		bool Edit(const std::function<void(std::vector<Splits::Route>&)>& edit,
			std::vector<Splits::Route>& routes);

		// Whether the file was one Load could read. Nothing is changed where it
		// was not, since the routes held are then not the player's own.
		bool IsReadable() const { return readable; }

		// Why the routes cannot be changed, or the last change was not made. Empty
		// where there is nothing to say.
		const std::string& GetProblem() const { return problem; }
};
