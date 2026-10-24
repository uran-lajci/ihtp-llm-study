#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
typedef long long ll;

// ---------------- instance ----------------
struct Ent { // patient or occupant
  bool mand=false; int gender=0, age=0, los=0, rel=0, last=0, dur=0, surg=-1;
  vector<int> wl, sk; // per relative shift
  vector<int> rooms; // compatible rooms
  int fixedRoom=-1;
};
int D, S3, NS, NR, NT, NU, NN, NP, NO, NE, NSK, NAG;
ll W[8];
vector<Ent> E;
vector<int> roomCap;
vector<vector<int>> otAvail, surgMax;
vector<int> nurseSkill; vector<vector<int>> nurseMax; // -1 if not working
vector<vector<int>> shiftNurses;
vector<string> pid, rid, tid, nid, oid, shiftName;
ll HW = 1000;

void readInstance(const string& fn){
  ifstream is(fn); json j; is>>j;
  D=j["days"]; NSK=j["skill_levels"]; S3=j["shift_types"].size(); NS=D*S3;
  for(auto&s:j["shift_types"]) shiftName.push_back(s);
  vector<string> ages; for(auto&a:j["age_groups"]) ages.push_back(a); NAG=ages.size();
  auto ageOf=[&](const string&a){for(int i=0;i<NAG;i++) if(ages[i]==a) return i; return 0;};
  auto& w=j["weights"];
  W[0]=w["room_mixed_age"];W[1]=w["room_nurse_skill"];W[2]=w["continuity_of_care"];W[3]=w["nurse_eccessive_workload"];
  W[4]=w["open_operating_theater"];W[5]=w["surgeon_transfer"];W[6]=w["patient_delay"];W[7]=w["unscheduled_optional"];
  NR=j["rooms"].size(); map<string,int> rmap;
  for(int r=0;r<NR;r++){rid.push_back(j["rooms"][r]["id"]); roomCap.push_back(j["rooms"][r]["capacity"]); rmap[rid[r]]=r;}
  NT=j["operating_theaters"].size();
  for(auto&t:j["operating_theaters"]){tid.push_back(t["id"]); otAvail.push_back(t["availability"].get<vector<int>>());}
  NU=j["surgeons"].size(); map<string,int> umap;
  for(int u=0;u<NU;u++){umap[j["surgeons"][u]["id"]]=u; surgMax.push_back(j["surgeons"][u]["max_surgery_time"].get<vector<int>>());}
  NN=j["nurses"].size(); shiftNurses.assign(NS,{});
  for(int n=0;n<NN;n++){auto&x=j["nurses"][n]; nid.push_back(x["id"]); nurseSkill.push_back(x["skill_level"]);
    nurseMax.push_back(vector<int>(NS,-1));
    for(auto&ws:x["working_shifts"]){int d=ws["day"]; string sn=ws["shift"]; int k=0; for(int i=0;i<S3;i++) if(shiftName[i]==sn) k=i;
      nurseMax[n][d*S3+k]=ws["max_load"]; shiftNurses[d*S3+k].push_back(n);} }
  NP=j["patients"].size(); NO=j["occupants"].size(); NE=NP+NO; E.resize(NE);
  for(int p=0;p<NP;p++){auto&x=j["patients"][p]; Ent&e=E[p]; pid.push_back(x["id"]);
    e.mand=x["mandatory"]; e.gender = (x["gender"]=="A")?0:1; e.age=ageOf(x["age_group"]); e.los=x["length_of_stay"];
    e.rel=x["surgery_release_day"]; e.last = e.mand? (int)x["surgery_due_day"] : D-1; e.dur=x["surgery_duration"];
    e.surg=umap[x["surgeon_id"]]; e.wl=x["workload_produced"].get<vector<int>>(); e.sk=x["skill_level_required"].get<vector<int>>();
    vector<bool> inc(NR,false); for(auto&r:x["incompatible_room_ids"]) inc[rmap[r]]=true;
    for(int r=0;r<NR;r++) if(!inc[r]) e.rooms.push_back(r);
  }
  for(int o=0;o<NO;o++){auto&x=j["occupants"][o]; Ent&e=E[NP+o]; oid.push_back(x["id"]);
    e.gender=(x["gender"]=="A")?0:1; e.age=ageOf(x["age_group"]); e.los=x["length_of_stay"];
    e.wl=x["workload_produced"].get<vector<int>>(); e.sk=x["skill_level_required"].get<vector<int>>(); e.fixedRoom=rmap[x["room_id"]];}
}

// ---------------- solution state ----------------
struct State {
  vector<int> day, room, ot; // per entity (occupants: day 0)
  vector<int> rsN; // room-shift nurse [r*NS+s]
  // aux
  vector<int> rdCnt, rdG[2]; vector<int> rdAge; // [r*D+d], age [ (r*D+d)*NAG+g ]
  vector<vector<int>> rdList;
  vector<int> rsLoad, rsSk; // rsSk[(r*NS+s)*NSK+l]
  vector<int> nsLoad; // [n*NS+s]
  vector<int> otLoad, otCnt; // [t*D+d]
  vector<int> suLoad, suOt; // [u*D+d], suOt[(u*D+d)*NT+t]
  vector<int> contC; // per entity current continuity
  ll soft=0, hard=0;
  vector<ll> stamp; ll stampV=0;

  ll cost() const { return soft + HW*hard; }

  void init(){
    day.assign(NE,-1); room.assign(NE,-1); ot.assign(NE,-1); rsN.assign(NR*NS,-1);
    rdCnt.assign(NR*D,0); rdG[0].assign(NR*D,0); rdG[1].assign(NR*D,0); rdAge.assign(NR*D*NAG,0); rdList.assign(NR*D,{});
    rsLoad.assign(NR*NS,0); rsSk.assign(NR*NS*NSK,0); nsLoad.assign(NN*NS,0);
    otLoad.assign(NT*D,0); otCnt.assign(NT*D,0); suLoad.assign(NU*D,0); suOt.assign(NU*D*NT,0);
    contC.assign(NE,0); stamp.assign(NN,0); soft=0; hard=0;
    for(int p=0;p<NP;p++) if(!E[p].mand) soft+=W[7];
  }
  // cost of room-day: (soft, hard)
  inline ll rdSoft(int i) const { if(rdCnt[i]==0) return 0; int mn=-1,mx=-1; for(int g=0;g<NAG;g++) if(rdAge[i*NAG+g]){ if(mn<0) mn=g; mx=g;} return W[0]*(mx-mn);}
  inline ll rdHard(int i, int r) const { return max(0, rdCnt[i]-roomCap[r]) + min(rdG[0][i], rdG[1][i]); }
  inline ll skCost(int rs, int lvl) const { ll c=0; for(int l=lvl+1;l<NSK;l++) c+=(ll)(l-lvl)*rsSk[rs*NSK+l]; return c*W[1]; }
  inline ll nsEx(int n, int s) const { return W[3]*max(0, nsLoad[n*NS+s]-nurseMax[n][s]); }
  int distinctN(int e){
    if(day[e]<0) return 0; stampV++; int c=0; int r=room[e]; int a=day[e]; int end=min(D,a+E[e].los);
    for(int s=a*S3;s<end*S3;s++){int n=rsN[r*NS+s]; if(n>=0 && stamp[n]!=stampV){stamp[n]=stampV;c++;}}
    return c;
  }
  // add/remove entity e (sign +1/-1) at its stored day/room/ot. Returns nothing; updates soft/hard.
  void place(int e, int sgn){
    const Ent& en=E[e]; int a=day[e], r=room[e]; int end=min(D,a+en.los);
    for(int d=a; d<end; d++){
      int i=r*D+d;
      soft-=rdSoft(i); hard-=rdHard(i,r);
      rdCnt[i]+=sgn; rdG[en.gender][i]+=sgn; rdAge[i*NAG+en.age]+=sgn;
      soft+=rdSoft(i); hard+=rdHard(i,r);
      if(sgn>0) rdList[i].push_back(e); else { auto&L=rdList[i]; for(size_t k=0;k<L.size();k++) if(L[k]==e){L[k]=L.back();L.pop_back();break;} }
      for(int s=d*S3;s<(d+1)*S3;s++){
        int rs=r*NS+s; int rel = (e<NP)? s-a*S3 : s; int n=rsN[rs];
        int w=en.wl[rel], k=en.sk[rel];
        if(n>=0){ soft-=nsEx(n,s); soft-=skCost(rs,nurseSkill[n]); }
        rsLoad[rs]+=sgn*w; rsSk[rs*NSK+k]+=sgn;
        if(n>=0){ nsLoad[n*NS+s]+=sgn*w; soft+=nsEx(n,s); soft+=skCost(rs,nurseSkill[n]); }
      }
    }
    if(sgn>0){ contC[e]=distinctN(e); soft+=W[2]*contC[e]; } else { soft-=W[2]*contC[e]; contC[e]=0; }
    if(e<NP){
      int t=ot[e], u=en.surg;
      int ti=t*D+a, ui=u*D+a;
      hard-=max(0,otLoad[ti]-otAvail[t][a]); hard-=max(0,suLoad[ui]-surgMax[u][a]);
      if(otCnt[ti]>0) soft-=W[4];
      int no=0; for(int x=0;x<NT;x++) if(suOt[ui*NT+x]) no++; if(no>1) soft-=W[5]*(no-1);
      otLoad[ti]+=sgn*en.dur; suLoad[ui]+=sgn*en.dur; otCnt[ti]+=sgn; suOt[ui*NT+t]+=sgn;
      hard+=max(0,otLoad[ti]-otAvail[t][a]); hard+=max(0,suLoad[ui]-surgMax[u][a]);
      if(otCnt[ti]>0) soft+=W[4];
      no=0; for(int x=0;x<NT;x++) if(suOt[ui*NT+x]) no++; if(no>1) soft+=W[5]*(no-1);
      ll dl = W[6]*(a-en.rel);
      if(sgn>0){ soft+=dl; if(!en.mand) soft-=W[7]; } else { soft-=dl; if(!en.mand) soft+=W[7]; }
    }
  }
  void addE(int e,int d,int r,int t){ day[e]=d; room[e]=r; ot[e]=t; place(e,+1); }
  void remE(int e){ place(e,-1); day[e]=-1; room[e]=-1; ot[e]=-1; }
  void setNurse(int r,int s,int n){
    int rs=r*NS+s; int o=rsN[rs]; if(o==n) return;
    int L=rsLoad[rs];
    if(o>=0){ soft-=nsEx(o,s); soft-=skCost(rs,nurseSkill[o]); nsLoad[o*NS+s]-=L; soft+=nsEx(o,s);}
    rsN[rs]=n;
    if(n>=0){ soft-=nsEx(n,s); nsLoad[n*NS+s]+=L; soft+=nsEx(n,s); soft+=skCost(rs,nurseSkill[n]); }
    int d=s/S3;
    for(int e: rdList[r*D+d]){ soft-=W[2]*contC[e]; contC[e]=distinctN(e); soft+=W[2]*contC[e]; }
  }
  ll fullCheck(ll& h){ // recompute from scratch via fresh state
    State t; t.init(); for(int r=0;r<NR;r++) for(int s=0;s<NS;s++) t.rsN[r*NS+s]=rsN[r*NS+s];
    for(int e=0;e<NE;e++) if(day[e]>=0) t.addE(e,day[e],room[e],ot[e]);
    h=t.hard; return t.soft;
  }
};

// --------------- output ---------------
void writeSol(const State& st, const string& fn){
  json j; j["patients"]=json::array();
  for(int p=0;p<NP;p++){ json x; x["id"]=pid[p];
    if(st.day[p]<0) x["admission_day"]="none"; else { x["admission_day"]=st.day[p]; x["room"]=rid[st.room[p]]; x["operating_theater"]=tid[st.ot[p]]; }
    j["patients"].push_back(x);}
  j["nurses"]=json::array();
  for(int n=0;n<NN;n++){ json x; x["id"]=nid[n]; x["assignments"]=json::array();
    for(int s=0;s<NS;s++) if(nurseMax[n][s]>=0){ json a; a["day"]=s/S3; a["shift"]=shiftName[s%S3]; a["rooms"]=json::array();
      for(int r=0;r<NR;r++) if(st.rsN[r*NS+s]==n) a["rooms"].push_back(rid[r]);
      x["assignments"].push_back(a);}
    j["nurses"].push_back(x);}
  ofstream os(fn); os<<j.dump(1)<<endl;
}

// --------------- search ---------------
int PBEST=5; int PBP=0; double SYNCM=0;
struct Undo { int type; int a,b,c,d; }; // type0: entity e restore (a=e,b=d,c=r,d=t) ; type1: nurse (a=rs, b=old)

mutex gmx; State gBest; ll gBestCost=LLONG_MAX; int SYNC=0;
struct Solver {
  State st; mt19937_64 rng; vector<Undo> log;
  State best; ll bestCost=LLONG_MAX; bool bestFeas=false;
  double tlim; chrono::steady_clock::time_point t0;
  int rnd(int n){ return (int)(rng()%n); }
  double urand(){ return (rng()>>11)*(1.0/9007199254740992.0); }
  double elapsed(){ return chrono::duration<double>(chrono::steady_clock::now()-t0).count(); }

  void mvRem(int e){ log.push_back({0,e,st.day[e],st.room[e],st.ot[e]}); st.remE(e); }
  void mvAdd(int e,int d,int r,int t){ log.push_back({2,e,0,0,0}); st.addE(e,d,r,t); }
  void mvNurse(int r,int s,int n){ log.push_back({1,r,s,st.rsN[r*NS+s],0}); st.setNurse(r,s,n); }
  void undo(){ for(int i=(int)log.size()-1;i>=0;i--){ auto&u=log[i];
      if(u.type==0) st.addE(u.a,u.b,u.c,u.d); else if(u.type==2) st.remE(u.a); else st.setNurse(u.a,u.b,u.c);} log.clear(); }

  void initial(){
    st.init();
    for(int o=NP;o<NE;o++) st.addE(o,0,E[o].fixedRoom,-1);
    // nurses: random working nurse per room-shift
    for(int s=0;s<NS;s++) for(int r=0;r<NR;r++){ auto&L=shiftNurses[s]; if(!L.empty()) st.setNurse(r,s,L[rnd(L.size())]); }
    // mandatory patients greedily
    vector<int> ord; for(int p=0;p<NP;p++) if(E[p].mand) ord.push_back(p);
    sort(ord.begin(),ord.end(),[&](int a,int b){return E[a].last<E[b].last;});
    for(int p: ord){ ll bc=LLONG_MAX; int bd=-1,br=-1,bt=-1;
      for(int d=E[p].rel; d<=E[p].last; d++) for(int r: E[p].rooms) for(int t=0;t<NT;t++){
        ll c0=st.cost(); st.addE(p,d,r,t); ll c=st.cost()-c0; st.remE(p);
        if(c<bc){bc=c;bd=d;br=r;bt=t;} }
      st.addE(p,bd,br,bt);
    }
  }
  int randTheater(){ return rnd(NT); }
  bool randomMove(){
    int k=rnd(100);
    if(k<PBP){ // best placement for patient over rooms (and ot)
      int p=rnd(NP); const Ent&e=E[p]; if(st.day[p]<0 && e.mand) return false;
      int d = (st.day[p]>=0 && rnd(2)) ? st.day[p] : e.rel+rnd(e.last-e.rel+1);
      int od=st.day[p], orr=st.room[p], ot0=st.ot[p];
      if(od>=0) st.remE(p);
      ll bc=LLONG_MAX; int br=-1, bt=-1;
      for(int r: e.rooms){ int t = (ot0>=0? ot0 : 0); st.addE(p,d,r,t); ll c=st.cost(); st.remE(p); if(c<bc && !(d==od&&r==orr&&t==ot0)){bc=c;br=r;bt=t;} }
      if(br<0){ if(od>=0) st.addE(p,od,orr,ot0); return false; }
      for(int t=0;t<NT;t++){ st.addE(p,d,br,t); ll c=st.cost(); st.remE(p); if(c<bc && !(d==od&&br==orr&&t==ot0)){bc=c;bt=t;} }
      if(od>=0){ st.addE(p,od,orr,ot0); mvRem(p);} 
      mvAdd(p,d,br,bt); return true;
    } else if(k<40){ // patient move
      int p=rnd(NP); const Ent&e=E[p];
      if(st.day[p]<0){ if(e.mand || e.last<e.rel || e.rooms.empty()) return false; int d=e.rel+rnd(e.last-e.rel+1); mvAdd(p,d,e.rooms[rnd(e.rooms.size())],randTheater()); return true; }
      int d=st.day[p], r=st.room[p], t=st.ot[p]; int sub=rnd(6);
      if(sub==0 && !e.mand){ mvRem(p); return true; }
      if(sub<=1) r=e.rooms[rnd(e.rooms.size())];
      else if(sub==2) d=e.rel+rnd(e.last-e.rel+1);
      else if(sub==3) t=randTheater();
      else if(sub==4){ d=max(e.rel,min(e.last,d+(rnd(2)?1:-1))); }
      else { d=e.rel+rnd(e.last-e.rel+1); r=e.rooms[rnd(e.rooms.size())]; t=randTheater(); }
      if(d==st.day[p]&&r==st.room[p]&&t==st.ot[p]) return false;
      mvRem(p); mvAdd(p,d,r,t); return true;
    } else if(k<45){ // replace / ot-merge
      if(rnd(2)){
        int q=rnd(NP); if(st.day[q]>=0) return false; int p=-1;
        for(int tr=0;tr<30;tr++){ int x=rnd(NP); if(st.day[x]>=0 && !E[x].mand && E[x].surg==E[q].surg){p=x;break;} }
        if(p<0 || E[q].last<E[q].rel || E[q].rooms.empty()) return false;
        const Ent&e=E[q]; int d=max(e.rel,min(e.last,st.day[p])); int r=st.room[p];
        if(find(e.rooms.begin(),e.rooms.end(),r)==e.rooms.end()) r=e.rooms[rnd(e.rooms.size())];
        int t=st.ot[p]; mvRem(p); mvAdd(q,d,r,t); return true;
      } else {
        int p=rnd(NP); if(st.day[p]<0) return false; int d=st.day[p], t=st.ot[p]; int t2=randTheater(); if(t2==t) return false;
        for(int q=0;q<NP;q++) if(st.day[q]==d && st.ot[q]==t){ int r=st.room[q]; mvRem(q); mvAdd(q,d,r,t2);} return true;
      }
    } else if(k<50){ // swap two patients
      int p=rnd(NP), q=rnd(NP); if(p==q||st.day[p]<0||st.day[q]<0) return false;
      int sub=rnd(3);
      int dp=st.day[p],rp=st.room[p],tp=st.ot[p],dq=st.day[q],rq=st.room[q],tq=st.ot[q];
      if(sub==0){ // swap rooms
        if(rp==rq) return false;
        if(find(E[p].rooms.begin(),E[p].rooms.end(),rq)==E[p].rooms.end()) return false;
        if(find(E[q].rooms.begin(),E[q].rooms.end(),rp)==E[q].rooms.end()) return false;
        mvRem(p); mvRem(q); mvAdd(p,dp,rq,tp); mvAdd(q,dq,rp,tq); return true;
      } else if(sub==1){ // swap day+ot
        if(dq<E[p].rel||dq>E[p].last||dp<E[q].rel||dp>E[q].last||dp==dq) return false;
        mvRem(p); mvRem(q); mvAdd(p,dq,rp,tq); mvAdd(q,dp,rq,tp); return true;
      } else { // swap everything
        if(dq<E[p].rel||dq>E[p].last||dp<E[q].rel||dp>E[q].last) return false;
        if(find(E[p].rooms.begin(),E[p].rooms.end(),rq)==E[p].rooms.end()) return false;
        if(find(E[q].rooms.begin(),E[q].rooms.end(),rp)==E[q].rooms.end()) return false;
        mvRem(p); mvRem(q); mvAdd(p,dq,rq,tq); mvAdd(q,dp,rp,tp); return true;
      }
    } else if(k<50+PBEST){ // best nurse for room-shift
      int r=rnd(NR), s=rnd(NS); if(st.rdCnt[r*D+s/S3]==0) return false;
      auto&L=shiftNurses[s]; if(L.size()<2) return false; int cur=st.rsN[r*NS+s];
      ll bc=LLONG_MAX; int bn=-1;
      for(int n: L){ if(n==cur) continue; st.setNurse(r,s,n); ll c=st.cost(); if(c<bc){bc=c;bn=n;} }
      st.setNurse(r,s,cur); log.push_back({1,r,s,cur,0}); st.setNurse(r,s,bn); return true;
    } else if(k<75){ // change nurse
      int r=rnd(NR), s=rnd(NS); if(st.rdCnt[r*D+s/S3]==0) return false;
      auto&L=shiftNurses[s]; if(L.size()<2) return false; int n=L[rnd(L.size())]; if(n==st.rsN[r*NS+s]) return false;
      mvNurse(r,s,n); return true;
    } else if(k<88){ // swap nurses between rooms in same shift
      int s=rnd(NS); int r1=rnd(NR), r2=rnd(NR); int n1=st.rsN[r1*NS+s], n2=st.rsN[r2*NS+s]; if(n1==n2) return false;
      if(st.rdCnt[r1*D+s/S3]==0 && st.rdCnt[r2*D+s/S3]==0) return false;
      mvNurse(r1,s,n2); mvNurse(r2,s,n1); return true;
    } else { // block: nurse n to room r over consecutive same-type shifts
      int r=rnd(NR), s=rnd(NS); if(st.rdCnt[r*D+s/S3]==0) return false;
      auto&L=shiftNurses[s]; int n=L[rnd(L.size())];
      int len=1+rnd(D); int dir=rnd(2)?1:-1; int cnt=0;
      if(rnd(2)){
      for(int x=s, i=0; x>=0 && x<NS && i<len; x+=dir*S3, i++){ if(nurseMax[n][x]<0) break; if(st.rsN[r*NS+x]!=n){mvNurse(r,x,n);cnt++;} }
      } else {
        int d0=s/S3;
        for(int d=d0, i=0; d>=0 && d<D && i<len; d+=dir, i++){ int x=-1; for(int k=0;k<S3;k++) if(nurseMax[n][d*S3+k]>=0){x=d*S3+k;break;}
          if(x<0) break; if(st.rdCnt[r*D+d]==0) continue; if(st.rsN[r*NS+x]!=n){mvNurse(r,x,n);cnt++;} }
      }
      // also allow other shift types? keep simple
      return cnt>0;
    }
  }
  void run(double timeLimit, uint64_t seed){
    rng.seed(seed); t0=chrono::steady_clock::now(); tlim=timeLimit;
    initial();
    double T0=getenv("T0")?atof(getenv("T0")):50, T1=getenv("T1")?atof(getenv("T1")):0.1; double T=T0;
    ll it=0; int epoch=0;
    while(true){
      if((it&255)==0){ double f=elapsed()/tlim; if(f>=1) break; T=T0*pow(T1/T0,f);
        if(SYNC>0 && (int)(f*SYNC)>epoch){ epoch=(int)(f*SYNC);
          lock_guard<mutex> lk(gmx);
          if(bestFeas && bestCost<gBestCost){ gBestCost=bestCost; gBest=best; }
          if(gBestCost<LLONG_MAX && st.cost() > gBestCost + (ll)(T*SYNCM)) { st=gBest; }
        }
      }
      it++;
      ll c0=st.cost(); log.clear();
      if(!randomMove()){ undo(); continue; }
      ll c1=st.cost(); ll dl=c1-c0;
      if(dl<=0 || urand()<exp(-dl/T)){
        log.clear();
        if(st.hard==0 && st.soft<bestCost){ bestCost=st.soft; best=st; bestFeas=true; }
      } else undo();
    }
    iters=it;
  }
  ll iters=0;
};

int main(int argc, char** argv){
  if(argc<5){ fprintf(stderr,"usage: ihtp inst sol time seed\n"); return 1; }
  auto start=chrono::steady_clock::now();
  if(getenv("PBEST")) PBEST=atoi(getenv("PBEST"));
  if(getenv("SYNC")) SYNC=atoi(getenv("SYNC"));
  if(getenv("SYNCM")) SYNCM=atof(getenv("SYNCM"));
  if(getenv("PBP")) PBP=atoi(getenv("PBP"));
  if(getenv("HW")) HW=atoll(getenv("HW"));
  readInstance(argv[1]); string out=argv[2]; double tl=atof(argv[3]); uint64_t seed=atoll(argv[4]);
  double used=chrono::duration<double>(chrono::steady_clock::now()-start).count();
  double runT = max(0.5, tl*0.97 - used - 1.0);
  int NTH=4; vector<Solver> sv(NTH); vector<thread> th;
  for(int i=0;i<NTH;i++) th.emplace_back([&,i]{ sv[i].run(runT, seed*1000003ULL+i*7919+1); });
  for(auto&t:th) t.join();
  int bi=-1; for(int i=0;i<NTH;i++){ fprintf(stderr,"thread %d iters %lld best %lld feas %d cur soft %lld hard %lld\n",i,sv[i].iters,sv[i].bestCost,(int)sv[i].bestFeas,sv[i].st.soft,sv[i].st.hard);
    if(sv[i].bestFeas && (bi<0 || sv[i].bestCost<sv[bi].bestCost)) bi=i; }
  if(bi>=0){ ll h; ll s=sv[bi].best.fullCheck(h); fprintf(stderr,"best %lld recheck soft %lld hard %lld\n",sv[bi].bestCost,s,h); writeSol(sv[bi].best,out); }
  else { int b=0; for(int i=1;i<NTH;i++) if(sv[i].st.cost()<sv[b].st.cost()) b=i; writeSol(sv[b].st,out); fprintf(stderr,"NO FEASIBLE\n"); }
}
