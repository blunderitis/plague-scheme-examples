#include "Rules.h"
#include <climits>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string_view>

static scm_val pop(scm_val &list) {
    if (!scm_is_pair(list)) throw std::runtime_error("expected a campaign list element");
    scm_val head = scm_car(list);
    list = scm_cdr(list);
    return head;
}

static int positive(scm_val v) {
    if (!scm_is_fixnum(v) || scm_to_fixnum(v) < 1 || scm_to_fixnum(v) > INT_MAX)
        throw std::runtime_error("expected a positive campaign integer");
    return static_cast<int>(scm_to_fixnum(v));
}

static std::string_view symbol(scm_val v) {
    if (!scm_is_symbol(v)) throw std::runtime_error("expected a Scheme symbol");
    auto *s = static_cast<const scm_symbol_t *>(scm_to_ptr(v));
    return {s->name, s->length};
}

Rules::Rules(const std::string &filename) : vm(nullptr, pscm_vm_destroy) {
    std::ifstream file(filename);
    if (!file) throw std::runtime_error("cannot open " + filename);
    std::string source{std::istreambuf_iterator<char>(file), {}};
    pscm_error error{};
    vm.reset(pscm_vm_create(nullptr, &error));
    if (!vm || pscm_eval(vm.get(), filename.c_str(), source.c_str(), nullptr, &error) != PSCM_OK)
        throw std::runtime_error(error.message);
    levelSpec = lookup("level-spec");
    kill = lookup("on-kill");
    decide = lookup("enemy-action");
    if (!pscm_vm_set_gc_interval(vm.get(), 256 * 1024))
        throw std::runtime_error("cannot configure evaluator collection");
}

Rules::Handle Rules::lookup(const char *name) {
    pscm_error error{};
    scm_val value;
    if (!pscm_lookup(vm.get(), name, &value, &error)) throw std::runtime_error(error.message);
    Handle retained(pscm_retain(vm.get(), value), pscm_release);
    if (!retained) throw std::bad_alloc();
    return retained;
}

scm_val Rules::call(const Handle &procedure, std::initializer_list<scm_val> args) {
    pscm_error error{};
    scm_val result;
    if (!pscm_call(vm.get(), pscm_value(procedure.get()), args.size(), args.begin(), &result, &error))
        throw std::runtime_error(error.message);
    return result;
}

LevelSpec Rules::level(int number) {
    scm_val spec = call(levelSpec, {scm_from_fixnum(number)});
    LevelSpec result{};
    result.target = positive(pop(spec));
    scm_val next = pop(spec);
    result.successor = next == SCM_FALSE ? 0 : positive(next);
    while (spec != SCM_NIL) {
        scm_val group = pop(spec);
        auto kind = symbol(pop(group));
        EnemyType type;
        if (kind == "wizard") type = TYPE_WIZARD;
        else if (kind == "goblin") type = TYPE_GOBLIN;
        else if (kind == "skeleton") type = TYPE_SKELETON;
        else if (kind == "mushroom") type = TYPE_MUSHROOM;
        else if (kind == "eye") type = TYPE_EYE;
        else throw std::runtime_error("unknown enemy " + std::string(kind));
        result.groups.emplace_back(type, positive(pop(group)));
        if (group != SCM_NIL) throw std::runtime_error("extra values in spawn group");
    }
    return result;
}

Progress Rules::onKill(int level, int kills) {
    auto decision = symbol(call(kill, {scm_from_fixnum(level), scm_from_fixnum(kills)}));
    if (decision == "continue") return Progress::Continue;
    if (decision == "advance") return Progress::Advance;
    if (decision == "victory") return Progress::Victory;
    throw std::runtime_error("unknown campaign decision");
}

static scm_val makeDistance(void *context, size_t, const scm_val *) {
    return scm_make_flonum(*static_cast<float *>(context));
}

Action Rules::enemyAction(float distance, bool wandering, bool expired) {
    pscm_error error{};
    scm_val d;
    if (!pscm_with_vm(vm.get(), makeDistance, &distance, 0, nullptr, &d, &error))
        throw std::runtime_error(error.message);
    auto action = symbol(call(decide, {d, wandering ? SCM_TRUE : SCM_FALSE, expired ? SCM_TRUE : SCM_FALSE}));
    if (action == "attack") return Action::Attack;
    if (action == "chase") return Action::Chase;
    if (action == "wander") return Action::Wander;
    if (action == "idle") return Action::Idle;
    throw std::runtime_error("unknown enemy action");
}
