// Hit geometry of the drawn soldier, compiled as C++ (game/animation.hpp) and GLSL after soldier_pose.glsl.
// Sizes and offsets mirror the actor quads of mission.vert; every quad becomes the capsule inscribed in it.
// The weapon, jet flame and ground shadow are not body. The movement capsule (capsuleDistance in
// mission_state.glsl) stays the collider for terrain and materials and never decides damage.
// Use the pose of the physics tick (currentPose(game.actor.xy)), never the interpolated one.
#ifdef __cplusplus
#define HIT_FN inline
#else
#define HIT_FN
#endif
const int BODY_NONE=0,BODY_HEAD=1,BODY_TORSO=2,BODY_PACK=3;
const int BODY_NEAR_ARM=4,BODY_FAR_ARM=5,BODY_NEAR_LEG=6,BODY_FAR_LEG=7;
const int BODY_SHAPES=12;
// Distance in pixels: contacts this close count as touching (a tangent is a hit) and entries this close are a tie.
const float HIT_SLACK=.001F;
struct BodyShape {vec2 a,b;float radius;int zone;};
struct BodyHit {float u;vec2 point;int zone;}; // BODY_NONE: u is 1 and point is the end of the segment
HIT_FN BodyShape bodyQuad(vec2 center,float width,float height,int zone){
    BodyShape s;s.radius=min(width,height)*.5F;s.zone=zone;
    vec2 half_axis=vec2(width*.5F-s.radius,height*.5F-s.radius);
    s.a=center-half_axis;s.b=center+half_axis;return s;
}
// A limb quad is drawn .5 px past both joints, so the round ends are pulled in to stop there.
HIT_FN BodyShape bodyLimb(vec2 a,vec2 b,float width,int zone){
    BodyShape s;s.radius=width*.5F;s.zone=zone;
    vec2 inset=(b-a)*((s.radius-.5F)/max(length(b-a),.001F));
    s.a=a+inset;s.b=b-inset;return s;
}
// Front to back, the reverse of the draw order in mission.vert (instance numbers on the right).
HIT_FN BodyShape bodyShape(SoldierPose p,int index){
    if(index==0)return bodyLimb(p.near_arm.joint,p.near_arm.end,2.0F,BODY_NEAR_ARM);    // 14
    if(index==1)return bodyLimb(p.near_arm.root,p.near_arm.joint,2.4F,BODY_NEAR_ARM);   // 13
    if(index==2)return bodyQuad(p.head+vec2(0,-.35F),4.5F,4.7F,BODY_HEAD);              // 10, 11: face and helmet
    if(index==3)return bodyQuad((p.hip+p.shoulder)*.5F,6.0F,7.5F,BODY_TORSO);           // 8, 9: body and vest
    if(index==4)return bodyLimb(p.near_leg.joint,p.near_leg.end,2.9F,BODY_NEAR_LEG);    // 7
    if(index==5)return bodyLimb(p.near_leg.root,p.near_leg.joint,2.5F,BODY_NEAR_LEG);   // 6
    if(index==6)return bodyQuad(p.hip,4.0F,3.0F,BODY_TORSO);                            // 5
    if(index==7)return bodyQuad(p.shoulder+vec2(-p.facing*2.5F,1.5F),3.7F,6.0F,BODY_PACK); // 4
    if(index==8)return bodyLimb(p.far_arm.joint,p.far_arm.end,2.3F,BODY_FAR_ARM);       // 3
    if(index==9)return bodyLimb(p.far_arm.root,p.far_arm.joint,1.9F,BODY_FAR_ARM);      // 2
    if(index==10)return bodyLimb(p.far_leg.joint,p.far_leg.end,2.7F,BODY_FAR_LEG);      // 1
    return bodyLimb(p.far_leg.root,p.far_leg.joint,2.3F,BODY_FAR_LEG);                  // 0
}
// First u in [0,1] where from+delta*u touches the circle, or 2. The start is outside.
HIT_FN float circleEntry(vec2 from,vec2 delta,vec2 center,float radius){
    float len=length(delta);if(len<1e-6F)return 2.0F;
    vec2 dir=delta*(1.0F/len),m=from-center;
    float along=dot(m,dir);vec2 nearest=m-dir*along;
    float inside=radius*radius-dot(nearest,nearest);
    if(inside<0.0F||along>0.0F)return 2.0F;
    float u=max(0.0F,-along-sqrt(inside))/len;
    return u<=1.0F?u:2.0F;
}
// First u in [0,1] where from+delta*u is inside the shape (0 when it starts inside), or 2.
HIT_FN float shapeEntry(vec2 from,vec2 delta,BodyShape s){
    float radius=s.radius+HIT_SLACK,len=length(s.b-s.a);
    vec2 axis=len>1e-6F?(s.b-s.a)*(1.0F/len):vec2(0,0),m=from-s.a;
    if(length(m-axis*clamp(dot(m,axis),0.0F,len))<=radius)return 0.0F;
    float best=min(circleEntry(from,delta,s.a,radius),circleEntry(from,delta,s.b,radius));
    // Straight side facing the start. The divisor is at least side-radius > 0.
    vec2 normal=vec2(-axis.y,axis.x);
    float side=dot(m,normal),change=dot(delta,normal);
    if(side<0.0F){side=-side;change=-change;}
    if(side>radius&&side+change<=radius){
        float u=min(1.0F,(side-radius)/(-change)),along=dot(m+delta*u,axis);
        if(along>=0.0F&&along<=len)best=min(best,u);
    }
    return best;
}
// First contact of the segment from-to with the body. The smallest u wins; entries within HIT_SLACK pixels of it,
// including every shape around a start inside the body, go to the shape drawn in front: near arm, head, vest,
// near leg, hip (torso), pack, far arm, far leg. A far limb therefore scores only where it sticks out.
HIT_FN BodyHit soldierHit(SoldierPose pose,vec2 from,vec2 to){
    vec2 delta=to-from;float tie=HIT_SLACK/max(length(delta),HIT_SLACK),first=2.0F;
    float entries[BODY_SHAPES];
    for(int i=0;i<BODY_SHAPES;++i){
        entries[i]=shapeEntry(from,delta,bodyShape(pose,i));first=min(first,entries[i]);
    }
    BodyHit hit;hit.u=min(first,1.0F);hit.point=from+delta*hit.u;hit.zone=BODY_NONE;
    if(first>1.0F)return hit;
    for(int i=0;i<BODY_SHAPES;++i)
        if(entries[i]<=1.0F&&entries[i]<=first+tie){hit.zone=bodyShape(pose,i).zone;return hit;}
    return hit;
}
#undef HIT_FN
