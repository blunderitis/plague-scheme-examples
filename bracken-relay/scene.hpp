#pragma once
#include "camera.hpp"
#include <array>
#include <filesystem>
#include <memory>
#include <vector>
#include <string>

enum class Kind { pine, rock, hut };
struct Object { Kind kind; Point p; float size; };
struct Goal { std::string title, description; };
struct Map {
    std::vector<Point> shore;
    std::vector<Object> objects;
    std::array<Point, 4> route;
    std::array<Goal, 2> goals;
};
struct Body { Point direction; bool prone; float flash, height, reach; };
struct Guard { Point pos; Body body; float stride; bool warden; };
struct Wolf { Point pos, direction; float phase; };
struct Bolt { Point pos, velocity; bool hostile; float height; };
struct Bomb { Point pos; float progress, startHeight; };
struct Burst { Point pos; float radius, progress; };
struct Supply { Point pos; bool medical; };
struct Frame {
    Point player, aim, camera;
    std::array<bool,2> done;
    Point warden;
    float intro, stride;
    int hp, stock;
    float hurt;
    Body body;
    std::vector<Guard> guards;
    std::vector<Wolf> wolves;
    std::vector<Bolt> bolts;
    std::vector<Bomb> bombs;
    std::vector<Burst> bursts;
    std::vector<Supply> supplies;
    int pickup;
    bool mapOpen, packWarning;
    bool complete() const { return done[0] && done[1]; }
};

class Scene {
public:
    Scene(Map map, const std::filesystem::path &font);
    ~Scene();
    void draw(const Frame &frame, float time, int width, int height);
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
