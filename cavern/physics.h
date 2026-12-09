#ifndef CAVERN_PHYSICS_H
#define CAVERN_PHYSICS_H
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct FlightWorld FlightWorld;
FlightWorld *flight_create(float x, float y);
void flight_destroy(FlightWorld *w);
int flight_wall(FlightWorld *w, float x, float y, float width, float height,
                bool portal);
void flight_wall_move(FlightWorld *w, int id, float x, float y);
void flight_wall_remove(FlightWorld *w, int id);
int flight_clear_view(FlightWorld *w, float x, float y, float end_x,
                      float end_y);
int flight_actor(FlightWorld *w, float x, float y, float side, float cut,
                 int dynamic);
int flight_actor_state(FlightWorld *w, int id, float out[4]);
void flight_force(FlightWorld *w, int id, float fx, float fy, int impulse);
int flight_projectile(FlightWorld *w, float x, float y, float vx, float vy,
                      float radius, bool spear, bool hostile);
bool flight_touches_pilot(FlightWorld *w, int id);
int flight_contact(FlightWorld *w, int id);
void flight_step(FlightWorld *w, float state[4], float dx, float dy);
#ifdef __cplusplus
}
#endif
#endif
