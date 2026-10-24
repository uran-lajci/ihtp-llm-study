#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;

struct Pat { bool mand=false, occ=false; int gender=0, age=0, los=0, rel=0, last=0, dur=0, surgeon=-1, fixedRoom=-1; vector<int> wl, sk; vector<char> incompat; string id; vector<int> rooms; };
struct Inst {
  int D, S, R, N, T, SU, A, P, O, PT; // PT = P+O
  int wAge, wSkill, wCont, wExc, wOpen, wTrans, wDelay, wUns;
  vector<string> shiftNames, roomIds, nurseIds, otIds;
  vector<int> cap; vector<Pat> pats;
  vector<int> nskill; vector<vector<int>> nmax; vector<vector<char>> nwork; vector<vector<int>> workList; // per shift
  vector<vector<int>> surMax, otAvail;
} I;

void load(const string& fn){
  ifstream f(fn); json j; f>>j;
  I.D=j["days"]; I.S=I.D*3;
  for(auto&s:j["shift_types"]) I.shiftNames.push_back(s);
  map<string,int> ageIdx; int k=0; for(auto&a:j["age_groups"]) ageIdx[a]=k++; I.A=k;
  auto&w=j["weights"]; I.wAge=w["room_mixed_age"]; I.wSkill=w["room_nurse_skill"]; I.wCont=w["continuity_of_care"]; I.wExc=w["nurse_eccessive_workload"]; I.wOpen=w["open_operating_theater"]; I.wTrans=w["surgeon_transfer"]; I.wDelay=w["patient_delay"]; I.wUns=w["unscheduled_optional"];
  map<string,int> roomIdx, surIdx, shIdx;
  for(int i=0;i<(int)I.shiftNames.size();i++) shIdx[I.shiftNames[i]]=i;
  for(auto&r:j["rooms"]){ roomIdx[r["id"]]=I.roomIds.size(); I.roomIds.push_back(r["id"]); I.cap.push_back(r["capacity"]); }
  I.R=I.roomIds.size();
  for(auto&s:j["surgeons"]){ surIdx[s["id"]]=I.surMax.size(); I.surMax.push_back(s["max_surgery_time"].get<vector<int>>()); }
  I.SU=I.surMax.size();
  for(auto&t:j["operating_theaters"]){ I.otIds.push_back(t["id"]); I.otAvail.push_back(t["availability"].get<vector<int>>()); }
  I.T=I.otIds.size();
  for(auto&p:j["patients"]){
    Pat q; q.id=p["id"]; q.mand=p["mandatory"]; q.gender=(p["gender"]=="A"?0:1); q.age=ageIdx[p["age_group"]]; q.los=p["length_of_stay"];
    q.rel=p["surgery_release_day"]; q.last=q.mand?(int)p["surgery_due_day"]:I.D-1; q.dur=p["surgery_duration"]; q.surgeon=surIdx[p["surgeon_id"]];
    q.wl=p["workload_produced"].get<vector<int>>(); q.sk=p["skill_level_required"].get<vector<int>>();
    q.incompat.assign(I.R,0); for(auto&r:p["incompatible_room_ids"]) q.incompat[roomIdx[r]]=1;
    for(int r=0;r<I.R;r++) if(!q.incompat[r]) q.rooms.push_back(r);
    I.pats.push_back(q);
  }
  I.P=I.pats.size();
  for(auto&p:j["occupants"]){
    Pat q; q.id=p["id"]; q.occ=true; q.gender=(p["gender"]=="A"?0:1); q.age=ageIdx[p["age_group"]]; q.los=p["length_of_stay"];
    q.wl=p["workload_produced"].get<vector<int>>(); q.sk=p["skill_level_required"].get<vector<int>>(); q.fixedRoom=roomIdx[p["room_id"]];
    q.incompat.assign(I.R,0);
    I.pats.push_back(q);
  }
  I.PT=I.pats.size(); I.O=I.PT-I.P;
  for(auto&n:j["nurses"]){
    I.nurseIds.push_back(n["id"]); I.nskill.push_back(n["skill_level"]);
    vector<int> mx(I.S,0); vector<char> wk(I.S,0);
    for(auto&ws:n["working_shifts"]){ int s=(int)ws["day"]*3+shIdx[ws["shift"]]; mx[s]=ws["max_load"]; wk[s]=1; }
    I.nmax.push_back(mx); I.nwork.push_back(wk);
  }
  I.N=I.nurseIds.size();
  I.workList.assign(I.S,{});
  for(int n=0;n<I.N;n++) for(int s=0;s<I.S;s++) if(I.nwork[n][s]) I.workList[s].push_back(n);
}

const long long HW = 1000;
struct Sol {
  vector<int> adm, room, ot; vector<int> nurseOf; // r*S+s
};

void writeSol(const Sol& so,const string& fn);
mutex gmx; Sol gBest; long long gCost=LLONG_MAX; int gOwner=-1;
struct Solver {
  int tid=0;
  mt19937_64 rng;
  vector<int> adm, room, ot;
  vector<vector<int>> rdList; // r*D+d
  vector<int> rdG; // (r*D+d)*2+g
  vector<int> rdAge; // (r*D+d)*A+a
  vector<int> nurseOf, rsLoad; // r*S+s
  vector<int> nLoad; // n*S+s
  vector<unsigned short> pn; // p*N+n
  vector<int> otLoad, otCnt; // t*D+d
  vector<int> surLoad; vector<int> surOt; vector<int> surDist; // su*D+d, (su*D+d)*T+t
  long long hard=0, soft=0, hardM=0; double mult=1.0;
  struct Op { int type, a, b, c, d; }; // type0: add p(a) d r t ; type1: remove p (prev d r t); type2: setNurse r s old
  vector<Op> log; bool logging=false;

  int rnd(int n){ return (int)(rng()%n); }
  double rnd01(){ return (rng()>>11)*(1.0/9007199254740992.0); }

  int ageSpread(int idx){ int mn=-1,mx=-1; for(int a=0;a<I.A;a++) if(rdAge[idx*I.A+a]){ if(mn<0) mn=a; mx=a; } return mn<0?0:mx-mn; }

  void init(uint64_t seed){
    rng.seed(seed);
    adm.assign(I.PT,-1); room.assign(I.PT,-1); ot.assign(I.PT,-1);
    rdList.assign(I.R*I.D,{}); rdG.assign(I.R*I.D*2,0); rdAge.assign(I.R*I.D*I.A,0);
    nurseOf.assign(I.R*I.S,-1); rsLoad.assign(I.R*I.S,0); nLoad.assign(I.N*I.S,0);
    pn.assign((size_t)I.PT*I.N,0); otLoad.assign(I.T*I.D,0); otCnt.assign(I.T*I.D,0);
    surLoad.assign(I.SU*I.D,0); surOt.assign(I.SU*I.D*I.T,0); surDist.assign(I.SU*I.D,0);
    hard=0; soft=0; hardM=0;
    for(int r=0;r<I.R;r++) for(int s=0;s<I.S;s++){ auto&wl=I.workList[s]; nurseOf[r*I.S+s]= wl.empty()?-1:wl[rnd(wl.size())]; }
    for(int p=0;p<I.P;p++){ if(I.pats[p].mand) hard++; else soft+=I.wUns; }
    for(int p=I.P;p<I.PT;p++) addP(p,0,I.pats[p].fixedRoom,-1);
  }
  void loadSol(const Sol& so){
    uint64_t sd=rng(); init(sd);
    for(int r=0;r<I.R;r++) for(int s=0;s<I.S;s++) if(so.nurseOf[r*I.S+s]>=0) setNurse(r,s,so.nurseOf[r*I.S+s]);
    for(int p=0;p<I.P;p++) if(so.adm[p]>=0) addP(p,so.adm[p],so.room[p],so.ot[p]);
  }
  inline int excess(int n,int s){ int v=nLoad[n*I.S+s]-I.nmax[n][s]; return v>0?v:0; }

  void addP(int p,int d,int r,int t){ change(p,d,r,t,+1); if(logging) log.push_back({0,p,d,r,t}); }
  void remP(int p){ int d=adm[p],r=room[p],t=ot[p]; change(p,d,r,t,-1); if(logging) log.push_back({1,p,d,r,t}); }

  void change(int p,int d,int r,int t,int sg){
    const Pat& q=I.pats[p];
    if(sg>0){ adm[p]=d; room[p]=r; ot[p]=t; }
    int dEnd=min(I.D,d+q.los);
    for(int dd=d;dd<dEnd;dd++){
      int idx=r*I.D+dd; auto& L=rdList[idx];
      int cnt0=L.size(); int ga=rdG[idx*2],gb=rdG[idx*2+1]; int as0=ageSpread(idx);
      long long h0=max(0,cnt0-I.cap[r])+min(ga,gb);
      if(sg>0) L.push_back(p); else { for(size_t i=0;i<L.size();i++) if(L[i]==p){ L[i]=L.back(); L.pop_back(); break; } }
      rdG[idx*2+q.gender]+=sg; rdAge[idx*I.A+q.age]+=sg;
      long long h1=max(0,(int)L.size()-I.cap[r])+min(rdG[idx*2],rdG[idx*2+1]);
      hard+=h1-h0; soft+=(long long)I.wAge*(ageSpread(idx)-as0);
      for(int sh=0;sh<3;sh++){
        int s=dd*3+sh, rel=s-3*d; int n=nurseOf[r*I.S+s];
        if(n<0){ hard+=sg; continue; }
        int sk=q.sk[rel]-I.nskill[n]; if(sk>0) soft+=sg*(long long)I.wSkill*sk;
        int e0=excess(n,s); rsLoad[r*I.S+s]+=sg*q.wl[rel]; nLoad[n*I.S+s]+=sg*q.wl[rel]; soft+=(long long)I.wExc*(excess(n,s)-e0);
        auto& c=pn[(size_t)p*I.N+n];
        if(sg>0){ if(c++==0) soft+=I.wCont; } else { if(--c==0) soft-=I.wCont; }
      }
    }
    if(!q.occ){
      int oi=t*I.D+d; int o0=max(0,otLoad[oi]-I.otAvail[t][d]);
      if(sg>0){ if(otCnt[oi]++==0) soft+=I.wOpen; } else { if(--otCnt[oi]==0) soft-=I.wOpen; }
      otLoad[oi]+=sg*q.dur; hardM+=max(0,otLoad[oi]-I.otAvail[t][d])-o0;
      int si=q.surgeon*I.D+d; int s0=max(0,surLoad[si]-I.surMax[q.surgeon][d]);
      surLoad[si]+=sg*q.dur; hardM+=max(0,surLoad[si]-I.surMax[q.surgeon][d])-s0;
      int tr0=max(0,surDist[si]-1);
      auto& c=surOt[si*I.T+t];
      if(sg>0){ if(c++==0) surDist[si]++; } else { if(--c==0) surDist[si]--; }
      soft+=(long long)I.wTrans*(max(0,surDist[si]-1)-tr0);
      soft+=sg*(long long)I.wDelay*(d-q.rel);
      if(q.mand) hard-=sg; else soft-=sg*(long long)I.wUns;
    }
    if(sg<0){ adm[p]=-1; room[p]=-1; ot[p]=-1; }
  }

  void setNurse(int r,int s,int n2){
    int n1=nurseOf[r*I.S+s]; if(n1==n2) return;
    if(logging) log.push_back({2,r,s,n1,0});
    int d=s/3; auto& L=rdList[r*I.D+d];
    for(int p:L){
      const Pat& q=I.pats[p]; int rel=s-3*adm[p];
      int a=q.sk[rel]-I.nskill[n1], b=q.sk[rel]-I.nskill[n2];
      soft+=(long long)I.wSkill*(max(0,b)-max(0,a));
      if(--pn[(size_t)p*I.N+n1]==0) soft-=I.wCont;
      if(pn[(size_t)p*I.N+n2]++==0) soft+=I.wCont;
    }
    int Ld=rsLoad[r*I.S+s];
    int e1=excess(n1,s), e2=excess(n2,s);
    nLoad[n1*I.S+s]-=Ld; nLoad[n2*I.S+s]+=Ld;
    soft+=(long long)I.wExc*(excess(n1,s)+excess(n2,s)-e1-e2);
    nurseOf[r*I.S+s]=n2;
  }
  void undo(){
    logging=false;
    for(int i=(int)log.size()-1;i>=0;i--){
      auto&o=log[i];
      if(o.type==0) change(o.a,o.b,o.c,o.d,-1);
      else if(o.type==1) change(o.a,o.b,o.c,o.d,+1);
      else setNurse(o.a,o.b,o.c);
    }
    log.clear();
  }
  long long total() const { return (long long)(mult*(hard*HW+hardM*20))+soft; }
  bool feas() const { return hard==0&&hardM==0; }

  int randOt(int d){ if(rnd(2)){ for(int k=0;k<6;k++){ int t=rnd(I.T); if(otCnt[t*I.D+d]>0) return t; } } for(int k=0;k<20;k++){ int t=rnd(I.T); if(I.otAvail[t][d]>0) return t; } return rnd(I.T); }
  int randDay(const Pat& q){ return q.rel+rnd(q.last-q.rel+1); }

  // best insertion of p over all (d,r,t)
  void greedyInsert(int p){
    const Pat& q=I.pats[p];
    long long best=LLONG_MAX; int bd=-1,br=-1,bt=-1;
    bool lg=logging; logging=false;
    for(int d=q.rel;d<=q.last;d++) for(int r:q.rooms) for(int t=0;t<I.T;t++){
      if(I.otAvail[t][d]==0) continue;
      change(p,d,r,t,+1); long long v=total(); change(p,d,r,t,-1);
      if(v<best){best=v;bd=d;br=r;bt=t;}
    }
    logging=lg;
    if(bd>=0) addP(p,bd,br,bt);
  }

  vector<vector<int>> surP;
  void bestRoom(int p,int d,int t){
    const Pat& q=I.pats[p]; long long best=LLONG_MAX; int br=-1;
    bool lg=logging; logging=false;
    for(int r:q.rooms){ change(p,d,r,t,+1); long long v=total(); change(p,d,r,t,-1); if(v<best){best=v;br=r;} }
    logging=lg; addP(p,d,br,t);
  }
  int pickPatient(){
    if(hardM>0 && rnd(2)){
      for(int k=0;k<30;k++){ int p=rnd(I.P); if(adm[p]<0) continue; const Pat&q=I.pats[p]; int d=adm[p];
        if(surLoad[q.surgeon*I.D+d]>I.surMax[q.surgeon][d] || otLoad[ot[p]*I.D+d]>I.otAvail[ot[p]][d]) return p; }
    }
    return rnd(I.P);
  }
  Sol get() const { return {adm,room,ot,nurseOf}; }

  void run(double tEnd, chrono::steady_clock::time_point start, Sol& best, long long& bestCost){
    surP.assign(I.SU,{}); for(int p=0;p<I.P;p++) surP[I.pats[p].surgeon].push_back(p);
    vector<int> order;
    for(int p=0;p<I.P;p++) order.push_back(p);
    shuffle(order.begin(),order.end(),rng);
    stable_sort(order.begin(),order.end(),[&](int a,int b){ const Pat&x=I.pats[a],&y=I.pats[b]; if(x.mand!=y.mand) return x.mand>y.mand; return x.last-x.rel<y.last-y.rel; });
    for(int p:order){ long long before=total(); greedyInsert(p); if(!I.pats[p].mand && total()>=before){ remP(p);} }
    bestCost=LLONG_MAX;
    if(getenv("DBG")) fprintf(stderr,"greedy hard=%lld hardM=%lld soft=%lld\n",hard,hardM,soft);
    if(feas()){ bestCost=soft; best=get(); }
    double T0=getenv("T0")?atof(getenv("T0")):50, T1=getenv("T1")?atof(getenv("T1")):0.5;
    int PA=getenv("PA")?atoi(getenv("PA")):60;
    long long pubCost=LLONG_MAX; int syncIdx=0; const double syncPts[5]={0.3,0.5,0.7,0.85,0.95};
    long long it=0; double T=T0; double el0=chrono::duration<double>(chrono::steady_clock::now()-start).count();
    vector<int> sched;
    while(true){
      if((it&16383)==0){ if(!feas()) mult=min(50.0,mult*1.01); else mult=max(0.1,mult/1.01); }
      if((it&255)==0){
        double el=chrono::duration<double>(chrono::steady_clock::now()-start).count();
        if(el>=tEnd) break;
        double fr=(el-el0)/(tEnd-el0);
        if(bestCost<pubCost){ lock_guard<mutex> lk(gmx); if(bestCost<gCost){ gCost=bestCost; gBest=best; gOwner=tid; } pubCost=bestCost; }
        if(syncIdx<5 && fr>=syncPts[syncIdx]){ syncIdx++; Sol tmp; bool ad=false; { lock_guard<mutex> lk(gmx); if(gOwner!=tid && gCost<bestCost){ tmp=gBest; ad=true; } }
          if(ad){ loadSol(tmp); bestCost=soft; best=tmp; pubCost=bestCost; } }
        T=T0*pow(T1/T0,fr);
        if(getenv("DBG") && (it&((1<<22)-1))==0) fprintf(stderr,"t=%.1f T=%.2f hard=%lld hm=%lld mult=%.3f soft=%lld best=%lld\n",el,T,hard,hardM,mult,soft,bestCost);
      }
      it++;
      long long c0=total();
      logging=true; log.clear();
      int mv=rnd(100);
      if(mv<PA){ mv = mv*40/PA; } else { mv = 40 + (mv-PA)*60/(100-PA); }
      if(mv<35){ // patient moves
        int p=pickPatient(); if(p<0){logging=false;continue;} const Pat& q=I.pats[p];
        int k=rnd(6);
        if(adm[p]<0 && rnd(3)==0){ if(q.mand){logging=false;continue;}
          auto& sl=surP[q.surgeon]; int p2=sl[rnd(sl.size())]; if(p2==p||adm[p2]<0||I.pats[p2].mand){logging=false;continue;}
          int d=adm[p2],r=room[p2],t=ot[p2]; remP(p2); if(d<q.rel||d>q.last) d=randDay(q); if(q.incompat[r]) r=q.rooms[rnd(q.rooms.size())]; addP(p,d,r,t);
        }
        else if(adm[p]<0){ if(q.mand) {logging=false;continue;} int d=randDay(q); if(rnd(2)) addP(p,d,q.rooms[rnd(q.rooms.size())],randOt(d)); else bestRoom(p,d,randOt(d)); }
        else if(k==0){ int d=randDay(q); remP(p); addP(p,d,q.rooms[rnd(q.rooms.size())],randOt(d)); }
        else if(k==1){ int d=adm[p],t=ot[p]; remP(p); addP(p,d,q.rooms[rnd(q.rooms.size())],t); }
        else if(k==2){ int d=randDay(q); int r=room[p]; int t=ot[p]; remP(p); if(I.otAvail[t][d]==0||rnd(2)) t=randOt(d); addP(p,d,r,t); }
        else if(k==3){ int d=adm[p],r=room[p]; remP(p); addP(p,d,r,randOt(d)); }
        else if(k==4){ if(q.mand){ int d=randDay(q); int t=ot[p]; remP(p); if(I.otAvail[t][d]==0||rnd(2)) t=randOt(d); bestRoom(p,d,t);} else remP(p); }
        else { // swap rooms with another patient
          int p2=rnd(I.P); if(p2==p||adm[p2]<0){logging=false;continue;}
          int r1=room[p],r2=room[p2]; if(r1==r2||q.incompat[r2]||I.pats[p2].incompat[r1]){logging=false;continue;}
          int d1=adm[p],t1=ot[p],d2=adm[p2],t2=ot[p2]; remP(p); remP(p2); addP(p,d1,r2,t1); addP(p2,d2,r1,t2);
        }
      } else if(mv<40 && rnd(2)){ // ejection on same surgeon
        int p=pickPatient(); if(p<0||adm[p]<0){logging=false;continue;} const Pat& q=I.pats[p];
        int d2=randDay(q); if(d2==adm[p]){logging=false;continue;}
        auto& sl=surP[q.surgeon]; int p2=-1; for(int k=0;k<12;k++){ int c=sl[rnd(sl.size())]; if(adm[c]==d2 && c!=p){p2=c;break;} } if(p2<0) p2=p;
        int t=ot[p]; int p2d=0,p2t=0; remP(p);
        if(I.otAvail[t][d2]==0||rnd(3)==0) t=randOt(d2);
        bool rm2=false;
        if(p2!=p && adm[p2]>=0){ const Pat& b=I.pats[p2]; int d3=randDay(b); int t2=ot[p2]; remP(p2);
          if(!b.mand && rnd(2)==0){rm2=true;} else { if(I.otAvail[t2][d3]==0||rnd(3)==0) t2=randOt(d3); p2d=d3; p2t=t2; } }
        bestRoom(p,d2,t);
        if(p2!=p && adm[p2]<0 && !rm2) bestRoom(p2,p2d,p2t);
      } else if(mv<40){ // swap admission days of two patients
        int p=pickPatient(); if(p<0){logging=false;continue;} int p2=rnd(2)?rnd(I.P):surP[I.pats[p].surgeon][rnd(surP[I.pats[p].surgeon].size())]; if(p==p2||adm[p]<0||adm[p2]<0){logging=false;continue;}
        const Pat&a=I.pats[p];const Pat&b=I.pats[p2];
        int d1=adm[p],d2=adm[p2]; if(d1==d2||d2<a.rel||d2>a.last||d1<b.rel||d1>b.last){logging=false;continue;}
        int r1=room[p],r2=room[p2],t1=ot[p],t2=ot[p2];
        remP(p);remP(p2); addP(p,d2,r1,t2); addP(p2,d1,r2,t1);
      } else if(mv<70){ // single nurse change
        int r=rnd(I.R), s=rnd(I.S); auto&wl=I.workList[s]; if(wl.size()<2){logging=false;continue;}
        setNurse(r,s,wl[rnd(wl.size())]);
      } else if(mv<85){ // block nurse
        int r=rnd(I.R), s=rnd(I.S); auto&wl=I.workList[s]; if(wl.empty()){logging=false;continue;}
        int n=wl[rnd(wl.size())]; int len=1+rnd(I.D/2);
        int dir=rnd(2)?1:-1;
        for(int k=0;k<len;k++){ int ss=s+dir*3*k; if(ss<0||ss>=I.S) break; if(I.nwork[n][ss]) setNurse(r,ss,n); }
        // also adjacent shifts same day
      } else if(mv<93){ // patient-centric nurse: pick patient, assign one nurse to many shifts of his stay
        int p=rnd(I.PT); if(adm[p]<0){logging=false;continue;}
        int r=room[p]; int d=adm[p]; int dEnd=min(I.D,d+I.pats[p].los);
        int s=3*(d+rnd(dEnd-d))+rnd(3); auto&wl=I.workList[s]; if(wl.empty()){logging=false;continue;}
        int n=wl[rnd(wl.size())];
        for(int ss=3*d;ss<3*dEnd;ss++) if(I.nwork[n][ss] && rnd(2)) setNurse(r,ss,n);
        setNurse(r,s,n);
      } else { // swap nurses between two rooms in a shift
        int s=rnd(I.S), r1=rnd(I.R), r2=rnd(I.R); if(r1==r2){logging=false;continue;}
        int n1=nurseOf[r1*I.S+s], n2=nurseOf[r2*I.S+s]; if(n1==n2){logging=false;continue;}
        setNurse(r1,s,n2); setNurse(r2,s,n1);
      }
      logging=false;
      long long c1=total(); long long dl=c1-c0;
      if(dl<=0 || rnd01()<exp(-dl/T)){
        log.clear();
        if(feas() && soft<bestCost){ bestCost=soft; best=get(); }
      } else undo();
    }
    iters=it;
  }
  long long iters=0;
};

void writeSol(const Sol& so,const string& fn){
  json j; j["patients"]=json::array();
  for(int p=0;p<I.P;p++){
    json x; x["id"]=I.pats[p].id;
    if(so.adm[p]<0) x["admission_day"]="none";
    else { x["admission_day"]=so.adm[p]; x["room"]=I.roomIds[so.room[p]]; x["operating_theater"]=I.otIds[so.ot[p]]; }
    j["patients"].push_back(x);
  }
  j["nurses"]=json::array();
  for(int n=0;n<I.N;n++){
    json x; x["id"]=I.nurseIds[n]; x["assignments"]=json::array();
    for(int s=0;s<I.S;s++) if(I.nwork[n][s]){
      json a; a["day"]=s/3; a["shift"]=I.shiftNames[s%3]; a["rooms"]=json::array();
      for(int r=0;r<I.R;r++) if(so.nurseOf[r*I.S+s]==n) a["rooms"].push_back(I.roomIds[r]);
      x["assignments"].push_back(a);
    }
    j["nurses"].push_back(x);
  }
  ofstream f(fn); f<<j.dump(1);
}

int main(int argc,char**argv){
  auto start=chrono::steady_clock::now();
  if(argc<5){ cerr<<"usage: ihtp inst sol time seed\n"; return 1; }
  string inst=argv[1], out=argv[2]; double tl=atof(argv[3]); uint64_t seed=strtoull(argv[4],0,10);
  load(inst);
  double tEnd=max(1.0, tl-max(1.5, tl*0.02));
  int NT=4;
  vector<Sol> bests(NT); vector<long long> bc(NT,LLONG_MAX); vector<long long> its(NT);
  vector<thread> th;
  for(int i=0;i<NT;i++) th.emplace_back([&,i]{ Solver* S=new Solver(); S->tid=i; S->init(seed*1000+i*7919+1); S->run(tEnd,start,bests[i],bc[i]); its[i]=S->iters; if(bc[i]==LLONG_MAX){ bests[i]=S->get(); } if(getenv("DBG")&&bc[i]==LLONG_MAX) writeSol(S->get(),"/tmp/inf"+to_string(i)+".json"); delete S; });
  for(auto&t:th) t.join();
  int bi=0; for(int i=0;i<NT;i++){ cerr<<"thread "<<i<<" cost "<<bc[i]<<" iters "<<its[i]<<"\n"; if(bc[i]<bc[bi]) bi=i; }
  if(bc[bi]==LLONG_MAX){ cerr<<"no feasible\n"; }
  writeSol(bests[bi],out);
  cerr<<"best "<<bc[bi]<<"\n";
}
