// Brute-force checks of TF_HPath_Waypoint: unreachable verdicts, waypoints a unit can follow to dest, route length
// against the true shortest path, and the incremental rebuild against a full one. Run through run.sh.
#include "function.h"
#include "tf_hpath.h"
#include <cstdio>
#include <vector>
#include <queue>
#include <random>
#include <algorithm>
FakeMap Map;
int TF_Grid_Scan_Side(void) { int s = std::max(Map.MapCellX + Map.MapCellWidth, Map.MapCellY + Map.MapCellHeight) + 1; return std::min(std::max(s, 128), 256); }
static std::vector<char> pass(MAP_CELL_TOTAL);
static bool inmap(int x,int y){return x>=Map.MapCellX&&x<Map.MapCellX+Map.MapCellWidth&&y>=Map.MapCellY&&y<Map.MapCellY+Map.MapCellHeight;}
static void zone_all(){ // 8-connected flood fill, as Zone_Span
  for(auto&c:Map.cells) c.Zones[0]=0; int z=1;
  for(int c=0;c<MAP_CELL_TOTAL;c++){ if(!pass[c]||Map.cells[c].Zones[0]) continue; std::vector<int> st{c}; Map.cells[c].Zones[0]=z;
    while(!st.empty()){int a=st.back();st.pop_back();int x=a&255,y=a>>8; for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){int nx=x+dx,ny=y+dy; if(nx<0||ny<0||nx>255||ny>255)continue;int n=ny*256+nx; if(pass[n]&&!Map.cells[n].Zones[0]){Map.cells[n].Zones[0]=z;st.push_back(n);}}}
    z=z%65535+1;}
  TF_HPath_Zones_Changed(MZONEF_ALL);
}
static std::vector<int> dist_from(int src){ // true octile Dijkstra, tenths
  std::vector<int> d(MAP_CELL_TOTAL,1<<30); typedef std::pair<int,int> E; std::priority_queue<E,std::vector<E>,std::greater<E>> q; d[src]=0;q.push({0,src});
  while(!q.empty()){auto [c,a]=q.top();q.pop(); if(c>d[a])continue; int x=a&255,y=a>>8; for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){if(!dx&&!dy)continue;int nx=x+dx,ny=y+dy;if(nx<0||ny<0||nx>255||ny>255)continue;int n=ny*256+nx;if(!pass[n])continue;int nc=c+((dx&&dy)?14:10);if(nc<d[n]){d[n]=nc;q.push({nc,n});}}}
  return d;}
static void layout(const char* kind, std::mt19937& rng){
  std::fill(pass.begin(),pass.end(),0);
  Map.MapCellX=1;Map.MapCellY=1;Map.MapCellWidth=253;Map.MapCellHeight=253;
  for(int y=1;y<254;y++)for(int x=1;x<254;x++) pass[y*256+x]=1;
  if(!strcmp(kind,"maze")){ // as megamap_test_map.py's TFMAZE
    int split=1+253/2;
    for(int y=9;y<split;y+=6){bool gl=((y-1)/6)%2==0; for(int x=1;x<254;x++){bool gap=gl? x<7 : x>=254-6; if(!gap) pass[y*256+x]=0;}}
    for(int y=split+3;y<254-2;y+=5)for(int x=3;x<254-2;x+=5){pass[y*256+x]=pass[y*256+x+1]=pass[(y+1)*256+x]=pass[(y+1)*256+x+1]=0;}
  } else if(!strcmp(kind,"random")){ std::uniform_int_distribution<int> u(1,253), l(2,30);
    for(int i=0;i<300;i++){int x=u(rng),y=u(rng),len=l(rng);bool h=rng()&1; for(int k=0;k<len;k++){int cx=h?x+k:x,cy=h?y:y+k; if(cx<254&&cy<254)pass[cy*256+cx]=0;}}
    for(int i=0;i<8000;i++){pass[u(rng)*256+u(rng)]=0;}
  }
}
int main(){
  std::mt19937 rng(7);
  const char* kinds[]={"open","maze","random"};
  int bad=0;
  for(const char* kind:kinds){
    layout(kind,rng); zone_all();
    std::uniform_int_distribution<int> u(1,253);
    int tests=0,unreach_ok=0,unreach_wrong=0,missed_unreach=0,direct=0,wps=0,wp_bad=0; double worst=1,sum=0; int n=0;
    for(int t=0;t<400;t++){
      int s,d; do{s=u(rng)*256+u(rng);}while(!pass[s]); do{d=u(rng)*256+u(rng);}while(!pass[d]);
      auto ds=dist_from(s); bool reach=ds[d]<(1<<30); CELL w=TF_HPath_Waypoint(s,d,MZONE_NORMAL); tests++;
      if(w==TF_HPATH_UNREACHABLE){ if(reach) unreach_wrong++; else unreach_ok++; continue;}
      if(!reach){ int cheb=std::max(abs((s&255)-(d&255)),abs((s>>8)-(d>>8))); if(cheb>TF_HPATH_REACH) missed_unreach++; continue;}
      if(w==TF_HPATH_DIRECT){direct++;continue;}
      wps++; int cheb=std::max(abs((s&255)-(int)(w&255)),abs((s>>8)-(int)(w>>8)));
      if(!pass[w]||cheb>TF_HPATH_REACH||ds[w]>=(1<<30)){wp_bad++;continue;}
      // follow waypoints from s to d like a unit would, re-routing each hop; measure route length vs optimal
      int at=s,total=0,hops=0; bool ok=true;
      while(hops<2000){ CELL nw=TF_HPath_Waypoint(at,d,MZONE_NORMAL); int goal=(nw>=0)?(int)nw:d; auto da=dist_from(at); if(da[goal]>=(1<<30)){ok=false;break;}
        if(goal==d){total+=da[d];break;} // progress: drive 12 cells toward the waypoint along a true shortest path
        auto dg=dist_from(goal); int cur=at; for(int k=0;k<12&&cur!=goal;k++){int x=cur&255,y=cur>>8,bestn=-1,bv=dg[cur];for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){if(!dx&&!dy)continue;int nx=x+dx,ny=y+dy;if(nx<0||ny<0||nx>255||ny>255)continue;int nn=ny*256+nx;if(pass[nn]&&dg[nn]<bv){bv=dg[nn];bestn=nn;}} if(bestn<0)break; total+=((bestn&255)!=x&&(bestn>>8)!=y)?14:10; cur=bestn;}
        if(cur==at){ok=false;break;} at=cur; hops++; }
      if(!ok||hops>=2000){wp_bad++;continue;}
      double r=(double)total/ds[d]; worst=std::max(worst,r); sum+=r; n++;
    }
    printf("%-6s tests %d | unreachable right %d WRONG %d missed %d | direct %d | waypoints %d bad %d | route/optimal mean %.3f worst %.3f\n",
           kind,tests,unreach_ok,unreach_wrong,missed_unreach,direct,wps,wp_bad,n?sum/n:0,worst);
    bad+=unreach_wrong+wp_bad;
  }
  // incremental refresh must match a full rebuild: knock out walls, compare answers with a fresh graph
  layout("maze",rng); zone_all(); std::uniform_int_distribution<int> u(1,253);
  for(int k=0;k<5;k++){ int x=u(rng); for(int y=9;y<127;y+=6) pass[y*256+x]=1; }
  zone_all(); // incremental (graph already built from the earlier maze run)
  std::vector<CELL> inc; std::vector<std::pair<int,int>> q;
  for(int t=0;t<300;t++){int s,d;do{s=u(rng)*256+u(rng);}while(!pass[s]);do{d=u(rng)*256+u(rng);}while(!pass[d]);q.push_back({s,d});inc.push_back(TF_HPath_Waypoint(s,d,MZONE_NORMAL));}
  int keep=Map.MapCellWidth; Map.MapCellWidth=200; zone_all(); TF_HPath_Waypoint(q[0].first&~0, q[0].first,MZONE_NORMAL); // force a different side (full rebuild) ...
  Map.MapCellWidth=keep; zone_all(); int mism=0; // ... then back to the full map: a full rebuild
  for(size_t i=0;i<q.size();i++) if(TF_HPath_Waypoint(q[i].first,q[i].second,MZONE_NORMAL)!=inc[i]) mism++;
  printf("incremental vs full rebuild: %d of %zu answers differ\n",mism,q.size());
  bad+=mism;
  return bad?1:0;
}
