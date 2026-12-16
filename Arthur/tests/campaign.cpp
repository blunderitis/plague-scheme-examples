#include "Map.h"
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "failed: %s\n", #expr); return 1; } } while (0)

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    Rules rules(argv[1]);
    Map map(rules);
    const int targets[] = {8, 10, 20, 25, 40};
    const int counts[][5] = {{10,0,0,0,0}, {4,6,0,0,0}, {5,5,10,0,0},
                             {0,5,8,12,0}, {5,5,5,10,15}};
    for (int level = 1; level <= 5; ++level) {
        map.LoadLevel(level);
        CHECK(map.spec.target == targets[level - 1]);
        CHECK(map.spec.successor == (level == 5 ? 0 : level + 1));
        int roster[5]{};
        for (const auto &enemy : map.enemies) ++roster[enemy.type];
        for (int type = 0; type < 5; ++type) CHECK(roster[type] == counts[level - 1][type]);
        CHECK(rules.onKill(level, map.spec.target - 1) == Progress::Continue);
        for (int extra = 0; extra <= 1; ++extra)
            CHECK(rules.onKill(level, map.spec.target + extra) ==
                  (level == 5 ? Progress::Victory : Progress::Advance));
    }
    CHECK(rules.enemyAction(1.49f, false, false) == Action::Attack);
    CHECK(rules.enemyAction(1.5f, false, false) == Action::Chase);
    CHECK(rules.enemyAction(14.99f, true, true) == Action::Chase);
    CHECK(rules.enemyAction(15, false, false) == Action::Idle);
    CHECK(rules.enemyAction(15, false, true) == Action::Wander);
    CHECK(rules.enemyAction(15, true, false) == Action::Wander);
    CHECK(rules.enemyAction(15, true, true) == Action::Idle);
}
