#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
typedef long long ll;

static const ll H = 20000; // hard penalty
struct Pat { string id; bool mand=false, fixed=false; int gender=0, age=0, los=0, rel=0, last=0, dur=0, surg=0, froom=-1; vector<char> incomp; vector<int> wl, sk; vector<int> okRooms; };

int PSS=50,PSD=90,PSR=90,PB=30,PM1=45,PM2=55,PM3=85;
int D, SPD, S, NP, NO, NA, G, NS, NT, NR, NN;
ll W[8];
vector<Pat> P; // patients then occupants
vector<string> shiftNames, ageNames;
vector<string> surgId, otId, roomId, nurseId;
vector<vector<int>> surgPats; vector<int> roomCap; vector<vector<int>> otAvail, surgMax;
vector<int> nSkill; vector<vector<int>> nMax; vector<vector<char>> nAvail; vector<vector<int>> availN;
chrono::steady_clock::time_point T0; double TL;
double elapsed(){ return chrono::duration<double>(chrono::steady_clock::now()-T0).count(); }

struct Sol { vector<int> adm, room, ot; vector<vector<int>> rsn; ll cost=LLONG_MAX; };

ll MW=50; int ADAPT=1; ll HMIN=500; ll HSTART=2000;
mutex gmu; Sol gbest; double SYNC=0;
struct State {
  mt19937_64 rng;
  vector<int> adm, room, ot;
  vector<int> rdCnt, rdA, rdB, rdAge; vector<vector<int>> rdList;
  vector<int> otLoad, otCnt, sLoad, sotCnt, sDist;
  vector<int> rsn, nLoad, pnCnt, pDist;
  ll hR=0, hM=0, hX=0; ll cost=0, hacc=0, Hc=H, Hm=H/10;
  inline int RD(int r,int d){return r*D+d;}
  inline int RS(int r,int s){return r*S+s;}
  inline int NSX(int n,int s){return n*S+s;}
  void init(uint64_t seed){
    rng.seed(seed);
    adm.assign(NA,-1); room.assign(NA,-1); ot.assign(NA,-1);
    rdCnt.assign(NR*D,0); rdA=rdCnt; rdB=rdCnt; rdAge.assign(NR*D*G,0); rdList.assign(NR*D,{});
    otLoad.assign(NT*D,0); otCnt=otLoad; sLoad.assign(NS*D,0); sotCnt.assign(NS*D*NT,0); sDist=sLoad;
    rsn.assign(NR*S,-1); nLoad.assign(NN*S,0); pnCnt.assign(NA*NN,0); pDist.assign(NA,0);
    cost=0;
    hacc=0; hR=0; hM=0; hX=0; for(int i=0;i<NP;i++){ cost += P[i].mand? Hc*MW : W[7]; if(P[i].mand){ hacc++; hX++; } }
    for(int r=0;r<NR;r++) for(int s=0;s<S;s++){ auto&v=availN[s]; rsn[RS(r,s)] = v[rng()%v.size()]; }
    for(int i=NP;i<NA;i++) cost+=addP(i,0,P[i].froom,-1);
  }
  inline ll rdCost(int r,int d,int sg){
    int k=RD(r,d); ll c=0; int cnt=rdCnt[k];
    int h=0; if(cnt>roomCap[r]) h+=(cnt-roomCap[r]);
    h+=min(rdA[k],rdB[k]); hacc+=sg*h; hR+=sg*h; c+=Hc*h;
    if(cnt>1){ int mn=-1,mx=-1; for(int g=0;g<G;g++) if(rdAge[k*G+g]){ if(mn<0)mn=g; mx=g; } c+=W[0]*(mx-mn); }
    return c;
  }
  inline ll nExc(int n,int s){ int x=nLoad[NSX(n,s)]-nMax[n][s]; return x>0? W[3]*x:0; }
  inline ll otCost(int t,int d,int sg){ int k=t*D+d; ll c=0; if(otCnt[k]>0) c+=W[4]; int x=otLoad[k]-otAvail[t][d]; if(x>0){c+=Hm*x; hacc+=sg*x; hM+=sg*x;} return c; }
  inline ll sCost(int s,int d,int sg){ int k=s*D+d; ll c=0; int x=sLoad[k]-surgMax[s][d]; if(x>0){c+=Hm*x; hacc+=sg*x; hM+=sg*x;} if(sDist[k]>1)c+=W[5]*(sDist[k]-1); return c; }
  // add patient i (sign=+1) or remove (sign=-1), returns delta
  ll upd(int i,int d,int r,int t,int sg){
    const Pat&p=P[i]; ll dc=0;
    int e=min(D,d+p.los);
    for(int dd=d;dd<e;dd++){
      int k=RD(r,dd);
      dc-=rdCost(r,dd,-1);
      rdCnt[k]+=sg; if(p.gender==0)rdA[k]+=sg; else rdB[k]+=sg; rdAge[k*G+p.age]+=sg;
      if(sg>0) rdList[k].push_back(i); else { auto&v=rdList[k]; for(size_t q=0;q<v.size();q++) if(v[q]==i){v[q]=v.back();v.pop_back();break;} }
      dc+=rdCost(r,dd,1);
      for(int s=dd*SPD;s<(dd+1)*SPD;s++){
        int n=rsn[RS(r,s)]; int o=s-d*SPD;
        dc-=nExc(n,s); nLoad[NSX(n,s)]+=sg*p.wl[o]; dc+=nExc(n,s);
        int x=p.sk[o]-nSkill[n]; if(x>0) dc+=sg*W[1]*x;
        int &c=pnCnt[i*NN+n];
        if(sg>0){ if(c==0){pDist[i]++; dc+=W[2];} c++; }
        else { c--; if(c==0){pDist[i]--; dc-=W[2];} }
      }
    }
    if(t>=0){
      dc-=otCost(t,d,-1); otCnt[t*D+d]+=sg; otLoad[t*D+d]+=sg*p.dur; dc+=otCost(t,d,1);
      int su=p.surg; int k=su*D+d;
      dc-=sCost(su,d,-1);
      sLoad[k]+=sg*p.dur; int &c=sotCnt[k*NT+t];
      if(sg>0){ if(c==0)sDist[k]++; c++; } else { c--; if(c==0)sDist[k]--; }
      dc+=sCost(su,d,1);
      dc+=sg*W[6]*(d-p.rel);
      if(p.mand){ dc-=sg*Hc*MW; hacc-=sg; hX-=sg; } else dc-=sg*W[7];
    }
    return dc;
  }
  ll addP(int i,int d,int r,int t){ adm[i]=d; room[i]=r; ot[i]=t; return upd(i,d,r,t,1); }
  ll remP(int i){ ll x=upd(i,adm[i],room[i],ot[i],-1); adm[i]=-1; room[i]=-1; ot[i]=-1; return x; }
  ll setN(int r,int s,int nn){
    int k=RS(r,s); int n=rsn[k]; if(n==nn) return 0;
    int d=s/SPD; ll dc=0; int wsum=0;
    dc-=nExc(n,s)+nExc(nn,s);
    for(int i: rdList[RD(r,d)]){
      const Pat&p=P[i]; int o=s-adm[i]*SPD;
      wsum+=p.wl[o];
      int x=p.sk[o]-nSkill[n]; if(x>0) dc-=W[1]*x;
      x=p.sk[o]-nSkill[nn]; if(x>0) dc+=W[1]*x;
      int &c1=pnCnt[i*NN+n]; c1--; if(c1==0){pDist[i]--; dc-=W[2];}
      int &c2=pnCnt[i*NN+nn]; if(c2==0){pDist[i]++; dc+=W[2];} c2++;
    }
    nLoad[NSX(n,s)]-=wsum; nLoad[NSX(nn,s)]+=wsum;
    dc+=nExc(n,s)+nExc(nn,s);
    rsn[k]=nn; return dc;
  }
  ll fullCost(){ // recompute from scratch for checking
    State t2; t2.rng.seed(1);
    t2.adm.assign(NA,-1); t2.room.assign(NA,-1); t2.ot.assign(NA,-1);
    t2.rdCnt.assign(NR*D,0); t2.rdA=t2.rdCnt; t2.rdB=t2.rdCnt; t2.rdAge.assign(NR*D*G,0); t2.rdList.assign(NR*D,{});
    t2.otLoad.assign(NT*D,0); t2.otCnt=t2.otLoad; t2.sLoad.assign(NS*D,0); t2.sotCnt.assign(NS*D*NT,0); t2.sDist=t2.sLoad;
    t2.rsn=rsn; t2.nLoad.assign(NN*S,0); t2.pnCnt.assign(NA*NN,0); t2.pDist.assign(NA,0);
    t2.Hc=Hc; t2.Hm=Hm; ll c=0; for(int i=0;i<NP;i++) c+=P[i].mand?Hc*MW:W[7];
    for(int i=0;i<NA;i++) if(adm[i]>=0) c+=t2.addP(i,adm[i],room[i],ot[i]);
    return c;
  }
  ll hardViol(){
    ll h=0;
    for(int r=0;r<NR;r++)for(int d=0;d<D;d++){int k=RD(r,d); h+=max(0,rdCnt[k]-roomCap[r])+min(rdA[k],rdB[k]);}
    for(int t=0;t<NT;t++)for(int d=0;d<D;d++) h+=max(0,otLoad[t*D+d]-otAvail[t][d]);
    for(int s=0;s<NS;s++)for(int d=0;d<D;d++) h+=max(0,sLoad[s*D+d]-surgMax[s][d]);
    for(int i=0;i<NP;i++) if(P[i].mand&&adm[i]<0) h++;
    return h;
  }
  Sol snap(){ Sol s; s.adm=adm; s.room=room; s.ot=ot; s.rsn.assign(1,rsn); s.cost=cost; return s; }
  void load(const Sol&so){
    for(int i=0;i<NP;i++) if(adm[i]>=0) cost+=remP(i);
    for(int k=0;k<NR*S;k++) cost+=setN(k/S,k%S,so.rsn[0][k]);
    for(int i=0;i<NP;i++) if(so.adm[i]>=0) cost+=addP(i,so.adm[i],so.room[i],so.ot[i]);
  }
  // ---- greedy construction
  void greedy(){
    vector<int> ord; for(int i=0;i<NP;i++) ord.push_back(i);
    shuffle(ord.begin(),ord.end(),rng);
    stable_sort(ord.begin(),ord.end(),[&](int a,int b){ if(P[a].mand!=P[b].mand) return P[a].mand; if(P[a].mand) return P[a].last<P[b].last; return false;});
    for(int i: ord){
      const Pat&p=P[i]; ll best=0; int bd=-1,br=-1,bt=-1;
      for(int d=p.rel; d<=p.last; d++) for(int r: p.okRooms){
        // quick feasibility check room capacity at day d
        if(rdCnt[RD(r,d)]>=roomCap[r]) continue;
        for(int t=0;t<NT;t++){
          if(otAvail[t][d]==0) continue;
          ll x=addP(i,d,r,t); ll y=remP(i); (void)y;
          if(x<best){best=x;bd=d;br=r;bt=t;}
        }
      }
      if(bd>=0) cost+=addP(i,bd,br,bt);
    }
  }
  // ---- SA
  struct Undo { int type, a, b, c, d; }; // type 0: patient i had (a=d,b=r,c=t) ; type1: nurse r,s,old
  vector<Undo> log;
  ll movePat(int i,int d,int r,int t){
    log.push_back({0,i,adm[i],room[i],ot[i]});
    ll dc=0; if(adm[i]>=0) dc+=remP(i); if(d>=0) dc+=addP(i,d,r,t); return dc;
  }
  ll moveN(int r,int s,int n){ log.push_back({1,r,s,rsn[RS(r,s)],0}); return setN(r,s,n); }
  void undo(){
    for(int k=(int)log.size()-1;k>=0;k--){ auto&u=log[k];
      if(u.type==0){ int i=u.a; if(adm[i]>=0) remP(i); if(u.b>=0) addP(i,u.b,u.c,u.d); }
      else setN(u.a,u.b,u.c);
    }
    log.clear();
  }
  int rint(int n){ return (int)(rng()%(uint64_t)n); }
  double rnd(){ return (rng()>>11)*(1.0/9007199254740992.0); }
  int smartRoom(int i,int d){ const Pat&p=P[i]; int r=p.okRooms[rint(p.okRooms.size())];
    if(rint(100)>=PSR) return r;
    for(int k=0;k<6;k++){ int rr=p.okRooms[rint(p.okRooms.size())]; int q=RD(rr,d); if(rr==room[i]) continue; if(rdCnt[q]<roomCap[rr] && (p.gender==0? rdB[q]==0 : rdA[q]==0)) return rr; }
    return r; }
  int smartDay(int i){ const Pat&p=P[i]; int span=p.last-p.rel+1; int d=p.rel+rint(span);
    if(rint(100)>=PSD) return d;
    for(int k=0;k<8;k++){ int dd=p.rel+rint(span); if(dd==adm[i]) continue; if(sLoad[p.surg*D+dd]+p.dur<=surgMax[p.surg][dd]) return dd; }
    return d; }
  int surgT(int i,int d){ int k=P[i].surg*D+d; if(rint(100)<70){ int c=0,pick=-1; for(int tt=0;tt<NT;tt++) if(sotCnt[k*NT+tt]>0 && !(adm[i]==d&&ot[i]==tt&&sotCnt[k*NT+tt]==1)){ c++; if(rint(c)==0) pick=tt; } if(pick>=0) return pick; } return randOT(d); }
  int randOT(int d){ for(int k=0;k<10;k++){int t=rint(NT); if(otAvail[t][d]>0) return t;} return rint(NT); }
  ll doMove(){
    int mt=rint(100);
    if(mt<PM1){
      int i=rint(NP); const Pat&p=P[i]; if(p.okRooms.empty()) return 0;
      if(adm[i]<0){
        int d=smartDay(i); int r=smartRoom(i,d);
        // prefer surgeon's existing theater
        int t=randOT(d);
        if(rint(2)){ int k=p.surg*D+d; for(int tt=0;tt<NT;tt++) if(sotCnt[k*NT+tt]>0){t=tt;break;} }
        return movePat(i,d,r,t);
      }
      int v=rint(10);
      if(v<3){ int d=smartDay(i); int t=surgT(i,d); return movePat(i,d,room[i],t); }
      if(v<6){ int r=smartRoom(i,adm[i]); return movePat(i,adm[i],r,ot[i]); }
      if(v<8){ int t=rint(2)?surgT(i,adm[i]):randOT(adm[i]); return movePat(i,adm[i],room[i],t); }
      if(v<9){ int d=adm[i]+(rint(2)?1:-1); if(d<p.rel||d>p.last) return movePat(i,adm[i],room[i],ot[i]); int t=ot[i]; if(otAvail[t][d]==0) t=randOT(d); return movePat(i,d,room[i],t);}
      if(!p.mand) return movePat(i,-1,-1,-1);
      int d=smartDay(i); int r=smartRoom(i,d); return movePat(i,d,r,randOT(d));
    } else if(mt<PM2){
      // swap two scheduled patients: rooms or (day,room,ot) / swap scheduled with unscheduled
      int i=rint(NP), j=rint(NP); if(i==j) return 0;
      if(adm[i]<0&&adm[j]<0) return 0;
      if(adm[i]<0) swap(i,j);
      if(adm[j]<0 && rint(100)<PSS){ auto&L=surgPats[P[j].surg]; for(int k=0;k<10;k++){ int c=L[rint(L.size())]; if(adm[c]>=0&&!P[c].mand){ i=c; break; } } }
      const Pat&pi=P[i]; const Pat&pj=P[j]; if(pi.okRooms.empty()||pj.okRooms.empty()) return 0;
      if(adm[j]<0){ // replace i by j
        if(pi.mand) return 0;
        int d=adm[i]; if(d<pj.rel||d>pj.last) d=pj.rel+rint(pj.last-pj.rel+1);
        int r=room[i]; if(pj.incomp[r]) r=pj.okRooms[rint(pj.okRooms.size())];
        int t=ot[i]; if(otAvail[t][d]==0) t=randOT(d);
        ll dc=movePat(i,-1,-1,-1); dc+=movePat(j,d,r,t); return dc;
      }
      if(rint(2)){
        int ri=room[i], rj=room[j]; if(ri==rj||pi.incomp[rj]||pj.incomp[ri]) return 0;
        ll dc=movePat(i,adm[i],rj,ot[i]); dc+=movePat(j,adm[j],ri,ot[j]); return dc;
      } else {
        int di=adm[i],dj=adm[j]; if(dj<pi.rel||dj>pi.last||di<pj.rel||di>pj.last) return 0;
        int ri=room[i], rj=room[j]; if(pi.incomp[rj]||pj.incomp[ri]) return 0;
        int ti=ot[i], tj=ot[j];
        ll dc=movePat(i,-1,-1,-1); dc+=movePat(j,di,ri,ti); dc+=movePat(i,dj,rj,tj); return dc;
      }
    } else if(mt<PM3){
      int r=rint(NR), s=rint(S); auto&v=availN[s]; int n=v[rint(v.size())];
      if(rint(100)<PB){ int s2 = rint(2)? s-SPD : s+SPD; if(s2>=0&&s2<S){ int n2=rsn[RS(r,s2)]; if(nAvail[n2][s]) n=n2; } }
      int len=1+rint(rint(2)?3:10); ll dc=0;
      int step = rint(3)==0 ? 1 : SPD;
      for(int j=0;j<len;j++){ int ss=s+j*step; if(ss>=S||!nAvail[n][ss]) break; dc+=moveN(r,ss,n); }
      return dc;
    } else {
      int s=rint(S); int r1=rint(NR), r2=rint(NR); if(r1==r2) return 0;
      int len=1+rint(4); ll dc=0;
      for(int j=0;j<len;j++){ int ss=s+j*SPD; if(ss>=S) break; int a=rsn[RS(r1,ss)], b=rsn[RS(r2,ss)]; dc+=moveN(r1,ss,b); dc+=moveN(r2,ss,a); }
      return dc;
    }
  }
  Sol best;
  void run(double tEnd, double Tstart, double Tend){
    best=snap(); if(hacc>0) best.cost=LLONG_MAX;
    double t0=elapsed(); double T=Tstart; double nextSync=t0+SYNC; long it=0;
    while(true){
      if((it&1023)==0){ double now=elapsed(); if(now>=tEnd) break;
        if(SYNC>0 && now>=nextSync){ nextSync+=SYNC; lock_guard<mutex> lk(gmu);
          if(best.cost<gbest.cost) gbest=best; else if(gbest.cost<best.cost){ load(gbest); best=gbest; } } double f=(now-t0)/(tEnd-t0); T=Tstart*pow(Tend/Tstart,f); }
      it++;
      if(ADAPT && (it%50000)==0){ ll soft=cost-Hc*hR-Hm*hM-Hc*MW*hX; if(hacc>0) Hc=min<ll>(2000000,(ll)(Hc*1.3)+1); else Hc=max<ll>(HMIN,(ll)(Hc/1.1)); Hm=max(1LL,Hc/10); cost=soft+Hc*hR+Hm*hM+Hc*MW*hX; }
      log.clear();
      ll dc=doMove();
      if(dc<=0 || rnd()<exp(-dc/T)){ cost+=dc; log.clear(); if(hacc==0 && cost<best.cost){ best=snap(); } }
      else undo();
    }
    iters=it;
  }
  long iters=0;
};

void readInput(const string&fn){
  ifstream is(fn); json j; is>>j;
  const char* wn[8]={"room_mixed_age","room_nurse_skill","continuity_of_care","nurse_eccessive_workload","open_operating_theater","surgeon_transfer","patient_delay","unscheduled_optional"};
  for(int k=0;k<8;k++) W[k]=j["weights"][wn[k]];
  D=j["days"]; for(auto&x:j["shift_types"]) shiftNames.push_back(x); SPD=shiftNames.size(); S=D*SPD;
  for(auto&x:j["age_groups"]) ageNames.push_back(x); G=ageNames.size();
  map<string,int> sm, om, rm, am;
  for(int i=0;i<G;i++) am[ageNames[i]]=i;
  for(auto&x:j["surgeons"]){ sm[x["id"]]=surgId.size(); surgId.push_back(x["id"]); surgMax.push_back(x["max_surgery_time"].get<vector<int>>()); }
  for(auto&x:j["operating_theaters"]){ otId.push_back(x["id"]); otAvail.push_back(x["availability"].get<vector<int>>()); }
  for(auto&x:j["rooms"]){ rm[x["id"]]=roomId.size(); roomId.push_back(x["id"]); roomCap.push_back(x["capacity"]); }
  NS=surgId.size(); NT=otId.size(); NR=roomId.size();
  for(auto&x:j["patients"]){
    Pat p; p.id=x["id"]; p.mand=x["mandatory"]; p.gender = x["gender"]=="A"?0:1; p.age=am[x["age_group"]]; p.los=x["length_of_stay"];
    p.rel=x["surgery_release_day"]; p.last = p.mand? (int)x["surgery_due_day"] : D-1; p.dur=x["surgery_duration"]; p.surg=sm[x["surgeon_id"]];
    p.incomp.assign(NR,0); if(x.contains("incompatible_room_ids")&&!x["incompatible_room_ids"].is_null()) for(auto&r:x["incompatible_room_ids"]) p.incomp[rm[r]]=1;
    for(int r=0;r<NR;r++) if(!p.incomp[r]) p.okRooms.push_back(r);
    p.wl=x["workload_produced"].get<vector<int>>(); p.sk=x["skill_level_required"].get<vector<int>>();
    P.push_back(p);
  }
  NP=P.size();
  surgPats.assign(NS,{}); for(int i=0;i<NP;i++) surgPats[P[i].surg].push_back(i);
  for(auto&x:j["occupants"]){
    Pat p; p.id=x["id"]; p.mand=true; p.fixed=true; p.gender = x["gender"]=="A"?0:1; p.age=am[x["age_group"]]; p.los=x["length_of_stay"];
    p.rel=0; p.last=0; p.froom=rm[x["room_id"]]; p.incomp.assign(NR,0);
    p.wl=x["workload_produced"].get<vector<int>>(); p.sk=x["skill_level_required"].get<vector<int>>();
    P.push_back(p);
  }
  NA=P.size(); NO=NA-NP;
  for(auto&x:j["nurses"]){
    nurseId.push_back(x["id"]); nSkill.push_back(x["skill_level"]);
    vector<int> mx(S,0); vector<char> av(S,0);
    for(auto&w:x["working_shifts"]){ int d=w["day"]; string sn=w["shift"]; int sh=find(shiftNames.begin(),shiftNames.end(),sn)-shiftNames.begin(); int s=d*SPD+sh; mx[s]=w["max_load"]; av[s]=1; }
    nMax.push_back(mx); nAvail.push_back(av);
  }
  NN=nurseId.size();
  availN.assign(S,{});
  for(int n=0;n<NN;n++) for(int s=0;s<S;s++) if(nAvail[n][s]) availN[s].push_back(n);
}

void writeSol(const string&fn,const Sol&so){
  json out; out["patients"]=json::array();
  for(int i=0;i<NP;i++){
    json p; p["id"]=P[i].id;
    if(so.adm[i]<0) p["admission_day"]="none";
    else { p["admission_day"]=so.adm[i]; p["room"]=roomId[so.room[i]]; p["operating_theater"]=otId[so.ot[i]]; }
    out["patients"].push_back(p);
  }
  out["nurses"]=json::array();
  for(int n=0;n<NN;n++){
    json nj; nj["id"]=nurseId[n]; nj["assignments"]=json::array();
    for(int s=0;s<S;s++) if(nAvail[n][s]){
      json a; a["day"]=s/SPD; a["shift"]=shiftNames[s%SPD]; a["rooms"]=json::array();
      for(int r=0;r<NR;r++) if(so.rsn[0][r*S+s]==n) a["rooms"].push_back(roomId[r]);
      nj["assignments"].push_back(a);
    }
    out["nurses"].push_back(nj);
  }
  ofstream os(fn); os<<out.dump(1)<<endl;
}

int main(int argc,char**argv){
  T0=chrono::steady_clock::now();
  if(argc<5){ cerr<<"usage: ihtp inst sol time seed\n"; return 1; }
  string inF=argv[1], outF=argv[2]; TL=atof(argv[3]); uint64_t seed=atoll(argv[4]);
  readInput(inF); if(getenv("ADAPT"))ADAPT=atoi(getenv("ADAPT")); if(getenv("HMIN"))HMIN=atoll(getenv("HMIN")); if(getenv("HSTART"))HSTART=atoll(getenv("HSTART")); if(getenv("SYNC")) SYNC=atof(getenv("SYNC"));
  if(getenv("PSS"))PSS=atoi(getenv("PSS")); if(getenv("PSD"))PSD=atoi(getenv("PSD")); if(getenv("PSR"))PSR=atoi(getenv("PSR")); if(getenv("PB"))PB=atoi(getenv("PB")); if(getenv("PM1"))PM1=atoi(getenv("PM1")); if(getenv("PM2"))PM2=atoi(getenv("PM2")); if(getenv("PM3"))PM3=atoi(getenv("PM3"));
  int NTH=getenv("NTH")?atoi(getenv("NTH")):4; double TS=getenv("TS")?atof(getenv("TS")):20.0, TE=getenv("TE")?atof(getenv("TE")):0.1;
  double tEnd = TL - max(1.0, TL*0.01) ;
  vector<State> st(NTH);
  vector<thread> th;
  for(int k=0;k<NTH;k++) th.emplace_back([&,k](){
    State&s=st[k]; if(getenv("HW")){ s.Hc=atoll(getenv("HW")); s.Hm=max(1LL,s.Hc/10);} s.init(seed*1000+k*7919+1); s.greedy(); if(ADAPT){ ll soft=s.cost-s.Hc*s.hR-s.Hm*s.hM-s.Hc*MW*s.hX; s.Hc=HSTART; s.Hm=max(1LL,s.Hc/10); s.cost=soft+s.Hc*s.hR+s.Hm*s.hM+s.Hc*MW*s.hX; }
    s.run(tEnd, TS, TE);
  });
  for(auto&t:th) t.join();
  int bi=0; for(int k=0;k<NTH;k++){
    State&s=st[k]; if(s.best.cost==LLONG_MAX){ s.best=s.snap(); s.best.cost=LLONG_MAX/2; } s.load(s.best);
    cerr<<"thread "<<k<<" best "<<s.best.cost<<" recomputed "<<s.fullCost()<<" hard "<<s.hardViol()<<" iters "<<s.iters<<"\n";
    if(st[k].best.cost<st[bi].best.cost) bi=k;
  }
  writeSol(outF, st[bi].best);
  cerr<<"best cost "<<st[bi].best.cost<<" time "<<elapsed()<<"\n";
}
