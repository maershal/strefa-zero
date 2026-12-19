#include "world_protocol.glsl"
struct MissionState {
    vec4 actor,previous,aim,locomotion,timers;
    uvec4 status,inventory,counts,events;
    vec4 control,exitZone,body,blast,flash;
    vec4 targets[3];
};
uniform int disableBodyCoupling;
// Sparring arena: rivals[i] has ID i+1 (ID 0 is the player in MissionState); zero in every other scene.
struct ArenaActor {vec4 actor,previous,aim,locomotion;uvec4 identity;}; // identity: ID, life, active, outfit
struct ArenaState {uvec4 header;ArenaActor rivals[16];}; // header: active, generation, rival count, 0
struct Projectile { vec4 motion; vec4 info; };
// Grenade-pool slots hold C4 charges when info.x is at least C4_FLYING (no fuse); the state follows from the value:
// thrown and still flying, loose (falling after its anchor broke), stuck, set to fire. Only loose and stuck charges
// are placed, so a detonation never fires a charge still in the thrower's hand or in flight.
// Shotgun pellets live in the bullet pool with PELLET_LIFE seconds: a rifle bullet (1.2 s at 600 px/s) leaves the
// world through the solid border long before its life falls that low.
const float PELLET_LIFE=.25,C4_FLYING=200.,C4_LOOSE=250.,C4_STUCK=300.,C4_FIRE=400.;
#ifdef MISSION_READ_ONLY
layout(std430,binding=6) readonly buffer Counters {
#else
layout(std430,binding=6) buffer Counters {
#endif
    uint freeCount,requested,aliveCount,waterCount,oilCount,maxCompression,reserved0,reserved1;
    MissionState game;
    Projectile bullets[128];
    Projectile grenades[8];
    vec4 requestedBlast;uvec4 requestedBlastId;
    uvec4 transportState; // last command ID, unused, unused, terrain baseline
    CommandBatch commandBatch;EventBatch eventBatch;
    // Batched explosions (laboratory; mission with BATCHED_BLASTS): xy, radius, impulse; ID.
    vec4 blastShapes[8];uvec4 blastIds[8];
    uvec4 blastHeader; // count, tick, written (1), unused
    ArenaState arena;
};
bool bodyCouplingEnabled(){return game.status.x!=0u&&disableBodyCoupling==0;}
float capsuleDistance(vec2 p,vec2 feet){
    vec2 q=p-feet;return length(q-vec2(0,clamp(q.y,-14,-4)))-4;
}
bool bodySample(vec2 p){return bodyCouplingEnabled()&&capsuleDistance(p,game.actor.xy)<0;}
vec2 bodySamplePosition(ivec2 local){return game.actor.xy+vec2(local)+.5;}
#define atan2 atan
#include "soldier_pose.glsl"
#undef atan2
SoldierPose currentPose(vec2 feet){return soldierPose(feet,game.actor.zw,game.aim.xy,game.locomotion.x,game.aim.w,game.locomotion.y,game.locomotion.w,game.locomotion.z>.5);}
vec2 shoulder(){return currentPose(game.actor.xy).shoulder;}
vec2 gunPosition(){return currentPose(game.actor.xy).gun;}
vec2 muzzlePosition(){return currentPose(game.actor.xy).muzzle;}
