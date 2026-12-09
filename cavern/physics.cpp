#include "physics.h"
#include <Box2D/Box2D.h>
#include <cstdint>
#include <vector>

// The game stores quarter-resolution coordinates. Windfield uses 32 original
// pixels per metre, which gives eight Scheme world units per Box2D metre.
static constexpr float units = 8.0f;
static constexpr float hz = 60.0f;
struct BodyEntry {
  b2Body *body;
  b2Vec2 half;
};
struct FlightWorld {
  b2World world{b2Vec2(0, 0)};
  b2Body *pilot;
  std::vector<BodyEntry> bodies;
  std::vector<int> free_ids;
};
enum Category {
  Pilot = 1,
  Terrain = 2,
  Enemy = 4,
  FriendlyShot = 8,
  HostileShot = 16,
  Portal = 32
};
static void category(b2Body *body, uint16 group, uint16 mask = 0xffff) {
  for (auto *f = body->GetFixtureList(); f; f = f->GetNext()) {
    b2Filter filter;
    filter.categoryBits = group;
    filter.maskBits = mask;
    f->SetFilterData(filter);
  }
}
static int remember(FlightWorld *w, b2Body *body, b2Vec2 half) {
  int id;
  if (w->free_ids.empty()) {
    id = static_cast<int>(w->bodies.size());
    w->bodies.push_back({body, half});
  } else {
    id = w->free_ids.back();
    w->free_ids.pop_back();
    w->bodies[id] = {body, half};
  }
  body->SetUserData(reinterpret_cast<void *>(static_cast<uintptr_t>(id + 1)));
  return id;
}
FlightWorld *flight_create(float x, float y) {
  auto *w = new FlightWorld;
  b2BodyDef body;
  body.type = b2_dynamicBody;
  body.fixedRotation = true;
  body.linearDamping = 2;
  body.position.Set(x / units, y / units);
  w->pilot = w->world.CreateBody(&body);
  constexpr float a = 40.f / 32, b = 96.f / 32, c = 22.f / 32;
  b2Vec2 points[] = {{-a, -b + c}, {-a + c, -b}, {a - c, -b}, {a, -b + c},
                     {a, b - c},   {a - c, b},   {-a + c, b}, {-a, b - c}};
  b2PolygonShape hull;
  hull.Set(points, 8);
  w->pilot->CreateFixture(&hull, 1);
  w->pilot->CreateFixture(&hull, 1)->SetSensor(true);
  category(w->pilot, Pilot);
  return w;
}
void flight_destroy(FlightWorld *w) { delete w; }

int flight_wall(FlightWorld *w, float x, float y, float width, float height,
                bool portal) {
  if (width <= 0 || height <= 0)
    return -1;
  b2Vec2 half(width / (2 * units), height / (2 * units));
  b2BodyDef def;
  def.position.Set(x / units + half.x, y / units + half.y);
  b2Body *body = w->world.CreateBody(&def);
  b2PolygonShape shape;
  shape.SetAsBox(half.x, half.y);
  body->CreateFixture(&shape, 1);
  category(body, portal ? Portal : Terrain);
  return remember(w, body, half);
}
void flight_wall_move(FlightWorld *w, int id, float x, float y) {
  if (id < 0 || static_cast<size_t>(id) >= w->bodies.size())
    return;
  BodyEntry &wall = w->bodies[id];
  if (wall.body)
    wall.body->SetTransform({x / units + wall.half.x, y / units + wall.half.y},
                            0);
}
void flight_wall_remove(FlightWorld *w, int id) {
  if (id < 0 || static_cast<size_t>(id) >= w->bodies.size())
    return;
  BodyEntry &wall = w->bodies[id];
  if (wall.body) {
    w->world.DestroyBody(wall.body);
    wall.body = nullptr;
    w->free_ids.push_back(id);
  }
}
void flight_step(FlightWorld *w, float state[4], float dx, float dy) {
  b2Body &body = *w->pilot;
  b2Vec2 pos(state[0] / units, state[1] / units);
  b2Vec2 vel(state[2] * hz / units, state[3] * hz / units);
  if ((pos - body.GetPosition()).LengthSquared() > 1e-10f)
    body.SetTransform(pos, 0);
  if ((vel - body.GetLinearVelocity()).LengthSquared() > 1e-10f)
    body.SetLinearVelocity(vel);
  w->world.Step(1 / hz, 8, 3);
  pos = body.GetPosition();
  vel = body.GetLinearVelocity();
  if (vel.LengthSquared() < (500.f / 32) * (500.f / 32) && (dx || dy))
    body.ApplyForceToCenter({dx * 45000.f / 32, dy * 45000.f / 32}, true);
  state[0] = pos.x * units;
  state[1] = pos.y * units;
  state[2] = vel.x * units / hz;
  state[3] = vel.y * units / hz;
}

int flight_clear_view(FlightWorld *w, float x, float y, float end_x,
                      float end_y) {
  struct WallsOnly : b2RayCastCallback {
    bool clear = true;
    float32 ReportFixture(b2Fixture *fixture, const b2Vec2 &, const b2Vec2 &,
                          float32) override {
      if (fixture->GetFilterData().categoryBits != Terrain)
        return -1;
      clear = false;
      return 0;
    }
  } ray;
  if (x != end_x || y != end_y)
    w->world.RayCast(&ray, {x / units, y / units},
                     {end_x / units, end_y / units});
  return ray.clear;
}

int flight_actor(FlightWorld *w, float x, float y, float side, float cut,
                 int dynamic) {
  b2BodyDef def;
  def.fixedRotation = true;
  def.linearDamping = 2;
  def.type = dynamic ? b2_dynamicBody : b2_staticBody;
  def.position.Set(x / units, y / units);
  b2Body *body = w->world.CreateBody(&def);
  const float h = side / (2 * units), c = cut / units;
  b2Vec2 vertices[] = {{-h, -h + c}, {-h + c, -h}, {h - c, -h}, {h, -h + c},
                       {h, h - c},   {h - c, h},   {-h + c, h}, {-h, h - c}};
  b2PolygonShape hull;
  hull.Set(vertices, 8);
  body->CreateFixture(&hull, 1);
  body->CreateFixture(&hull, 1)->SetSensor(true);
  category(body, Enemy);
  return remember(w, body, {0, 0});
}

int flight_actor_state(FlightWorld *w, int id, float out[4]) {
  if (id < 0 || static_cast<size_t>(id) >= w->bodies.size() ||
      !w->bodies[id].body)
    return 0;
  b2Body *body = w->bodies[id].body;
  out[0] = body->GetPosition().x * units;
  out[1] = body->GetPosition().y * units;
  out[2] = body->GetLinearVelocity().x * units / hz;
  out[3] = body->GetLinearVelocity().y * units / hz;
  return 1;
}

void flight_force(FlightWorld *w, int id, float fx, float fy, int impulse) {
  b2Body *body = w->pilot;
  if (id >= 0) {
    if (static_cast<size_t>(id) >= w->bodies.size() || !w->bodies[id].body)
      return;
    body = w->bodies[id].body;
  }
  b2Vec2 f(fx / 32, fy / 32);
  if (impulse)
    body->ApplyLinearImpulse(f, body->GetWorldCenter(), true);
  else
    body->ApplyForceToCenter(f, true);
}

int flight_projectile(FlightWorld *w, float x, float y, float vx, float vy,
                      float radius, bool spear, bool hostile) {
  b2BodyDef def;
  def.type = b2_dynamicBody;
  def.position.Set(x / units, y / units);
  def.angle = atan2f(vy, vx);
  b2Body *body = w->world.CreateBody(&def);
  b2PolygonShape box;
  b2CircleShape circle;
  const b2Shape *shape;
  if (spear) {
    box.SetAsBox(10 / units, 5 / units);
    shape = &box;
  } else {
    circle.m_radius = radius / units;
    shape = &circle;
  }
  body->CreateFixture(shape, 1);
  body->CreateFixture(shape, 1)->SetSensor(true);
  category(body, hostile ? HostileShot : FriendlyShot,
           hostile ? (Pilot | Terrain | Portal)
                   : (Enemy | Terrain | Portal | FriendlyShot));
  body->SetLinearVelocity({vx * hz / units, vy * hz / units});
  return remember(w, body, {0, 0});
}

int flight_contact(FlightWorld *w, int id) {
  if (id < 0 || static_cast<size_t>(id) >= w->bodies.size() ||
      !w->bodies[id].body)
    return -2;
  for (auto *edge = w->bodies[id].body->GetContactList(); edge;
       edge = edge->next) {
    if (!edge->contact->IsTouching())
      continue;
    if (edge->other == w->pilot)
      return -1;
    auto cat = edge->other->GetFixtureList()->GetFilterData().categoryBits;
    if (cat == Enemy || cat == Terrain || cat == Portal)
      return static_cast<int>(
                 reinterpret_cast<uintptr_t>(edge->other->GetUserData())) -
             1;
  }
  return -2;
}

bool flight_touches_pilot(FlightWorld *w, int id) {
  if (id < 0 || static_cast<size_t>(id) >= w->bodies.size() ||
      !w->bodies[id].body)
    return false;
  for (auto *e = w->bodies[id].body->GetContactList(); e; e = e->next)
    if (e->other == w->pilot && e->contact->IsTouching())
      return true;
  return false;
}
