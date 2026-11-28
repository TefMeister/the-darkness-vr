#include <initializer_list>
#include <cmath>
#include <cstdio>
#include "vr_snake_view.h"
static void rot(float v[3], const float a[3], float ang){ // rotate v about unit axis a
  float c=std::cos(ang), s=std::sin(ang), d=v[0]*a[0]+v[1]*a[1]+v[2]*a[2];
  float x[3]={a[1]*v[2]-a[2]*v[1], a[2]*v[0]-a[0]*v[2], a[0]*v[1]-a[1]*v[0]};
  for(int i=0;i<3;++i) v[i]=v[i]*c+x[i]*s+a[i]*d*(1-c);
}
static float det(const float r[3],const float d[3],const float f[3]){
  return r[0]*(d[1]*f[2]-d[2]*f[1])-r[1]*(d[0]*f[2]-d[2]*f[0])+r[2]*(d[0]*f[1]-d[1]*f[0]);}
int fails=0;
static void cam(float yaw,float pitch,float roll,float hand,float r[3],float d[3],float f[3]){
  float D=0.0174532925f;
  f[0]=std::cos(yaw*D);f[1]=std::sin(yaw*D);f[2]=0; float up[3]={0,0,1};
  float rr[3]={f[1],-f[0],0}; // right of a level camera (x right-handed choice)
  for(int i=0;i<3;++i) rr[i]*=hand;
  float ax[3]={rr[0]*hand,rr[1]*hand,0}; // pitch axis = geometric right
  rot(f,ax,pitch*D); rot(up,ax,pitch*D);
  rot(up,f,-roll*D*hand); float rx[3]={ax[0],ax[1],ax[2]}; rot(rx,f,-roll*D*hand);
  for(int i=0;i<3;++i){ d[i]=-up[i]; r[i]=rx[i]*hand; }
}
static void check(const char* n,float yaw,float pitch,float roll,float hand,float want_yaw){
  float r[3],d[3],f[3]; cam(yaw,pitch,roll,hand,r,d,f);
  float det0=det(r,d,f);
  bool ok=dksnake::Level(r,d,f);
  float gy=std::atan2(f[1],f[0])*57.29578f; float dy=std::fmod(gy-want_yaw+540.0f,360.0f)-180.0f;
  float det1=det(r,d,f);
  bool good=ok && std::fabs(f[2])<1e-5f && std::fabs(d[2]+1)<1e-5f && std::fabs(dy)<0.05f && (det0>0)==(det1>0)
    && std::fabs(r[0]*f[0]+r[1]*f[1]+r[2]*f[2])<1e-5f && std::fabs(r[0]*r[0]+r[1]*r[1]+r[2]*r[2]-1)<1e-4f;
  if(!good) ++fails;
  std::printf("%-34s hand=%+.0f ok=%d yaw_out=%7.2f want=%7.2f f.z=%+.4f d=(%+.3f %+.3f %+.3f) det %+.2f->%+.2f %s\n",n,hand,ok,gy,want_yaw,f[2],d[0],d[1],d[2],det0,det1,good?"PASS":"FAIL");
}
int main(){
  float up0[3]={0,0,-1}; dksnake::NoteOrdinary(up0); // learn: an ordinary level view's down row points world down
  for(float hand: {1.0f,-1.0f}){
    for(float p: {-90.0f,-60.0f,-20.0f,0.0f,20.0f,60.0f,89.0f,90.0f}){ char b[64]; std::snprintf(b,64,"pitch %+.0f yaw 30",p); check(b,30,p,0,hand,30); }
    check("ceiling: roll 180, yaw 120",120,0,180,hand,120);
    check("ceiling, nose down 30",120,-30,180,hand,120);
    check("roll 45 on a slope",-70,10,45,hand,-70);
    check("wall side: roll 90 level",200,0,90,hand,200);
  }
  // straight up AND rolled: heading from the down row's level part (the roll turns it); and the held case
  float r[3],d[3],f[3]; cam(10,90,90,1,r,d,f); bool ok=dksnake::Level(r,d,f);
  std::printf("pitch +90 roll 90: ok=%d yaw_out=%.2f (the down row's level part decides; any heading is level)\n",ok,std::atan2(f[1],f[0])*57.29578f);
  float r2[3]={1,0,0}, d2[3]={0,1,0}, f2[3]={0,0,1}; // forward straight up, down row level: h = f_h + 1*d_h = (0,1)
  ok=dksnake::Level(r2,d2,f2); std::printf("degenerate check ok=%d f=(%.2f %.2f %.2f)\n",ok,f2[0],f2[1],f2[2]);
#include "sweep.inc"
  std::printf("FAILS=%d\n",fails); return fails;
}
