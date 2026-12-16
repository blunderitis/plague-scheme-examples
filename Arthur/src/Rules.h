#pragma once

#include "Enemy.h"
#include "embed/eval.h"
#include <initializer_list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct LevelSpec {
    int target;
    int successor; // zero denotes the final level
    std::vector<std::pair<EnemyType, int>> groups;
};

enum class Progress { Continue, Advance, Victory };
enum class Action { Attack, Chase, Wander, Idle };

class Rules {
public:
    explicit Rules(const std::string &filename);
    LevelSpec level(int number);
    Progress onKill(int level, int kills);
    Action enemyAction(float distance, bool wandering, bool expired);

private:
    using Handle = std::unique_ptr<pscm_handle, decltype(&pscm_release)>;
    std::unique_ptr<pscm_vm, decltype(&pscm_vm_destroy)> vm;
    Handle levelSpec{nullptr, pscm_release}, kill{nullptr, pscm_release}, decide{nullptr, pscm_release};
    Handle lookup(const char *name);
    scm_val call(const Handle &procedure, std::initializer_list<scm_val> args);
};
