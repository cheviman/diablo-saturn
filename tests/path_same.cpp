/**
 *    Name:         path_same.cpp
 *    Description:  DevilutionX's path finder against the faster one: random maps, the same path step by step or it says where.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>

int PathOld(bool (*)(int, int), bool (*)(int, int, int, int), int, int, int, int, signed char *, unsigned);
int PathNew(bool (*)(int, int), bool (*)(int, int, int, int), int, int, int, int, signed char *, unsigned);

static bool solid[112][112], taken[112][112];
static unsigned long looks;

static bool Solid(int x, int y) { return x < 0 || y < 0 || x >= 112 || y >= 112 || solid[x][y]; }
static bool Ok(int x, int y) { looks++; return !Solid(x, y) && !taken[x][y]; }
/* The game's rule (CanStep): no straight step in the picture, a diagonal one here, cuts a wall's corner. */
static bool Step(int ax, int ay, int bx, int by)
{
	return ax == bx || ay == by || (!Solid(ax, by) && !Solid(bx, ay));
}

/* path_same <seed>: 150 maps of 200 paths. */
int main(int, char **with)
{
	unsigned found = 0, none = 0, longest = 0;
	unsigned long before = 0, after = 0;

	srand(atoi(with[1]));
	for (int map = 0; map < 150; map++) {
		const int walls = rand() % 45, crowd = rand() % 30;

		for (int x = 0; x < 112; x++)
			for (int y = 0; y < 112; y++) {
				solid[x][y] = rand() % 100 < walls || x < 2 || y < 2 || x > 109 || y > 109;
				taken[x][y] = rand() % 100 < crowd;
			}
		for (int i = 0; i < 200; i++) {
			const unsigned most = (i % 4) == 0 ? 100 : 25;
			const int sx = 2 + rand() % 108, sy = 2 + rand() % 108;
			const int near = 1 + rand() % (most == 100 ? 90 : 26);
			int dx = sx - near + rand() % (near * 2 + 1), dy = sy - near + rand() % (near * 2 + 1);
			signed char a[101], b[101];

			dx = dx < 0 ? 0 : (dx > 111 ? 111 : dx);
			dy = dy < 0 ? 0 : (dy > 111 ? 111 : dy);
			if (i % 5 == 0)	/* a crowd around the end, now and then with a gap */
				for (int k = 0; k < 9; k++) {
					const int x = dx + k / 3 - 1, y = dy + k % 3 - 1;
					if (x >= 0 && y >= 0 && x < 112 && y < 112)
						taken[x][y] = rand() % 12 != 0;
				}
			memset(a, 99, sizeof a);
			memset(b, 99, sizeof b);
			looks = 0;
			const int na = PathOld(Ok, Step, sx, sy, dx, dy, a, most);
			before += looks;
			looks = 0;
			const int nb = PathNew(Ok, Step, sx, sy, dx, dy, b, most);
			after += looks;
			/* A monster looks at no path of 0 steps; the player does (MakePlrPath), whose paths are the ones of 100. */
			if (na != nb || ((na != 0 || most == 100) && memcmp(a, b, sizeof a) != 0)) {
				printf("DIFFERENT map %d path %d: %d,%d to %d,%d most %u, %d and %d steps\n", map, i, sx, sy, dx, dy, most, na, nb);
				return 1;
			}
			(na != 0 ? found : none)++;
			longest = (unsigned)na > longest ? na : longest;
		}
	}
	printf("the same: %u paths found, %u with none, longest %u; tiles asked %lu before, %lu now\n", found, none, longest, before, after);
	return 0;
}
