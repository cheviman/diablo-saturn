/**
 *    Name:         path_one.cpp
 *    Description:  One version of path.cpp behind a plain function, for path_same.cpp: -Ddevilution=<its own name> keeps the two apart.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include PATH_FILE

#include <cstdlib>

namespace devilution {
void app_fatal(std::string_view) { abort(); }
} // namespace devilution

int PATH_NAME(bool (*ok)(int, int), bool (*step)(int, int, int, int), int sx, int sy, int dx, int dy, signed char *path, unsigned most)
{
	using namespace devilution;

	return FindPath([step](Point a, Point b) { return step(a.x, a.y, b.x, b.y); }, [ok](Point a) { return ok(a.x, a.y); }, { sx, sy }, { dx, dy }, path, most);
}
