/*  The skies of the weather page (src/weather_sky.cpp): clouds as a volume over a flat ground, lit
 *  by the sun and seen towards the horizon. Runs on the PC, built and called by make_skies.py:
 *
 *      sky out.f32 W H key=value ...        W x H linear RGB floats, row by row from the top
 *
 *  Two tileable noise volumes (Perlin with Worley, and Worley alone) give the density D() of the
 *  air at a point between h0 and h0 + th, in km; a ray per pixel gathers what the clouds on its
 *  way send towards the eye, and at each step a few samples towards the sun and upwards say how
 *  much light gets there. The keys, with the values used for each sky, are in make_skies.py:
 *  cov cover, th depth, sc size, ero ragged edges, dens density, strat layer instead of heaps,
 *  stretch and shear by the wind, sx and sy the sun on the 800 x 480 page, si and s* its light,
 *  ai and a* the sky's, z* and h* the colour of the clear sky overhead and at the horizon. */
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <thread>
#include <vector>
#include <algorithm>
#include <functional>
#include <cstdint>
using namespace std;
struct V{float x,y,z;};
static V operator+(V a,V b){return{a.x+b.x,a.y+b.y,a.z+b.z};} static V operator*(V a,float s){return{a.x*s,a.y*s,a.z*s};}
static V operator*(V a,V b){return{a.x*b.x,a.y*b.y,a.z*b.z};}
static float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;} static V norm(V a){return a*(1/sqrtf(dot(a,a)));}
static float sat(float v){return v<0?0:v>1?1:v;} static float mixf(float a,float b,float t){return a+(b-a)*t;} static V mix(V a,V b,float t){return a*(1-t)+b*t;}
static float remap(float v,float a,float b,float c,float d){return c+(v-a)/(b-a)*(d-c);} static float sst(float a,float b,float v){v=sat((v-a)/(b-a));return v*v*(3-2*v);}
static uint32_t h3(int x,int y,int z,uint32_t s){uint32_t h=s+x*374761393u+y*668265263u+z*2147483647u*3u+z*1274126177u;h=(h^(h>>13))*1274126177u;h^=h>>16;h*=2246822519u;return h^(h>>13);}
static float r01(uint32_t h){return (h&0xffffff)/16777216.0f;}
static int md(int a,int n){a%=n;return a<0?a+n:a;}
static float perlin(V p,int n,uint32_t seed){int X=floorf(p.x),Y=floorf(p.y),Z=floorf(p.z);float fx=p.x-X,fy=p.y-Y,fz=p.z-Z;auto f=[](float t){return t*t*t*(t*(t*6-15)+10);};
  auto g=[&](int i,int j,int k){uint32_t h=h3(md(X+i,n),md(Y+j,n),md(Z+k,n),seed);float a=r01(h)*6.2831853f,c=r01(h*2654435761u)*2-1,s=sqrtf(1-c*c);return (cosf(a)*s)*(fx-i)+(sinf(a)*s)*(fy-j)+c*(fz-k);};
  float u=f(fx),v=f(fy),w=f(fz);return mixf(mixf(mixf(g(0,0,0),g(1,0,0),u),mixf(g(0,1,0),g(1,1,0),u),v),mixf(mixf(g(0,0,1),g(1,0,1),u),mixf(g(0,1,1),g(1,1,1),u),v),w);}
static float worley(V p,int n,uint32_t seed){int X=floorf(p.x),Y=floorf(p.y),Z=floorf(p.z);float m=9;for(int k=-1;k<2;k++)for(int j=-1;j<2;j++)for(int i=-1;i<2;i++){uint32_t h=h3(md(X+i,n),md(Y+j,n),md(Z+k,n),seed);
  float a=X+i+r01(h)-p.x,b=Y+j+r01(h*2654435761u)-p.y,c=Z+k+r01(h*3266489917u)-p.z;m=min(m,a*a+b*b+c*c);}return 1-sat(sqrtf(m));}
struct Tex{int n;vector<float>d;float at(V p)const{p=p*(float)n;float fx=floorf(p.x),fy=floorf(p.y),fz=floorf(p.z);int m=n-1,x=(int)fx&m,y=(int)fy&m,z=(int)fz&m,x1=(x+1)&m,y1=(y+1)&m,z1=(z+1)&m;float u=p.x-fx,v=p.y-fy,w=p.z-fz;
  auto g=[&](int a,int b,int c){return d[((size_t)c*n+b)*n+a];};return mixf(mixf(mixf(g(x,y,z),g(x1,y,z),u),mixf(g(x,y1,z),g(x1,y1,z),u),v),mixf(mixf(g(x,y,z1),g(x1,y,z1),u),mixf(g(x,y1,z1),g(x1,y1,z1),u),v),w);}};
static void par(int n,function<void(int)>f){vector<thread>t;int c=min(24u,thread::hardware_concurrency());for(int i=0;i<c;i++)t.emplace_back([=]{for(int k=i;k<n;k+=c)f(k);});for(auto&x:t)x.join();}
static map<string,float>P; static float A(const char*k,float d){auto i=P.find(k);return i==P.end()?d:i->second;}
int main(int c,char**v){int W=atoi(v[2]),H=atoi(v[3]);for(int i=4;i<c;i++){char*e=strchr(v[i],'=');P[string(v[i],e-v[i])]=atof(e+1);}
  Tex a{128},b{64};a.d.resize(128*128*128);b.d.resize(64*64*64);
  par(128,[&](int z){for(int y=0;y<128;y++)for(int x=0;x<128;x++){V p{x/128.f,y/128.f,z/128.f};float pf=0,am=.5f,s=0;for(int o=0,f=4;o<5;o++,f*=2){pf+=am*perlin(p*(float)f,f,11+o);s+=am;am*=.55f;}pf=sat(.5f+pf/s*1.1f);
    float w=.625f*worley(p*4.f,4,3)+.25f*worley(p*8.f,8,4)+.125f*worley(p*16.f,16,5);float pw=sat(remap(pf,0,1,w*.75f,1));float w2=.625f*worley(p*8.f,8,6)+.25f*worley(p*16.f,16,7)+.125f*worley(p*32.f,32,8);
    a.d[((size_t)z*128+y)*128+x]=sat(remap(pw,(1-w2)*.35f,1,0,1));}});
  par(64,[&](int z){for(int y=0;y<64;y++)for(int x=0;x<64;x++){V p{x/64.f,y/64.f,z/64.f};b.d[((size_t)z*64+y)*64+x]=.625f*worley(p*4.f,4,21)+.25f*worley(p*8.f,8,22)+.125f*worley(p*16.f,16,23);}});
  float cov=A("cov",.5f),h0=A("h0",1.4f),th=A("th",1.6f),dens=A("dens",9),sc=A("sc",.11f),str=A("stretch",1),strat=A("strat",0),ero=A("ero",.35f),ox=A("ox",0),oz=A("oz",0),K=H/236.f,f=A("f",330)*K,pad=A("pad",0),haze=A("haze",.03f),shear=A("shear",.3f);
  V sun=norm({(A("sx",328)-265)*K/f,(236-A("sy",54))*K/f,1});
  float A_ao=A("ao",.0f);V sc_{A("sr",1),A("sg",.95f),A("sb",.85f)};float si=A("si",14);V am{A("ar",.45f),A("ag",.6f),A("ab",.9f)};float ai=A("ai",1);
  V zen{A("zr",.05f),A("zg",.16f),A("zb",.48f)},hor{A("hr",.45f),A("hg",.62f),A("hb",.85f)};float glow=A("glow",1),disc=A("disc",1);
  auto D=[&](V p,bool fine){float h=(p.y-h0)/th;if(h<0||h>1)return 0.f;V q{(p.x+ox+h*shear)*sc/str,p.y*sc*1.2f,(p.z+oz)*sc};float s=a.at(q);
    float cu=sst(0,.08f,h)*sst(1,.35f,h),st=sst(0,.05f,h)*sst(1,.8f,h);float g=mixf(cu,st,strat);float big=a.at({q.x*.23f+.4f,.3f,q.z*.23f+.1f});float cc=sat(cov+(big-.45f)*A("vary",.7f));
    float d=sat(remap(s*g,1-cc,1,0,1));if(d<=0)return 0.f;if(fine){float w=b.at(q*5.3f)*.7f+b.at(q*13.1f)*.3f;float e=mixf(1-w,w,sat(h*4));d=sat(remap(d,e*ero,1,0,1));}return d*cc*dens;};
  vector<float>out((size_t)W*H*3);
  par(H,[&](int y){for(int x=0;x<W;x++){V d=norm({(x+.5f-(265.f+pad)*K)/f,(H-y-.5f)/f+.012f,1});float mu=dot(d,sun);float el=d.y;
    V sky=mix(hor,zen,powf(sat(el*1.7f),.55f));float m=max(0.f,mu);sky=sky+sc_*(glow*(.10f*powf(m,12)+.35f*powf(m,90)+1.6f*powf(m,900)));V bg=sky;if(disc>0)bg=bg+sc_*(disc*60*sst(.99962f,.99978f,mu));
    float t0=h0/el,t1=min((h0+th)/el,45.f),T=1;V L{0,0,0};float td=0,tw=0;if(t0<45){int n=96;float dt=(t1-t0)/n;float j=r01(h3(x,y,7,99));
      auto hg=[](float m,float g){return (1-g*g)/(4*3.14159f*powf(1+g*g-2*g*m,1.5f));};float ph=mixf(hg(mu,-.2f),hg(mu,.75f),.45f)+.02f;
      for(int i=0;i<n&&T>.01f;i++){float t=t0+(i+j)*dt;V p=d*t;float r=D(p,true);if(r<=.001f)continue;float od=0;float ls=.06f;V q=p;for(int k=0;k<6;k++){q=q+sun*ls;od+=D(q,k<3)*ls;ls*=1.7f;}
        float up=0;{V q2=p;float l=th*.12f;for(int k=0;k<4;k++){q2.y+=l;up+=D(q2,k<2)*l;l*=1.5f;}}float h=(p.y-h0)/th;float ao=A_ao>0?expf(-up*A_ao)+.12f:1;float be=max(expf(-od*A("ext",1.0f)),.25f*expf(-od*.25f)),pow_=1-.7f*expf(-r*.6f);V S=sc_*(si*be*ph*pow_*1.6f)+am*(ai*(.25f+.75f*h)*.5f*ao);
        float e=expf(-r*dt*1.1f);L=L+S*(T*(1-e));td+=t*T*(1-e);tw+=T*(1-e);T*=e;}}
    float hz=tw>0?1-expf(-td/tw*haze):0;V cl=L*(1-hz)+sky*(hz*(1-T));V o=cl+bg*T;size_t i=((size_t)y*W+x)*3;out[i]=o.x;out[i+1]=o.y;out[i+2]=o.z;}});
  FILE*F=fopen(v[1],"wb");fwrite(out.data(),4,out.size(),F);fclose(F);}
