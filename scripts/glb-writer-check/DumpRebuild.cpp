// Offline rebuild of the Skyrim exporter's skinning from its raw dump (<file>.debug.json, 5d-6a): writes a .glb with the
// positions baked on one joint, to draw with scripts/gltf-check.cmd. Usage: DumpRebuild <dump.json> <out.glb> <mode>
// (mode 0: missing bones left in place, as plugin 0.64; 1: moved to the nearest bone, as 0.65). Build like
// glb-writer-check.cmd does (cl with the plugin's vcpkg include and lib folders, plus GlbWriter.cpp).
#include <Windows.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <cmath>
#include <array>
#include <set>
#include <map>
#include "C:/ReadyPlayer2/adapters/skyrim/src/GlbWriter.h"
using json = nlohmann::json;
struct T { float r[9]; float t[3]; float s; };
T fromJ(const json& j){T x; for(int i=0;i<9;++i)x.r[i]=j[i]; for(int i=0;i<3;++i)x.t[i]=j[9+i]; x.s=j[12]; return x;}
std::array<float,3> rot(const T& a,const float* v){return {a.r[0]*v[0]+a.r[1]*v[1]+a.r[2]*v[2], a.r[3]*v[0]+a.r[4]*v[1]+a.r[5]*v[2], a.r[6]*v[0]+a.r[7]*v[1]+a.r[8]*v[2]};}
std::array<float,3> app(const T& a,const float* v){auto q=rot(a,v); return {q[0]*a.s+a.t[0], q[1]*a.s+a.t[1], q[2]*a.s+a.t[2]};}
T mul(const T& a,const T& b){T o; for(int r=0;r<3;++r)for(int c=0;c<3;++c){o.r[r*3+c]=0;for(int k=0;k<3;++k)o.r[r*3+c]+=a.r[r*3+k]*b.r[k*3+c];} auto q=rot(a,b.t); for(int i=0;i<3;++i)o.t[i]=q[i]*a.s+a.t[i]; o.s=a.s*b.s; return o;}
T inv(const T& a){T o; for(int r=0;r<3;++r)for(int c=0;c<3;++c)o.r[r*3+c]=a.r[c*3+r]; o.s=1/a.s; auto q=rot(o,a.t); for(int i=0;i<3;++i)o.t[i]=-q[i]*o.s; return o;}
std::vector<uint8_t> unhex(const std::string& s){std::vector<uint8_t> o(s.size()/2);for(size_t i=0;i<o.size();++i)o[i]=(uint8_t)std::stoi(s.substr(i*2,2),nullptr,16);return o;}
template<class X> std::vector<X> as(const std::string& s){auto b=unhex(s);std::vector<X> o(b.size()/sizeof(X));memcpy(o.data(),b.data(),o.size()*sizeof(X));return o;}
int main(int c,char**v){ std::ifstream f(v[1]); json j=json::parse(f); int mode=std::atoi(v[3]); // 0 identity for missing bones, 1 nearest bone of the same mesh, 2 nearest bone of any mesh in the same skin space (plugin 0.67)
 struct E{ std::string name; bool missing; T stb; int skin; }; std::vector<E> pool; { int si=0; for(auto& s: j["shapes"]){ if(s["skinned"]) for(auto& b: s["bones"]) pool.push_back({b["name"], b["world"].is_null(), fromJ(b["skinToBone"]), si}); ++si; } }
 auto same=[](const T& a,const T& b){ for(int i=0;i<3;++i) if(std::abs(a.t[i]-b.t[i])>0.01f) return false; for(int i=0;i<9;++i) if(std::abs(a.r[i]-b.r[i])>1e-3f) return false; return true; };
 int shapeIndex=-1;
 Glb::Model m; Glb::Joint root; root.name="root"; for(int i=0;i<16;++i){root.local[i]=(i%5==0);root.inverseBind[i]=(i%5==0);} m.joints.push_back(root);
 for(auto& s: j["shapes"]){ ++shapeIndex; if(!s["skinned"]) continue; int vc=s["vertexCount"], stride=s["stride"]; uint64_t desc=std::stoull(s["desc"].get<std::string>(),nullptr,16);
  auto raw=unhex(s["vertices"]); std::vector<float> dyn; if(s["dynamic"].is_array()) dyn=s["dynamic"].get<std::vector<float>>();
  T rootInv=fromJ(s["rootInv"]); std::vector<T> b2m; std::vector<std::array<float,3>> bindPos; std::vector<bool> missing;
  for(auto& b: s["bones"]){ T stb=fromJ(b["skinToBone"]); T bi=inv(stb); bindPos.push_back({bi.t[0],bi.t[1],bi.t[2]}); missing.push_back(b["world"].is_null());
   if(b["world"].is_null()){ T id{}; id.r[0]=id.r[4]=id.r[8]=1; id.s=1; b2m.push_back(id);} else b2m.push_back(mul(mul(rootInv,fromJ(b["world"])),stb)); }
  int fixed=0; if(mode==1) for(size_t b=0;b<b2m.size();++b){ if(!missing[b])continue; float best=1e30f; int bb=-1; for(size_t o=0;o<b2m.size();++o){ if(missing[o])continue; float d=0; for(int k=0;k<3;++k)d+=(bindPos[b][k]-bindPos[o][k])*(bindPos[b][k]-bindPos[o][k]); if(d<best){best=d;bb=(int)o;} } if(bb>=0){b2m[b]=b2m[bb];fixed++;} }
  if(mode==2){ std::set<int> sp{shapeIndex}; for(auto& a: pool) if(a.skin==shapeIndex) for(auto& o: pool) if(o.skin!=shapeIndex && same(a.stb,o.stb)) sp.insert(o.skin);
   std::map<std::string,T> world; for(auto& sh: j["shapes"]) if(sh["skinned"]) for(auto& b: sh["bones"]) if(!b["world"].is_null()) world[b["name"]]=fromJ(b["world"]);
   for(size_t b=0;b<b2m.size();++b){ if(!missing[b])continue; float best=1e30f; const E* bb=nullptr; for(auto& o: pool){ if(o.missing||!sp.count(o.skin))continue; T oi=inv(o.stb); float d=0; for(int k=0;k<3;++k)d+=(bindPos[b][k]-oi.t[k])*(bindPos[b][k]-oi.t[k]); if(d<best){best=d;bb=&o;} }
    if(bb){ b2m[b]=mul(mul(rootInv,world[bb->name]),bb->stb); fixed++; std::cerr<<"  missing "<<b<<" -> "<<bb->name<<"\n"; } } }
  std::vector<float> W(vc*4,0); std::vector<int> B(vc*4,0);
  for(auto& p: s["partitions"]){ auto vm=as<uint16_t>(p["vertexMap"]); auto w=as<float>(p["weights"]); auto pal=as<uint8_t>(p["bonePalette"]); auto bo=as<uint16_t>(p["bones"]); int bpv=p["bonesPerVertex"];
   for(size_t k=0;k<vm.size();++k) for(int q=0;q<bpv;++q){ W[vm[k]*4+q]=w[k*bpv+q]; B[vm[k]*4+q]=bo[pal[k*bpv+q]]; } }
  Glb::Primitive pr; pr.name=s["name"]; int offN=(desc>>(4*3+2))&0x3C;
  for(int i=0;i<vc;++i){ float src[3]; if(!dyn.empty()){src[0]=dyn[i*4];src[1]=dyn[i*4+1];src[2]=dyn[i*4+2];} else memcpy(src,&raw[i*stride],12);
   float p[3]={0,0,0}, sw=0; for(int q=0;q<4;++q){ float w=W[i*4+q]; if(!(w>0))continue; auto r=app(b2m[B[i*4+q]],src); for(int k=0;k<3;++k)p[k]+=r[k]*w; sw+=w;} if(sw>0) for(int k=0;k<3;++k)p[k]/=sw;
   pr.positions.insert(pr.positions.end(),{-p[0]/70,p[2]/70,p[1]/70}); pr.normals.insert(pr.normals.end(),{0,1,0}); pr.uvs.insert(pr.uvs.end(),{0,0}); pr.joints.insert(pr.joints.end(),{0,0,0,0}); pr.weights.insert(pr.weights.end(),{1,0,0,0}); }
  for(auto& p: s["partitions"]){ auto tl=as<uint16_t>(p["triList"]); for(auto x:tl) pr.indices.push_back(x); }
  std::cerr<<pr.name<<": "<<fixed<<" missing bones moved to the nearest bone\n";
  m.materials.push_back({pr.name,-1,false,0.5f,false,true,""}); pr.material=(int)m.materials.size()-1; m.primitives.push_back(pr); }
 std::string e; if(!Glb::Write(m,v[2],e)){std::cerr<<e;return 1;} return 0; }
