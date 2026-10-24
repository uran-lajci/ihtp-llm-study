#include <bits/stdc++.h>
#include "json.hpp"
using namespace std;
using json = nlohmann::json;
typedef long long ll;

// ---------------- Instance ----------------
int D, S, R, T, N, P, O, SG, A, L;
int wAge, wSkill, wCont, wExc, wOpen, wTrans, wDelay, wUnsch;
vector<string> shiftNames, ageNames;
struct Person { string id; int gender, age, los; vector<int> wl, sk; bool mand=false; int release=0, last=0, surgeon=-1, dur=0; int fixedRoom=-1; vector<char> incomp; };
vector<Person> pers; // patients then occupants
vector<int> roomCap; vector<string> roomId;
vector<string> otId; vector<vector<int>> otAvail;
vector<string> surgId; vector<vector<int>> surgMax;
vector<string> nurseId; vector<int> nurseSkill; vector<vector<int>> nurseMax; // [n][s] -1 not working
vector<vector<int>> workNurses; // [s]
vector<vector<int>> compatRooms; // per patient
ll HWc = 5000, HWm = 5000;
vector<vector<int>> surgPat;

void readInstance(const string& fn){
  ifstream is(fn); json j; is>>j;
  D=j["days"]; L=j["skill_levels"]; 
  for(auto&x:j["shift_types"]) shiftNames.push_back(x);
  for(auto&x:j["age_groups"]) ageNames.push_back(x);
  A=ageNames.size(); S=D*3;
  auto& w=j["weights"];
  wAge=w["room_mixed_age"]; wSkill=w["room_nurse_skill"]; wCont=w["continuity_of_care"]; wExc=w["nurse_eccessive_workload"];
  wOpen=w["open_operating_theater"]; wTrans=w["surgeon_transfer"]; wDelay=w["patient_delay"]; wUnsch=w["unscheduled_optional"];
  map<string,int> rmap, smap, amap;
  for(auto& r: j["rooms"]){ rmap[r["id"]]=roomId.size(); roomId.push_back(r["id"]); roomCap.push_back(r["capacity"]); }
  R=roomId.size();
  for(auto& t: j["operating_theaters"]){ otId.push_back(t["id"]); otAvail.push_back(t["availability"].get<vector<int>>()); }
  T=otId.size();
  for(auto& s: j["surgeons"]){ smap[s["id"]]=surgId.size(); surgId.push_back(s["id"]); surgMax.push_back(s["max_surgery_time"].get<vector<int>>()); }
  SG=surgId.size();
  for(int i=0;i<A;i++) amap[ageNames[i]]=i;
  map<string,int> shmap; for(int i=0;i<3;i++) shmap[shiftNames[i]]=i;
  for(auto& p: j["patients"]){
    Person x; x.id=p["id"]; x.gender = (p["gender"]=="A"?0:1); x.age=amap[p["age_group"]]; x.los=p["length_of_stay"];
    x.wl=p["workload_produced"].get<vector<int>>(); x.sk=p["skill_level_required"].get<vector<int>>();
    x.mand=p["mandatory"]; x.release=p["surgery_release_day"];
    x.last = x.mand ? min((int)p["surgery_due_day"], D-1) : D-1;
    x.surgeon=smap[p["surgeon_id"]]; x.dur=p["surgery_duration"];
    x.incomp.assign(R,0); for(auto& r: p["incompatible_room_ids"]) x.incomp[rmap[r]]=1;
    pers.push_back(x);
  }
  P=pers.size();
  for(auto& p: j["occupants"]){
    Person x; x.id=p["id"]; x.gender = (p["gender"]=="A"?0:1); x.age=amap[p["age_group"]]; x.los=p["length_of_stay"];
    x.wl=p["workload_produced"].get<vector<int>>(); x.sk=p["skill_level_required"].get<vector<int>>();
    x.fixedRoom=rmap[p["room_id"]]; x.mand=true; x.incomp.assign(R,0);
    pers.push_back(x);
  }
  O=pers.size()-P;
  for(auto& n: j["nurses"]){
    nurseId.push_back(n["id"]); nurseSkill.push_back(n["skill_level"]);
    vector<int> mx(S,-1);
    for(auto& ws: n["working_shifts"]){ int s=(int)ws["day"]*3+shmap[ws["shift"]]; mx[s]=ws["max_load"]; }
    nurseMax.push_back(mx);
  }
  N=nurseId.size();
  workNurses.assign(S,{});
  for(int n=0;n<N;n++) for(int s=0;s<S;s++) if(nurseMax[n][s]>=0) workNurses[s].push_back(n);
  surgPat.assign(SG,{}); for(int p=0;p<P;p++) surgPat[pers[p].surgeon].push_back(p);
  compatRooms.assign(P,{});
  for(int p=0;p<P;p++) for(int r=0;r<R;r++) if(!pers[p].incomp[r]) compatRooms[p].push_back(r);
}

struct RNG { uint64_t s; RNG(uint64_t x){s=x*0x9E3779B97F4A7C15ULL+12345; for(int i=0;i<5;i++) next();}
  uint64_t next(){ s^=s<<13; s^=s>>7; s^=s<<17; return s; }
  int operator()(int n){ return (int)(next()%(uint64_t)n); }
  double uni(){ return (next()>>11)*(1.0/9007199254740992.0); } };

// ---------------- State ----------------
struct State {
  vector<int> adm, room, ot;
  vector<int> cnt, gcnt, acnt; // [r*D+d], [(r*D+d)*2+g], [(r*D+d)*A+a]
  vector<vector<int>> rdList;
  vector<int> otLoad, otCnt; // [t*D+d]
  vector<int> sLoad, sOT, sNum; // sLoad[sg*D+d], sOT[(sg*D+d)*T+t], sNum[sg*D+d]
  vector<int> nurse; // [r*S+s]
  vector<int> rsLoad; vector<int> rsSkill; // [r*S+s], [(r*S+s)*L+l]
  vector<int> nLoad; // [n*S+s]
  vector<int> pn; // [p*N+n]
  ll soft=0, hard=0, hardm=0;
  ll obj() const { return soft + HWc*hard + HWm*hardm; }
  bool feas() const { return hard==0 && hardm==0; }

  void init(){
    adm.assign(P+O,-1); room.assign(P+O,-1); ot.assign(P+O,-1);
    cnt.assign(R*D,0); gcnt.assign(R*D*2,0); acnt.assign(R*D*A,0); rdList.assign(R*D,{});
    otLoad.assign(T*D,0); otCnt.assign(T*D,0); sLoad.assign(SG*D,0); sOT.assign(SG*D*T,0); sNum.assign(SG*D,0);
    nurse.assign(R*S,-1); rsLoad.assign(R*S,0); rsSkill.assign(R*S*L,0); nLoad.assign(N*S,0); pn.assign((P+O)*N,0);
    soft=0; hard=0; hardm=0;
    for(int p=0;p<P;p++) if(!pers[p].mand) soft+=wUnsch;
  }
  inline int roomHard(int i){ return max(0,cnt[i]-roomCap[i/D]) + min(gcnt[2*i],gcnt[2*i+1]); }
  inline int roomAge(int i){ if(!cnt[i]) return 0; int lo=-1,hi=-1; for(int a=0;a<A;a++) if(acnt[i*A+a]){ if(lo<0) lo=a; hi=a;} return hi-lo; }
  inline int exc(int n,int s){ return max(0,nLoad[n*S+s]-nurseMax[n][s]); }
  inline int skillPen(int i,int n){ int k=nurseSkill[n]; int c=0; for(int l=k+1;l<L;l++) c+=rsSkill[i*L+l]*(l-k); return c; }

  void place(int p,int sgn){
    const Person& x=pers[p]; int a=adm[p], r=room[p];
    int dEnd=min(D,a+x.los);
    for(int d=a; d<dEnd; d++){
      int i=r*D+d;
      hard-=roomHard(i); soft-=(ll)wAge*roomAge(i);
      cnt[i]+=sgn; gcnt[2*i+x.gender]+=sgn; acnt[i*A+x.age]+=sgn;
      if(sgn>0) rdList[i].push_back(p); else { auto& v=rdList[i]; for(size_t q=0;q<v.size();q++) if(v[q]==p){ v[q]=v.back(); v.pop_back(); break; } }
      hard+=roomHard(i); soft+=(ll)wAge*roomAge(i);
      for(int k=0;k<3;k++){
        int s=d*3+k, idx=(d-a)*3+k, n=nurse[r*S+s];
        int w=x.wl[idx], sk=x.sk[idx];
        rsLoad[r*S+s]+=sgn*w; rsSkill[(r*S+s)*L+sk]+=sgn;
        if(n>=0){
          soft-=(ll)wExc*exc(n,s); nLoad[n*S+s]+=sgn*w; soft+=(ll)wExc*exc(n,s);
          int k2=nurseSkill[n]; if(sk>k2) soft+=(ll)sgn*wSkill*(sk-k2);
          if(sgn>0){ if(pn[p*N+n]++==0) soft+=wCont; } else { if(--pn[p*N+n]==0) soft-=wCont; }
        }
      }
    }
    if(p<P){
      int t=ot[p], g=x.surgeon, ti=t*D+a, gi=g*D+a;
      hardm-= max(0,otLoad[ti]-otAvail[t][a]) + max(0,sLoad[gi]-surgMax[g][a]);
      soft-= (ll)wOpen*(otCnt[ti]>0) + (ll)wTrans*max(0,sNum[gi]-1);
      otLoad[ti]+=sgn*x.dur; otCnt[ti]+=sgn; sLoad[gi]+=sgn*x.dur;
      int& c=sOT[gi*T+t]; if(sgn>0){ if(c++==0) sNum[gi]++; } else { if(--c==0) sNum[gi]--; }
      hardm+= max(0,otLoad[ti]-otAvail[t][a]) + max(0,sLoad[gi]-surgMax[g][a]);
      soft+= (ll)wOpen*(otCnt[ti]>0) + (ll)wTrans*max(0,sNum[gi]-1);
      soft+= (ll)sgn*wDelay*(a-x.release);
      if(!x.mand) soft-= (ll)sgn*wUnsch;
    }
  }
  void setNurse(int r,int s,int nn){
    int i=r*S+s; int o=nurse[i]; if(o==nn) return;
    int Ld=rsLoad[i], d=s/3;
    if(o>=0){ soft-=(ll)wExc*exc(o,s); nLoad[o*S+s]-=Ld; soft+=(ll)wExc*exc(o,s); soft-=(ll)wSkill*skillPen(i,o); }
    if(nn>=0){ soft-=(ll)wExc*exc(nn,s); nLoad[nn*S+s]+=Ld; soft+=(ll)wExc*exc(nn,s); soft+=(ll)wSkill*skillPen(i,nn); }
    for(int p: rdList[r*D+d]){
      if(o>=0){ if(--pn[p*N+o]==0) soft-=wCont; }
      if(nn>=0){ if(pn[p*N+nn]++==0) soft+=wCont; }
    }
    nurse[i]=nn;
  }
};

chrono::steady_clock::time_point T0;
double elapsed(){ return chrono::duration<double>(chrono::steady_clock::now()-T0).count(); }

void writeSolution(const State& st, const string& fn){
  json j; j["patients"]=json::array();
  for(int p=0;p<P;p++){
    json x; x["id"]=pers[p].id;
    if(st.adm[p]<0) x["admission_day"]="none";
    else { x["admission_day"]=st.adm[p]; x["room"]=roomId[st.room[p]]; x["operating_theater"]=otId[st.ot[p]]; }
    j["patients"].push_back(x);
  }
  j["nurses"]=json::array();
  for(int n=0;n<N;n++){
    json x; x["id"]=nurseId[n]; x["assignments"]=json::array();
    for(int s=0;s<S;s++) if(nurseMax[n][s]>=0){
      json a; a["day"]=s/3; a["shift"]=shiftNames[s%3]; a["rooms"]=json::array();
      for(int r=0;r<R;r++) if(st.nurse[r*S+s]==n) a["rooms"].push_back(roomId[r]);
      x["assignments"].push_back(a);
    }
    j["nurses"].push_back(x);
  }
  ofstream os(fn); os<<j.dump(1);
}

thread_local RNG* grng;
int pickOT(State& st,int p,int d){
  RNG& rng=*grng;
  if(d<0) return -1;
  if(rng(3)==0) return rng(T);
  int g=pers[p].surgeon, dur=pers[p].dur;
  int best=-1, bs=-1;
  for(int t=0;t<T;t++){
    int ti=t*D+d; int sc=0;
    if(st.otLoad[ti]+dur<=otAvail[t][d]) sc+=4;
    if(st.sOT[(g*D+d)*T+t]>0) sc+=2;
    if(st.otCnt[ti]>0) sc+=1;
    sc=sc*16+rng(16);
    if(sc>bs){bs=sc;best=t;}
  }
  return best;
}
double gTs=100, gTe=1; int gM1=25,gM2=28,gM3=35,gM4=60;
mutex gm; State* gBest=nullptr; ll gBestObj=LLONG_MAX;
struct Result { State best; ll bestObj=LLONG_MAX; bool feas=false; };

void solve(int tid, uint64_t seed, double tlim, Result* res){
  RNG rng(seed*7919+tid*104729+1); RNG rng2(seed*31+tid*17+5); grng=&rng2;
  State st; st.init();
  // nurses: random working nurse for every room-shift
  for(int r=0;r<R;r++) for(int s=0;s<S;s++) if(!workNurses[s].empty()){
    // prefer same nurse as previous day same shift
    int nn=-1;
    if(s>=3){ int pv=st.nurse[r*S+s-3]; if(pv>=0 && nurseMax[pv][s]>=0) nn=pv; }
    if(nn<0) nn=workNurses[s][rng(workNurses[s].size())];
    st.setNurse(r,s,nn);
  }
  // occupants
  for(int p=P;p<P+O;p++){ st.adm[p]=0; st.room[p]=pers[p].fixedRoom; st.place(p,1); }
  // greedy mandatory
  vector<int> ord; for(int p=0;p<P;p++) if(pers[p].mand) ord.push_back(p);
  shuffle(ord.begin(),ord.end(),mt19937(seed+tid));
  stable_sort(ord.begin(),ord.end(),[&](int a,int b){ return pers[a].last-pers[a].release < pers[b].last-pers[b].release; });
  for(int p: ord){
    ll bestv=LLONG_MAX; int bd=-1,br=-1,bt=-1;
    for(int d=pers[p].release; d<=pers[p].last; d++) for(int r: compatRooms[p]){
      int t=rng(T);
      st.adm[p]=d; st.room[p]=r; st.ot[p]=t; ll before=st.obj(); st.place(p,1); ll v=st.obj()-before; st.place(p,-1);
      v = v*16 + rng(16);
      if(v<bestv){bestv=v;bd=d;br=r;bt=t;}
    }
    st.adm[p]=bd; st.room[p]=br; st.ot[p]=bt; st.place(p,1);
  }
  res->best=st; res->bestObj=st.obj(); res->feas=st.feas();
  // SA
  double Tstart=gTs, Tend=gTe;
  double startT=elapsed();
  double dur=max(0.1, tlim-startT);
  double temp=Tstart;
  ll it=0; int syncI=0; vector<double> syncPts={0.3,0.5,0.65,0.8,0.9};
  vector<int> schedList; // not maintained; sample randomly
  vector<pair<int,int>> undo; undo.reserve(256);
  while(true){
    if((it&255)==0){
      double e=elapsed(); if(e>=tlim) break;
      double fr=(e-startT)/dur; temp=Tstart*pow(Tend/Tstart,fr);
      if(syncI<(int)syncPts.size() && fr>=syncPts[syncI]){
        syncI++;
        lock_guard<mutex> lk(gm);
        if(res->feas && res->bestObj<gBestObj){ *gBest=res->best; gBestObj=res->bestObj; }
        if(gBestObj<LLONG_MAX) st=*gBest;
      }
    }
    it++;
    ll before=st.obj();
    int mv=rng(100);
    if(mv<gM1){
      // patient move
      int p=rng(P); const Person& x=pers[p];
      int oa=st.adm[p], orr=st.room[p], oo=st.ot[p];
      int na,nr,no; bool newOT=false;
      if(oa<0){
        na=x.release+rng(x.last-x.release+1); nr=compatRooms[p][rng(compatRooms[p].size())]; newOT=true;
      } else {
        int k=rng(10);
        if(!x.mand && k==0){ na=-1; nr=-1; no=-1; }
        else {
          na=oa; nr=orr; no=oo;
          if(k<=3){ na=x.release+rng(x.last-x.release+1); newOT=true; }
          else if(k<=6) nr=compatRooms[p][rng(compatRooms[p].size())];
          else if(k<=8) newOT=true;
          else { na=x.release+rng(x.last-x.release+1); nr=compatRooms[p][rng(compatRooms[p].size())]; newOT=true; }
        }
      }
      if(oa>=0) st.place(p,-1);
      if(newOT) no=pickOT(st,p,na);
      if(na==oa&&nr==orr&&no==oo){ st.place(p,1); continue; }
      st.adm[p]=na; st.room[p]=nr; st.ot[p]=no;
      if(na>=0) st.place(p,1);
      ll delta=st.obj()-before;
      if(delta<=0 || rng.uni()<exp(-delta/temp)){} else {
        if(na>=0) st.place(p,-1);
        st.adm[p]=oa; st.room[p]=orr; st.ot[p]=oo;
        if(oa>=0) st.place(p,1);
      }
    } else if(mv<gM2){
      // replace: unscheduled optional p takes slot of scheduled q (same surgeon preferred)
      int p=rng(P); if(st.adm[p]>=0) continue;
      int q = rng(2)? surgPat[pers[p].surgeon][rng(surgPat[pers[p].surgeon].size())] : rng(P);
      if(q==p||st.adm[q]<0||pers[q].mand) continue;
      int qa=st.adm[q], qr=st.room[q], qo=st.ot[q];
      int na=qa; if(na<pers[p].release) continue;
      int nr=qr; if(pers[p].incomp[nr]) nr=compatRooms[p][rng(compatRooms[p].size())];
      st.place(q,-1); st.adm[q]=-1; st.room[q]=-1; st.ot[q]=-1;
      st.adm[p]=na; st.room[p]=nr; st.ot[p]=qo; st.place(p,1);
      ll delta=st.obj()-before;
      if(!(delta<=0 || rng.uni()<exp(-delta/temp))){
        st.place(p,-1); st.adm[p]=-1; st.room[p]=-1; st.ot[p]=-1;
        st.adm[q]=qa; st.room[q]=qr; st.ot[q]=qo; st.place(q,1);
      }
    } else if(mv<gM3){
      // swap two patients' rooms or days
      int p=rng(P); int q= rng(2)? surgPat[pers[p].surgeon][rng(surgPat[pers[p].surgeon].size())] : rng(P);
      if(p==q||st.adm[p]<0||st.adm[q]<0) continue;
      int k=rng(2);
      if(k==0){
        if(st.room[p]==st.room[q]||pers[p].incomp[st.room[q]]||pers[q].incomp[st.room[p]]) continue;
        st.place(p,-1); st.place(q,-1); swap(st.room[p],st.room[q]); st.place(p,1); st.place(q,1);
      } else {
        int ap=st.adm[p], aq=st.adm[q];
        if(ap==aq|| aq<pers[p].release||aq>pers[p].last||ap<pers[q].release||ap>pers[q].last) continue;
        st.place(p,-1); st.place(q,-1); swap(st.adm[p],st.adm[q]); swap(st.ot[p],st.ot[q]); st.place(p,1); st.place(q,1);
      }
      ll delta=st.obj()-before;
      if(!(delta<=0 || rng.uni()<exp(-delta/temp))){
        st.place(p,-1); st.place(q,-1);
        if(k==0) swap(st.room[p],st.room[q]); else { swap(st.adm[p],st.adm[q]); swap(st.ot[p],st.ot[q]); }
        st.place(p,1); st.place(q,1);
      }
    } else if(mv<gM4){
      int r=rng(R), s=rng(S); auto& wn=workNurses[s]; if(wn.size()<2) continue;
      int i=r*S+s; int o=st.nurse[i];
      if(st.cnt[r*D+s/3]==0) continue;
      int k=rng(2);
      if(k==0){
        int nn=wn[rng(wn.size())]; if(nn==o) continue;
        st.setNurse(r,s,nn);
        ll delta=st.obj()-before;
        if(!(delta<=0 || rng.uni()<exp(-delta/temp))) st.setNurse(r,s,o);
      } else {
        int r2=rng(R); int o2=st.nurse[r2*S+s]; if(o2==o) continue;
        st.setNurse(r,s,o2); st.setNurse(r2,s,o);
        ll delta=st.obj()-before;
        if(!(delta<=0 || rng.uni()<exp(-delta/temp))){ st.setNurse(r2,s,o2); st.setNurse(r,s,o); }
      }
    } else {
      // continuity block move: pick person, nurse; assign nurse to a contiguous block of person's shifts
      int p=rng(P+O); if(st.adm[p]<0) continue;
      int a=st.adm[p], r=st.room[p]; int dEnd=min(D,a+pers[p].los);
      int s0=a*3, s1=dEnd*3; if(s1<=s0) continue;
      int s=s0+rng(s1-s0); auto& wn=workNurses[s]; if(wn.empty()) continue;
      int nn=wn[rng(wn.size())];
      int lo=s0+rng(s1-s0), hi=s0+rng(s1-s0); if(lo>hi) swap(lo,hi);
      if(rng(2)){lo=s0;hi=s1-1;}
      undo.clear();
      for(int z=lo; z<=hi; z++) if(nurseMax[nn][z]>=0 && st.nurse[r*S+z]!=nn){ undo.push_back({z,st.nurse[r*S+z]}); st.setNurse(r,z,nn); }
      if(undo.empty()) continue;
      ll delta=st.obj()-before;
      if(!(delta<=0 || rng.uni()<exp(-delta/temp))){ for(int z=(int)undo.size()-1;z>=0;z--) st.setNurse(r,undo[z].first,undo[z].second); }
    }
    ll cur=st.obj();
    if(st.feas() && (!res->feas || cur<res->bestObj)){ res->best=st; res->bestObj=cur; res->feas=true; }
    else if(!res->feas && cur<res->bestObj){ res->best=st; res->bestObj=cur; }
  }
  fprintf(stderr,"thread %d iters %lld best %lld feas %d\n",tid,it,res->bestObj,(int)res->feas);
}

int main(int argc,char** argv){
  T0=chrono::steady_clock::now();
  if(argc<5){ fprintf(stderr,"usage: ihtp inst sol time seed\n"); return 1; }
  string inst=argv[1], out=argv[2]; double tl=atof(argv[3]); uint64_t seed=atoll(argv[4]);
  readInstance(inst);
  if(getenv("MV")) sscanf(getenv("MV"),"%d,%d,%d,%d",&gM1,&gM2,&gM3,&gM4);
  if(getenv("TS")) gTs=atof(getenv("TS")); if(getenv("TE")) gTe=atof(getenv("TE"));
  if(getenv("HWC")) HWc=atoll(getenv("HWC")); if(getenv("HWM")) HWm=atoll(getenv("HWM"));
  double tlim = tl - min(3.0, tl*0.05) ;
  int nt=4; if(getenv("NT")) nt=atoi(getenv("NT"));
  gBest=new State();
  vector<Result> res(nt); vector<thread> th;
  for(int t=0;t<nt;t++) th.emplace_back(solve,t,seed,tlim,&res[t]);
  for(auto& t: th) t.join();
  int bi=0;
  for(int t=1;t<nt;t++){
    if(res[t].feas && !res[bi].feas) bi=t;
    else if(res[t].feas==res[bi].feas && res[t].bestObj<res[bi].bestObj) bi=t;
  }
  fprintf(stderr,"best obj %lld feas %d soft %lld\n",res[bi].bestObj,(int)res[bi].feas,res[bi].best.soft);
  writeSolution(res[bi].best,out);
  return 0;
}
